#include "wi/copper.hpp"
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace wi::copper {
namespace {
using Bytes=std::string;
constexpr Word version=3;
constexpr std::size_t ceiling=512*1024;
constexpr const char* retired="RETIRED T06.5 RULES";
Word crc(const Bytes& bytes) {
    Word v=~Word{};
    for (unsigned char byte:bytes) {
        v^=byte;
        for (int k=0;k<8;++k) v=(v>>1)^(0xedb88320u*(v&1u));
    }
    return ~v;
}
Word mapCode() {
    Bytes data="copper-ford-01";
    for (const auto& row:terrain().rows()) data+=row;
    return crc(data);
}
struct Writer {
    Bytes bytes;
    void put(Word v) {
        for (int j=0;j<4;++j,v>>=8) bytes.push_back(char(v&255));
    }
    void cell(Cell c) { put(Word(c.x+1)); put(Word(c.y+1)); }
    void block(const Bytes& s) { put(Word(s.size())); put(crc(s)); bytes+=s; }
};
struct Reader {
    Bytes data;
    std::size_t pos=0;
    Word get() {
        if (data.size()-pos<4) throw std::runtime_error("TRUNCATED");
        Word v=0;
        for (int i=0;i<4;++i) v|=Word(static_cast<unsigned char>(data[pos++]))<<(i*8);
        return v;
    }
    Cell cell() {
        const Word x=get(),y=get();
        if (x>cols || y>rows) throw std::runtime_error("INVALID CELL");
        return {int(x)-1,int(y)-1};
    }
    Reader block() {
        const auto length=get(),check=get();
        if (length>data.size()-pos) throw std::runtime_error("TRUNCATED");
        Bytes piece=data.substr(pos,length);
        pos+=length;
        if (crc(piece)!=check) throw std::runtime_error("BAD CHECKSUM");
        return {std::move(piece)};
    }
    void finish() const { if (pos!=data.size()) throw std::runtime_error("EXTRA DATA"); }
};
Bytes state(const World& w) {
    Writer p;
    p.put(Word(w.rule)); p.put(w.seed); p.put(w.tick); p.put(w.random);
    if (profiled(w.rule)) p.put(w.config().revision);
    p.put(w.nextSerial); p.put(w.nextRaid); p.put(Word(w.result));
    for (int i=0;i<2;++i) {
        const auto& b=w.base[i];
        p.put(b.hp); p.put(b.credits); p.put(b.queue); p.put(b.work);
        p.put(b.earned); p.put(b.spent); p.put(b.built); p.put(b.automatic);
        p.put(w.owner[i]+1); p.put(w.control[i]+90);
    }
    for (const auto& a:w.units) {
        p.put(a.serial); p.put(a.hp); p.put(a.delay); p.put(Word(a.job));
        p.cell(a.from); p.cell(a.at); p.cell(a.target); p.cell(a.aim);
        p.put(a.fired); p.put(a.hit);
        if (motorized(w.rule)) {
            const auto& m=a.motor;
            p.cell(m.to); p.put(m.distance); p.put(m.speed); p.put(m.yaw);
            p.put(m.wait); p.put(m.yields); p.put(m.stoppedForFire);
            if (profiled(w.rule)) {
                p.put(m.clock.duration); p.put(m.clock.elapsed); p.put(m.clock.entry); p.put(m.clock.exit);
                p.put(m.carry); p.put(m.press);
            }
        }
    }
    if (profiled(w.rule)) {
        p.put(Word(w.escape.member+1)); p.put(Word(w.escape.path.size()));
        for (int k:w.escape.path) p.put(Word(k));
    }
    // Empty queues preserve the original 4D / 8D state digest byte for byte.
    if (std::any_of(w.units.begin(),w.units.end(),[](const auto& a){return a.pending>0;}))
        for (const auto& a:w.units) {
            p.put(a.pending);
            for (int j=0;j<a.pending;++j) p.cell(a.route[j]);
        }
    return p.bytes;
}
}
Word signature(const World& w) { return crc(state(w)); }
std::string pack(const Session& s) {
    Writer file{"WICOPPER"};
    const auto extended=s.world.rule==Rule::drive || std::any_of(s.orders.begin(),s.orders.end(),
        [](const auto& cmd){return cmd.verb==Order::append;});
    file.put(profiled(s.world.rule)?version:extended?2:1); file.put(mapCode());
    file.block(state(s.world));
    Writer orders;
    orders.put(Word(s.orders.size()));
    for (const auto& e:s.orders) {
        orders.put(e.tick); orders.put(Word(e.verb)); orders.put(e.mask); orders.cell(e.position);
    }
    file.block(orders.bytes);
    Writer checks;
    for (Word v:s.checks) checks.put(v);
    file.block(checks.bytes);
    Writer ui;
    ui.put(s.selected); ui.put(s.speed);
    for (const auto& g:s.teams) for (auto tag:g.tags) ui.put(tag);
    file.block(ui.bytes);
    return file.bytes;
}

static std::string decode(const std::string& bytes,Session* output,Preview* info) {
    try {
        if (bytes.size()>ceiling || !bytes.starts_with("WICOPPER")) return "NOT A COPPER SAVE";
        Reader file{bytes,8};
        const auto format=file.get();
        if (!format || format>version) return "UNSUPPORTED VERSION";
        if (file.get()!=mapCode()) return "MAP NOT INSTALLED";
        auto snapshot=file.block(),log=file.block(),trace=file.block(),ui=file.block();
        file.finish();
        const auto movement=Rule(snapshot.get());
        const Word seed=snapshot.get(),stop=snapshot.get();
        if (!seed || stop>limit) return "INVALID SCENARIO";
        if (format==3) {
            snapshot.get(); // PRNG state
            const auto revision=snapshot.get();
            // CLASSIC, and MODERN before it drove through Atlas.
            if ((movement==Rule(4) && revision==0x65010001) || (movement==Rule::modern && revision==0x65020001))
                return retired;
            if (!profiled(movement)) return "INVALID PROFILE";
            if (revision!=rulesFor(movement).revision) return "UNSUPPORTED RULE REVISION";
        } else if (movement!=Rule::cardinal && movement!=Rule::octile && (format<2 || movement!=Rule::drive))
            return "INVALID SCENARIO";
        Session input(movement,seed),fresh(movement,seed);
        input.world.tick=stop;
        const auto size=log.get();
        if (size>maxOrders) return "ORDER LIMIT";
        for (Word i=0;i<size;++i) {
            OrderLine cmd{log.get(),Order(log.get()),log.get(),log.cell()};
            if (cmd.tick>stop || cmd.verb>(format==1?Order::automatic:Order::append)) return "INVALID ORDER";
            input.orders.push_back(cmd);
        }
        log.finish();
        for (Word i=0;i<stop/100;++i) input.checks.push_back(trace.get());
        trace.finish();
        if (info) {
            if (ui.data.size()!=(2+10*capacity)*4 || snapshot.data.size()<std::size_t(108+total*(motorized(movement)?84:56)+(format==3?4:0)))
                return "INCOMPLETE SLOT";
            *info={format,stop,seed,movement};
            return {};
        }
        // Only a validated command stream can rebuild a playable world.
        // Compare to the entire canonical snapshot, including in-flight moves.
        while (fresh.world.tick<stop)
            if (!fresh.playbackFrame(input)) return "REPLAY DIVERGED";
        while (fresh.orders.size()<input.orders.size()) {
            const auto& e=input.orders[fresh.orders.size()];
            if (e.tick!=stop || !fresh.send(e.verb,e.mask,e.position)) return "INVALID LAST ORDER";
        }
        if (state(fresh.world)!=snapshot.data) return "WORLD MISMATCH";
        fresh.selected=ui.get();
        if (fresh.selected&~fresh.world.live()) return "STALE SELECTION";
        const auto rate=ui.get();
        if (rate!=1 && rate!=2 && rate!=4) return "INVALID SPEED";
        fresh.speed=int(rate);
        for (auto& g:fresh.teams) for (auto& tag:g.tags) {
            tag=ui.get();
            if (tag>=fresh.world.nextSerial) return "INVALID TEAM";
        }
        ui.finish();
        *output=std::move(fresh);
        return {};
    } catch (const std::exception& e) { return e.what(); }
}
std::string unpack(const std::string& bytes,Session& output) {
    return decode(bytes,&output,nullptr);
}
static std::string readSlot(const std::filesystem::path& path,Session* out,Preview* info) {
    try {
        if (!std::filesystem::exists(path)) return "EMPTY SLOT";
        const auto size=std::filesystem::file_size(path);
        if (size>ceiling) return "SIZE LIMIT";
        std::ifstream input(path,std::ios::binary);
        Bytes bytes(std::size_t(size),'\0');
        if (!input.read(bytes.data(),std::streamsize(size))) return "READ ERROR";
        return decode(bytes,out,info);
    } catch (...) { return "CANNOT READ SLOT"; }
}
std::string load(const std::filesystem::path& path,Session& out) {
    return readSlot(path,&out,nullptr);
}
std::string inspect(const std::filesystem::path& path,Preview& out) {
    return readSlot(path,nullptr,&out);
}
std::string save(const std::filesystem::path& path,const Session& s) {
    try {
        auto tmp=path,backup=path,prior=path;
        tmp+=".new"; backup+=".bak"; prior+=".old";
        const auto bytes=pack(s);
        std::ofstream file(tmp,std::ios::binary|std::ios::trunc);
        file.write(bytes.data(),std::streamsize(bytes.size()));
        file.close();
        if (!file) return "WRITE ERROR";
        Session verified;
        if (!load(tmp,verified).empty() || verified!=s) return "VERIFY ERROR";
        Session previous;
        const auto priorError=load(path,previous);
        // A retired slot is sound, so it moves to the backup like any other.
        const bool old=priorError==retired;
        if (!priorError.empty() && priorError!="EMPTY SLOT" && !old) {
            std::filesystem::remove(tmp);
            return "SLOT UNREADABLE - PICK ANOTHER";
        }
        if (priorError.empty() || old) {
            std::filesystem::copy_file(path,prior,std::filesystem::copy_options::overwrite_existing);
            std::filesystem::rename(prior,backup);
        }
        std::filesystem::rename(tmp,path);
        return {};
    } catch (...) { return "CANNOT REPLACE SLOT"; }
}
}
