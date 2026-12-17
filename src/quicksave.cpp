#include "wi/quicksave.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <utility>

namespace wi {
namespace {
using namespace traffic;
using Path=std::filesystem::path;
constexpr std::string_view magic="WITRIAL";
constexpr unsigned format=3, rules=0x03070001;
constexpr unsigned barrierFormat=4, barrierRules=0x03290001;
constexpr std::size_t maxBytes=1024*1024;
constexpr unsigned maxOrders=4096;

void check(bool test,SaveResult problem=SaveResult::damaged) {
    if (!test) throw problem;
}

std::uint32_t crc(std::string_view data) {
    std::uint32_t value=0xffffffff;
    for (unsigned char b:data) {
        value^=b;
        for (int i=0;i<8;++i) value=(value>>1)^((value&1)?0xedb88320u:0u);
    }
    return ~value;
}

// Fixed widths, little endian. No raw STL objects or ABI-specific padding.
struct Out {
    std::string data;
    void byte(unsigned n) { check(n<=255); data.push_back(static_cast<char>(n)); }
    void num(std::uint32_t n) { for (int i=0;i<4;++i) { byte(n&255); n>>=8; } }
    void wide(std::uint64_t n) { num(std::uint32_t(n)); num(std::uint32_t(n>>32)); }
    void real(double d) { wide(std::bit_cast<std::uint64_t>(d)); }
    void point(Cell p) { byte(p.x); byte(p.y); }
    void dir(Cell p) { point({p.x+1,p.y+1}); }
    void motion(Tick m) { point(m.from); point(m.to); byte(m.part); byte(m.duration); }
    void lanes(const Lanes& lines) {
        for (const auto& line:lines) {
            motion(line.current);
            dir(line.heading); dir(line.incoming); num(line.wait);
            check(line.future.size()<=horizon && line.orders.size()<=maxOrders);
            num(static_cast<unsigned>(line.future.size()));
            for (auto m:line.future) motion(m);
            num(static_cast<unsigned>(line.orders.size()));
            for (auto p:line.orders) point(p);
        }
    }
    void section(const Out& value) {
        check(value.data.size()<=maxBytes);
        num(static_cast<unsigned>(value.data.size())); num(crc(value.data)); data+=value.data;
    }
};

struct In {
    std::string_view data;
    std::string_view take(std::size_t n) {
        check(n<=data.size());
        const auto part=data.substr(0,n);
        data.remove_prefix(n);
        return part;
    }
    unsigned byte() { return static_cast<unsigned char>(take(1).front()); }
    bool flag() { const auto v=byte(); check(v<=1); return v!=0; }
    std::uint32_t num(std::uint32_t limit=0xffffffffu) {
        std::uint32_t n=0;
        for (int i=0;i<4;++i) n|=byte()<<(8*i);
        check(n<=limit); return n;
    }
    std::uint64_t wide() {
        const std::uint64_t low=num();
        return low|(std::uint64_t(num())<<32);
    }
    double real(double low,double high) {
        const auto n=std::bit_cast<double>(wide());
        check(std::isfinite(n) && n>=low && n<=high);
        return n;
    }
    In section() {
        const auto n=num(static_cast<unsigned>(maxBytes));
        const auto expected=num();
        auto bytes=take(n);
        check(crc(bytes)==expected);
        return {bytes};
    }
    Cell point(const Grid& g) {
        const Cell p{int(byte()),int(byte())};
        check(g.passable(p)); return p;
    }
    Cell dir() {
        const Cell p{int(byte())-1,int(byte())-1};
        check(std::abs(p.x)<=1 && std::abs(p.y)<=1);
        return p;
    }
    Tick motion(const Grid& g,bool closed) {
        Tick m{point(g),point(g),int(byte()),int(byte())};
        const auto dx=std::abs(m.from.x-m.to.x),dy=std::abs(m.from.y-m.to.y);
        check(dx<=1 && dy<=1 && legal(g,m.from,m.to,closed));
        check(m.duration==(dx && dy?4:dx || dy?3:1) && m.part>=1 && m.part<=m.duration);
        return m;
    }
    Lanes lanes(const Grid& g,const Grid& ground,unsigned count,bool closed) {
        Lanes result(count);
        for (auto& line:result) {
            line.current=motion(g,closed);
            line.heading=dir(); line.incoming=dir(); line.wait=num();
            auto prev=line.current;
            for (auto n=num(horizon);n;--n) {
                const auto m=motion(g,closed);
                if (prev.part<prev.duration)
                    check(m.from==prev.from && m.to==prev.to && m.part==prev.part+1);
                else check(m.from==prev.to && m.part==1);
                line.future.push_back(m);
                prev=m;
            }
            check(prev.part==prev.duration);
            // A temporarily barricaded goal is valid. Only motion and
            // reservations must already be clear on the edited map.
            for (auto n=num(maxOrders);n;--n) line.orders.push_back(point(ground));
        }
        return result;
    }
};

unsigned terrain(const Grid& g) {
    Out o;
    o.num(g.width()); o.num(g.height()); o.point(g.start());
    for (int y=0;y<g.height();++y)
        for (int x=0;x<g.width();++x) o.byte(g.passable({x,y}));
    return crc(o.data);
}
void validateSchedule(const Lanes& lanes) {
    auto at=[](const Lane& lane,std::size_t t) {
        if (!t) return lane.current;
        if (t<=lane.future.size()) return lane.future[t-1];
        const auto p=lane.future.empty()?lane.current.to:lane.future.back().to;
        return Tick{p,p,1,1};
    };
    for (unsigned i=0;i<lanes.size();++i) for (unsigned j=0;j<i;++j) {
        const auto end=std::max(lanes[i].future.size(),lanes[j].future.size());
        for (std::size_t t=0;t<=end;++t) check(separated(at(lanes[i],t),at(lanes[j],t)));
    }
}
} // namespace

std::string QuickSave::encode(const Session& sim,const ux::Squad& team,TrialView view) {
    check(team.dispatch()!=nullptr,SaveResult::incompatible);
    const auto& d=*team.dispatch();
    const auto& f=d.live_;
    Out data;
    data.wide(sim.world().tick()); data.wide(sim.clock.balance_);
    data.byte(sim.clock.paused()); data.byte(sim.clock.fast());
    data.byte(team.slots());
    if (team.slots()==traffic::column) {
        data.num(team.eastStart_); data.num(team.crossed_); data.num(team.longestWait_);
    }
    data.byte(team.infantry_); data.byte(team.secondHalf_);
    if (team.infantry_) for (unsigned i=0;i<team.slots();++i) {
        const auto& gait=team.gait_[i];
        data.num(gait.phase); data.num(gait.travel); data.byte(gait.facing);
        data.byte(gait.delay); data.byte(gait.idle); data.num(gait.random);
    }
    data.byte(f.closed_); data.byte(f.adjusted_); data.byte(f.limited_); data.num(f.expanded_);
    data.lanes(f.lanes_);
    data.byte(d.pending());
    if (d.pending()) data.lanes(d.intent_);
    data.byte(d.target_.has_value());
    if (d.target_) data.point(*d.target_);
    data.num(d.serial_); data.num(d.version_); data.num(d.last_);
    data.num(d.expanded_); data.num(d.slices_);
    data.byte(d.adjusted_); data.byte(d.waiting_); data.byte(d.failed_);
    data.num(d.affected_); data.num(d.lead_); data.num(d.retries_);
    data.byte(d.rolling()); data.byte(d.pending() && d.ready_);
    data.num(d.startCost());
    const auto history=d.budgets();
    data.num(static_cast<unsigned>(history.size()));
    for (auto budget:history) data.num(budget);
    data.byte(team.slowPlan); data.byte(team.preview_); data.byte(team.splitIn_);
    for (auto tile:team.fog_) data.byte(static_cast<unsigned>(tile));

    Out ui;
    ui.num(team.selected_);
    for (auto group:team.groups_) ui.num(group);
    ui.byte(team.curves); ui.byte(view.smooth);
    ui.real(view.origin.x); ui.real(view.origin.y); ui.real(view.zoom);
    Out file;
    file.data=magic;
    const bool edited=!f.barriers_.empty();
    file.num(edited?barrierFormat:format);
    file.num(edited?barrierRules:rules);
    file.num(terrain(sim.world().map()));
    if (edited) {
        Out edits;
        edits.num(static_cast<unsigned>(f.barriers_.size()));
        for (Cell p:f.barriers_) edits.point(p);
        file.section(edits);
    }
    file.section(data); file.section(ui);
    check(file.data.size()<=maxBytes);
    return file.data;
}

SaveResult QuickSave::decode(std::string_view bytes,Session& sim,ux::Squad& team,
                             TrialView& view,Nanoseconds now) {
    try {
        const auto& g=sim.world().map();
        check(bytes.size()<=maxBytes);
        In file{bytes};
        check(file.take(magic.size())==magic,SaveResult::incompatible);
        const auto layout=file.num(),rule=file.num();
        const bool edited=layout==barrierFormat && rule==barrierRules;
        check((edited || (layout==format && rule==rules)) &&
              file.num()==terrain(g),SaveResult::incompatible);
        std::vector<Cell> barriers;
        if (edited) {
            auto edits=file.section();
            const auto n=edits.num(unsigned(g.width()*g.height()));
            check(n!=0);
            int last=-1;
            for (unsigned j=0;j<n;++j) {
                const auto p=edits.point(g);
                const int key=p.y*g.width()+p.x;
                check(p!=traffic::gate && key>last);
                barriers.push_back(p);
                last=key;
            }
            check(edits.data.empty());
        }
        auto data=file.section();
        auto ui=file.section();
        check(file.data.empty());

        Session restored(g);
        restored.world_.tick_=data.wide();
        restored.clock.balance_=data.wide();
        restored.clock.paused_=data.flag(); restored.clock.fast_=data.flag();
        restored.clock.focused_=sim.clock.focused_;
        restored.clock.rebase(now);
        restored.alpha_=std::min(1.0,double(restored.clock.balance_)/StepClock::period);
        const auto count=data.byte();
        check(count==traffic::size || count==traffic::convoy || count==traffic::column);
        ux::Squad next(g);
        if (count==traffic::column) {
            const auto mask=(1u<<count)-1;
            const auto east=data.num(mask),passed=data.num(mask),longest=data.num();
            check(east==0 || east==(mask & ~((1u<<(count/2))-1u)));
            next.deploy(g,count,false,data.flag());
            next.eastStart_=east; next.crossed_=passed; next.longestWait_=longest;
        } else next.deploy(g,count,false,data.flag());
        const bool infantry=next.infantry_;
        next.secondHalf_=data.flag();
        check(infantry || !next.secondHalf_);
        if (infantry) for (unsigned i=0;i<count;++i) {
            auto& gait=next.gait_[i];
            gait.phase=data.num(ux::Gait::stride-1);
            gait.travel=data.num(ux::Gait::diagonal);
            gait.facing=data.byte(); gait.delay=data.byte(); gait.idle=data.byte();
            gait.random=data.num();
            check(gait.facing<8 && gait.delay<=100 && gait.idle<=12 && gait.random);
            check(!gait.idle || (!gait.travel && !gait.delay));
        }
        auto& d=*next.dispatch_;
        auto& f=d.live_;
        f.closed_=data.flag(); f.adjusted_=data.flag(); f.limited_=data.flag();
        f.expanded_=data.num(traffic::searchBudget);
        if (edited) {
            f.map_=g.withBarriers(barriers);
            f.barriers_=std::move(barriers);
        }
        f.lanes_=data.lanes(f.map_,g,count,f.closed_);
        validateSchedule(f.lanes_);
        if (data.flag()) {
            d.intent_=data.lanes(f.map_,g,count,f.closed_);
            for (unsigned i=0;i<count;++i) {
                const auto& a=f.lane(i);
                const auto& b=d.intent_[i];
                check(a.current==b.current && a.future==b.future);
            }
        }
        if (data.flag()) d.target_=data.point(g);
        d.serial_=data.num(); d.version_=data.num();
        d.last_=data.num(traffic::searchBudget);
        d.expanded_=data.num(traffic::searchBudget);
        d.slices_=data.num(traffic::searchBudget);
        d.adjusted_=data.flag(); d.waiting_=data.flag(); d.failed_=data.flag();
        d.affected_=data.num(next.activeMask()); d.lead_=data.num(traffic::horizon);
        d.retries_=data.num(traffic::searchBudget);
        d.rolling_=data.flag(); d.ready_=data.flag();
        check(d.last_<=d.expanded_ && (!d.pending() || (d.affected_ && !d.failed_)));
        check(!d.rolling_ || (d.pending() && (d.affected_!=next.activeMask() || count==traffic::column)));
        const auto spent=data.num(d.expanded_);
        std::vector<unsigned> history(data.num(d.slices_));
        for (auto& budget:history) budget=data.num(traffic::searchBudget);
        next.slowPlan=data.flag(); next.preview_=data.flag();
        next.splitIn_=data.byte();
        check(next.splitIn_<=18 && (!next.splitIn_ || count>=traffic::convoy));
        next.syncFleet();
        for (auto& tile:next.fog_) {
            const auto n=data.byte();
            check(n<=static_cast<unsigned>(ux::Light::visible));
            tile=static_cast<ux::Light>(n);
        }
        next.selected_=ui.num(next.activeMask());
        for (auto& mask:next.groups_) mask=ui.num(next.activeMask());
        next.curves=ui.flag();
        TrialView camera;
        camera.smooth=ui.flag();
        camera.origin={ui.real(-1,30),ui.real(-1,17)};
        camera.zoom=ui.real(0.999999,4.000001);
        check(data.data.empty() && ui.data.empty());
        check(d.rebuildJob(spent,history));
        next.epoch_=team.epoch_+1;
        if (infantry) {
            check(!d.waiting_ || !next.secondHalf_);
            for (unsigned i=0;i<count;++i) {
                const auto& gait=next.gait_[i];
                const auto& step=f.lane(i).current;
                if (d.waiting_ || step.from==step.to) check(gait.travel==0);
                else {
                    auto expected=gait;
                    expected.begin(step);
                    check(expected.travel==gait.travel && expected.facing==gait.facing &&
                          !gait.idle && !gait.delay);
                }
            }
        }
        next.interpolateFleet(restored.alpha_);
        // No mutation of the playing session until the last verification.
        sim=std::move(restored);
        team=std::move(next);
        view=camera;
        return SaveResult::ok;
    } catch (SaveResult reason) { return reason; }
      catch (const std::exception&) { return SaveResult::damaged; }
}

namespace {
std::string readBytes(const Path& file) {
    check(std::filesystem::exists(file),SaveResult::missing);
    const auto length=std::filesystem::file_size(file);
    check(length>0 && length<=maxBytes);
    std::string data(static_cast<std::size_t>(length),'\0');
    std::ifstream in(file,std::ios::binary);
    check(bool(in.read(data.data(),static_cast<std::streamsize>(length))),SaveResult::io);
    check(in.peek()==std::char_traits<char>::eof());
    return data;
}

void stage(const Path& file,const std::string& data) {
    std::ofstream out(file,std::ios::binary|std::ios::trunc);
    out.write(data.data(),static_cast<std::streamsize>(data.size()));
    out.close();
    check(bool(out) && readBytes(file)==data,SaveResult::io);
}
} // namespace

SaveResult QuickSave::read(const Path& folder,Session& sim,ux::Squad& team,
                           TrialView& view,Nanoseconds now,bool previous) {
    try {
        check(!folder.empty(),SaveResult::io);
        return decode(readBytes(folder/(previous?"previous.wis":"quick.wis")),sim,team,view,now);
    } catch (SaveResult reason) { return reason; }
      catch (const std::exception&) { return SaveResult::io; }
}

SaveResult QuickSave::write(const Path& folder,const Session& sim,const ux::Squad& team,TrialView view) {
    try {
        check(!folder.empty(),SaveResult::io);
        const auto bytes=encode(sim,team,view);
        std::filesystem::create_directories(folder);
        const auto temp=folder/"quick.tmp",primary=folder/"quick.wis";
        stage(temp,bytes);
        Session probe(sim.world().map());
        ux::Squad fleet(probe.world().map());
        TrialView camera;
        const auto verify=decode(readBytes(temp),probe,fleet,camera,0);
        check(verify==SaveResult::ok && encode(probe,fleet,camera)==bytes,SaveResult::io);
        // Never rotate a corrupt primary over a known good fallback.
        if (std::filesystem::exists(primary)) {
            std::string old;
            try { old=readBytes(primary); }
            catch (SaveResult reason) { if (reason!=SaveResult::damaged) throw; }
            const auto source=decode(old,probe,fleet,camera,0);
            check(source!=SaveResult::incompatible,source);
            if (source==SaveResult::ok) {
                const auto copy=folder/"previous.tmp";
                stage(copy,old);
                std::filesystem::rename(copy,folder/"previous.wis");
            }
        }
        std::filesystem::rename(temp,primary);
        return SaveResult::ok;
    } catch (SaveResult reason) { return reason; }
      catch (const std::exception&) { return SaveResult::io; }
}
} // namespace wi
