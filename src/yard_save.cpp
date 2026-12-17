#include "wi/yard.hpp"
#include <locale>
#include <sstream>
#include <utility>

namespace wi::depot {
namespace {
constexpr Step maxTicks=216000;
constexpr std::size_t maxOrders=32768;
std::uint64_t checksum(const std::string& data) {
    std::uint64_t h=14695981039346656037ull;
    for (unsigned char b:data) h=(h^b)*1099511628211ull;
    return h;
}
}

// The checkpoint is a versioned input journal. Replaying from the fixed
// fixture also rebuilds active leases, parked units and in-flight refunds.
std::string Yard::save() const {
    if (mine.clock()>maxTicks || history.size()>maxOrders) return {};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<"WI-YARD-1 "<<mine.clock()<<" "<<history.size()<<"\n";
    for (const auto& row:history) {
        const auto& a=row.action;
        out<<row.tick<<" "<<int(a.act)<<" "<<int(a.kind)<<" "<<a.cell.x<<" "<<a.cell.y<<" "<<a.arg<<"\n";
    }
    const auto bytes=out.str();
    return bytes+"END "+std::to_string(checksum(bytes))+"\n";
}

bool Yard::restore(const std::string& data) {
    if (data.size()>2097152) return false;
    const auto end=data.rfind("END ");
    if (end==std::string::npos) return false;
    const auto body=data.substr(0,end);
    if (data.substr(end)!="END "+std::to_string(checksum(body))+"\n") return false;
    std::istringstream input(body);
    input.imbue(std::locale::classic());
    std::string magic;
    Step limit;
    std::size_t rows;
    if (!(input>>magic>>limit>>rows) || magic!="WI-YARD-1" || limit>maxTicks || rows>maxOrders)
        return false;
    Yard next;
    for (std::size_t i=0;i<rows;++i) {
        Step when;
        int act,kind,x,y,arg;
        if (!(input>>when>>act>>kind>>x>>y>>arg) || when<next.mine.clock() || when>limit ||
            act<0 || act>int(Act::dockGate) || kind<0 || kind>int(Product::tank)) return false;
        while (next.mine.clock()<when) next.tick();
        if (next.send({Act(act),Product(kind),{x,y},arg})!=Result::ok) return false;
    }
    input>>std::ws;
    if (!input.eof()) return false;
    while (next.mine.clock()<limit) next.tick();
    *this=std::move(next);
    return true;
}
}
