#include "wi/watch.hpp"
#include <locale>
#include <sstream>
#include <utility>

namespace wi::watch {
namespace {
constexpr Step limit=54000;
constexpr std::size_t entries=8192;
std::uint64_t checksum(const std::string& s) {
    std::uint64_t sum=14695981039346656037ull;
    for (unsigned char c:s) sum=(sum^c)*1099511628211ull;
    return sum;
}
}

std::string Match::save() const {
    if (clock()>limit || tape.size()>entries) return {};
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s<<(rules().industrial?"WI-WATCH-2 ":"WI-WATCH-1 ")<<int(mode)<<" "<<initial<<" "<<clock()<<" "<<tape.size()<<"\n";
    for (const auto& r:tape) {
        const auto& c=r.command;
        s<<r.tick<<" "<<int(c.verb)<<" "<<c.mask<<" "<<c.cell.x<<" "<<c.cell.y<<" "<<c.target<<"\n";
    }
    const auto body=s.str();
    return body+"END "+std::to_string(checksum(body))+"\n";
}

bool Match::restore(const std::string& bytes) {
    if (bytes.size()>524288) return false;
    const auto end=bytes.rfind("END ");
    if (end==std::string::npos) return false;
    const auto body=bytes.substr(0,end);
    if (bytes.substr(end)!="END "+std::to_string(checksum(body))+"\n") return false;
    std::istringstream in(body);
    in.imbue(std::locale::classic());
    std::string magic;
    unsigned seed;
    Step time;
    int m;
    std::size_t count;
    if (!(in>>magic>>m>>seed>>time>>count) || m<0 || m>int(Mode::beacon) ||
        magic!=(m>=2?"WI-WATCH-2":"WI-WATCH-1") ||
        !seed || time>limit || count>entries) return false;
    Match fresh{Mode(m),seed};
    auto advance=[&](Step target) {
        if (target<fresh.clock() || target>time) return false;
        while (fresh.clock()<target) {
            if (fresh.outcome()!=Outcome::active) return false;
            fresh.tick();
        }
        return true;
    };
    for (std::size_t i=0;i<count;++i) {
        Step tick;
        int verb;
        Command c{};
        if (!(in>>tick>>verb>>c.mask>>c.cell.x>>c.cell.y>>c.target) ||
            verb<0 || verb>int(Verb::toggle) || !advance(tick)) return false;
        c.verb=Verb(verb);
        if (!fresh.send(c)) return false;
    }
    in>>std::ws;
    if (!in.eof() || !advance(time) || fresh.save()!=bytes) return false;
    *this=std::move(fresh);
    return true;
}
}
