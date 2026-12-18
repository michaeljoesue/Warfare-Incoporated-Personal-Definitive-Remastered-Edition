#include "wi/basin.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <set>
#include <locale>

namespace wi::basin {
namespace {
constexpr int byteLimit=2048*1024;
std::uint32_t digest(const std::string& s) {
    std::uint32_t v=2166136261u;
    for (unsigned char c:s) v=(v^c)*16777619u;
    return v;
}
template<class W,class F> void fields(W& w,F visit,int version=6) {
    const bool legacy=version==1;
    visit(w.ticks,w.serial,w.regrowth);
    for (auto& b:w.team) visit(b.credits,b.tech,b.delivered,b.spent);
    if (version>=4) for (auto& b:w.team) visit(b.trained,b.builtCount,b.kills,b.lost,b.captured,b.copies);
    if (!legacy) {
        visit(w.fog,w.bases,w.result);
        int effects=int(w.effects.size());
        visit(effects);
        if (effects<0 || effects>limit*8) return;
        if constexpr (!std::is_const_v<W>) w.effects.resize(effects);
        for (auto& e:w.effects)
            {
            visit(e.kind,e.side,e.origin,e.dest,e.start,e.due,e.end,e.target,e.damage);
            if (version>=5) visit(e.from);
        }
        if (version>=5) {
            int marks=int(w.scars.size());
            visit(marks);
            if (marks<0 || marks>scarMax) return;
            if constexpr (!std::is_const_v<W>) w.scars.resize(marks);
            for (auto& m:w.scars) visit(m.x,m.y,m.kind);
        }
        for (auto& v:w.sight) visit(v);
        visit(w.transit,w.legs,w.following,w.yields,w.nextTicket,w.receipts,w.escape.member);
        int n=int(w.escape.path.size());
        visit(n);
        if (n<0 || n>tiles) return;
        if constexpr (!std::is_const_v<W>) w.escape.path.resize(n);
        for (auto& v:w.escape.path) visit(v);
    }
    for (int i=0;i<(legacy?704:tiles);++i) {
        int p=legacy?cell(i%32,i/32):i;
        visit(w.ore[p],w.vein[p],w.rock[p]);
    }
    for (int i=0;i<(legacy?192:limit);++i) {
        auto& a=w.all[i];
        visit(a.id);
        if (!a.id) continue;
        visit(a.side,a.kind,a.pos,a.hp,a.action,a.goal,a.target,a.cargo,a.timer,a.home,
              a.next,a.motion.elapsed,a.dir,a.delay,a.aim,a.flash,a.work,a.paid,a.n,a.site,
              a.builder,a.rally,a.repair,a.freeMiner,a.wait,a.stops,a.enabled);
        if (version>=3) visit(a.motion.duration,a.motion.entry,a.motion.exit);
        if (!legacy) visit(a.credit,a.oldDir,a.ticket,a.service,a.receipt,a.repeat,a.born,a.last);
        // Six waypoints up to V4, sixteen since.
        const int chain=version>=5?orderMax:6;
        for (int n=0;n<chain;++n) visit(a.route[n]);
        for (auto& v:a.queue) visit(v);
        if (version>=5) visit(a.press,a.turret,a.lock,a.alarm,a.avoid);
        if (version>=6) visit(a.from.x,a.from.y,a.to.x,a.to.y,a.lean.x,a.lean.y,a.bound,a.within,a.slip.x,a.slip.y);
        if (version>=4) {
            visit(a.post,a.patch);
            for (int n=0;n<chain;++n) visit(a.orders[n]);
            for (int n=0;n<chain;++n) visit(a.refs[n]);
        }
    }
}
int cellOf(Actor::Spot p) { return cell(int(std::lround(p.x))/32,int(std::lround(p.y))/32); }
bool within(atlas::Point p,int k) {
    return p.x>=0 && p.y>=0 && p.x<32*width && p.y<32*height && (k<0 || cell(p.x/32,p.y/32)==k);
}
bool sane(const World& w) {
    if (w.bases<0 || w.bases>3 || w.result<0 || w.result>3) return false;
    if (w.fog<0 || w.fog>2) return false;
    for (int v:w.sight) if (v<0 || v>15) return false;
    if (w.transit<0 || w.transit>128 || w.legs<0 || w.following<0 || w.yields<0 ||
        w.legs>1000000000 || w.following>1000000000 || w.yields>1000000000 ||
        w.nextTicket<1 || w.nextTicket>100000000 || w.receipts<0 || w.receipts>100000000) return false;
    for (const auto& m:w.scars) if (m.x<0 || m.x>width*32 || m.y<0 || m.y>height*32 || m.kind<0 || m.kind>3) return false;
    for (int p:w.escape.path) if (!valid(p)) return false;
    if (!w.escape.path.empty()) {
        const auto* a=w.get(w.escape.member);
        if (a) {
            int p=a->next>=0?a->next:a->pos;
            for (auto it=w.escape.path.rbegin();it!=w.escape.path.rend();++it) {
                if (std::abs(col(*it)-col(p))>1 || std::abs(row(*it)-row(p))>1) return false;
                p=*it;
            }
        }
    }
    if (w.ticks<0 || w.ticks>10000000 || w.serial<1 || w.serial>10000000 || w.regrowth<0 || w.regrowth>2) return false;
    for (const auto& b:w.team)
        if (b.credits<0 || b.credits>100000000 || b.tech<0 || b.tech>3 || b.delivered<0 || b.spent<0 ||
            b.delivered>500000000 || b.spent>500000000) return false;
    for (int p=0;p<tiles;++p) {
        if (w.ore[p]<0 || w.ore[p]>w.vein[p] || w.vein[p]>50 || w.ore[p]%10 || w.vein[p]%10 ||
            (w.rock[p]!=0 && w.rock[p]!=1) || (w.rock[p] && w.vein[p])) return false;
    }
    for (const auto& b:w.team)
        for (int n:{b.trained,b.builtCount,b.kills,b.lost,b.captured,b.copies})
            if (n<0 || n>10000000) return false;
    for (const auto& e:w.effects)
        if (e.kind<0 || e.kind>=count || e.side<0 || e.side>1 || !valid(e.origin) ||
            !valid(e.dest) || e.start<0 || e.start>w.ticks+8 || e.due<e.start || e.due>e.start+32 ||
            e.end<=w.ticks || e.end>e.due+corpse || e.from<0 || e.from>=w.serial || e.target<0 || e.target>=w.serial ||
            (e.damage<destroyed || e.damage>wounded)) return false;
    std::set<int> ids;
    std::array<bool,tiles> used{};
    for (const auto& a:w.all) if (a.id) {
        if (a.id<1 || a.id>=w.serial || !ids.insert(a.id).second || a.kind<0 || a.kind>=count ||
            a.side<0 || a.side>1 || !valid(a.pos) || a.hp<1 || a.hp>a.def().hp ||
            a.dir<0 || a.dir>7 || a.action<idle || a.action>settling || a.n<0 || a.n>queueMax ||
            a.stops<0 || a.stops>orderMax || a.cargo<0 || a.cargo>100 ||
            a.timer<0 || a.timer>8 || a.wait<0 || a.wait>10000000 || a.delay<0 || a.delay>1000 ||
            a.flash<0 || a.flash>3 || a.motion.elapsed<0 || a.motion.duration<0 || a.motion.duration>128 ||
            a.motion.entry<0 || a.motion.entry>4 || a.motion.exit<0 || a.motion.exit>2 ||
            (a.next<0 && (a.motion!=atlas::Timing{} || a.credit)) ||
            (a.next>=0 && (a.motion.duration<4 || a.motion.remaining()<=0 || a.credit>=a.def().speed)) ||
            a.credit<0 || a.oldDir<0 || a.oldDir>7 || a.ticket<0 || a.ticket>=w.nextTicket ||
            ((a.ticket || a.service) && (a.kind!=bullpup || a.action!=haul)) ||
            a.service<0 || a.service>dockIn+dockOut || a.receipt<0 || a.repeat< -1 || a.repeat>=hrc || a.born<0 || a.born>w.ticks ||
            a.enabled<0 || a.enabled>1 || (!a.enabled && a.kind!=replicator) || a.repair<0 || a.repair>1 || a.freeMiner<0 || a.freeMiner>1 ||
            (a.freeMiner && a.kind!=processor) || (a.cargo && a.kind!=bullpup)) return false;
        if (a.press<0 || a.press>40 || a.turret<0 || a.turret>15 || a.lock<0 || a.lock>=w.serial ||
            a.alarm<0 || a.alarm>w.ticks || (a.action==settling && a.kind!=dominion)) return false;
        if (a.next>=0?a.lean!=atlas::Point{} || !within(a.from,-1) || !within(a.to,a.next) || a.from==a.to:
            a.from!=atlas::Point{} || a.slip!=atlas::Point{} || a.to!=atlas::Point{} || std::abs(a.lean.x)>16 || std::abs(a.lean.y)>16 ||
            (!portable(a.kind) && a.lean!=atlas::Point{})) return false;
        if (a.next>=0 && cellOf(a.track())!=a.pos) return false;
        if (std::abs(a.slip.x)>512 || std::abs(a.slip.y)>512) return false;
        if (a.within<0 || a.within>16 || (a.next<0 && (a.bound!=-1 || a.within))) return false;
        for (int p:{a.bound,a.next,a.goal,a.rally,a.aim,a.post,a.patch,a.avoid}) if (p!=-1 && !valid(p)) return false;
        for (int id:{a.builder,a.home,a.site,a.target}) if (id<0 || id>=w.serial) return false;
        if ((a.action==travel || a.action==sweep) && !valid(a.goal)) return false;
        if (!portable(a.kind) && (a.next!=-1 || (a.action!=idle && a.action!=attack && a.action!=guarding && a.action!=barrage))) return false;
        if ((a.action==seek || a.action==haul) && a.kind!=bullpup) return false;
        if (a.action==barrage && (!valid(a.goal) || !a.def().period)) return false;
        if (a.action==attack && !a.def().range) return false;
        if (a.action==settling && (!valid(a.goal) || !valid(a.post))) return false;
        if (a.action>=defend && a.action<=patrol && (!valid(a.goal) || !valid(a.post) || !a.def().period || a.kind==raider)) return false;
        if (a.action==escort && !a.target) return false;
        if (a.stops && !portable(a.kind)) return false;
        for (int i=0;i<a.stops;++i) {
            const int mode=a.orders[i],id=a.refs[i];
            if (!valid(a.route[i]) || id<0 || id>=w.serial ||
                ((mode==attack || mode==duplicate)!=(id!=0)) ||
                !(mode==travel || mode==sweep || (mode==attack && a.def().range) ||
                  mode==duplicate || (mode==seek && a.kind==bullpup))) return false;
        }
        for (int y=0;y<a.def().h;++y) for (int x=0;x<a.def().w;++x) {
            // Two units under way may brush past each other in one cell.
            int p=offset(a.next>=0?a.next:a.pos,x,y);
            if (!valid(p) || used[p] || w.rock[p]) return false;
            used[p]=true;
        }
        for (int k:{a.repeat,a.last}) if (k!=-1 &&
            !((a.kind==hrc && k>=guard && k<=raider) || (a.kind==vts && k>=eagle && k<=dominion))) return false;
        if (a.n) {
            if (a.builder || (a.n>1 && !factory(a.kind))) return false;
            for (int i=0;i<a.n;++i) {
                const int k=a.queue[i];
                if (k<0 || k>count+1) return false;
                if (!((a.kind==hq && constructible(k)) || (a.kind==hrc && k<=raider) ||
                    (a.kind==vts && k>=eagle && k<=dominion) || (a.kind==lab && k>=count))) return false;
            }
            const int k=a.queue[0];
            if (a.work<0 || a.work>duration(k) || a.paid!=(k>=count?std::min(cost(k),a.work*3):cost(k)*a.work/duration(k))) return false;
            if ((a.kind==hq)!=(a.site>0)) return false;
        } else if (a.work || a.paid || a.site) return false;
    }
    for (const auto& a:w.all) if (a.id) {
        if (a.builder) {
            const auto* b=w.get(a.builder);
            if (!b || b->site!=a.id || b->side!=a.side) return false;
        }
        if (a.site) {
            const auto* b=w.get(a.site);
            if (!b || b->builder!=a.id || a.queue[0]!=b->kind) return false;
        }
    }
    return w.safe();
}
}
std::string encode(const World& w) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    fields(w,[&](auto... x){ ((out<<x<<' '),...); });
    const auto data=out.str();
    return "BASIN-6 "+std::to_string(digest(data))+"\n"+data;
}
bool decode(const std::string& bytes,World& out) {
    const auto pos=bytes.find('\n');
    if (bytes.size()>byteLimit || pos>32) return false;
    const auto data=bytes.substr(pos+1);
    const auto hash=std::to_string(digest(data));
    const bool old=bytes.substr(0,pos)=="BASIN-1 "+hash;
    const int version=old?1:bytes.substr(0,pos)=="BASIN-2 "+hash?2:bytes.substr(0,pos)=="BASIN-3 "+hash?3:bytes.substr(0,pos)=="BASIN-4 "+hash?4:bytes.substr(0,pos)=="BASIN-5 "+hash?5:6;
    if (version==6 && bytes.substr(0,pos)!="BASIN-6 "+hash) return false;
    World w;
    std::istringstream in(data);
    in.imbue(std::locale::classic());
    fields(w,[&](auto&... x){ ((in>>x),...); },version);
    if (!in) return false;
    if (version<6) {
        std::ostringstream check;
        check.imbue(std::locale::classic());
        fields(w,[&](auto... x){ ((check<<x<<' '),...); },version);
        if (check.str()!=data) return false;
        if (version<5) for (auto& a:w.all) if (a.id) a.turret=std::clamp(a.dir,0,7)*2;
        if (version<4) for (auto& a:w.all) if (a.id && a.stops>0 && a.stops<=6)
            std::fill_n(a.orders.begin(),a.stops,a.action==sweep?sweep:travel);
    }
    if (version==2) {
        if (w.transit<0 || w.transit>legacyLeg) return false;
        const int elapsed=std::min(15,int(atlas::ease(double(legacyLeg-w.transit)/legacyLeg)*legacyLeg+.5));
        for (auto& a:w.all) if (a.id) {
            if (a.motion.elapsed!=(a.next<0?0:legacyLeg-w.transit) || (a.next>=0 && !w.transit)) return false;
            a.credit=0;
            if (a.next>=0) a.motion={legacyLeg,elapsed,0,0};
        }
        if (w.transit) w.transit=legacyLeg-elapsed;
    }
    if (old) {
        // V1 stored 32-column indices and independent, exclusive edges.
        // Complete each committed edge before the first Atlas leg.
        auto rebase=[](int p){return p<0 || p>=704?-1:cell(p%32,p/32);};
        for (auto& a:w.all) if (a.id) {
            if (a.next>=0 && !valid(rebase(a.next))) return false;
            a.pos=rebase(a.next>=0?a.next:a.pos); a.next=-1;
            a.motion={}; a.oldDir=a.dir;
            a.goal=rebase(a.goal); a.rally=rebase(a.rally); a.aim=rebase(a.aim);
            for (int& p:a.route) p=rebase(p);
        }
    }
    // Up to V5 every leg ran between cell centres, and pos was its start.
    if (version<6) for (auto& a:w.all) if (a.id && a.next>=0) {
        if (!valid(a.next) || !valid(a.pos)) return false;
        a.from=atlas::centre(col(a.pos),row(a.pos)); a.to=atlas::centre(col(a.next),row(a.next));
        a.pos=cellOf(a.track());
        if (a.action==travel || a.action==sweep || a.action==patrol) a.bound=a.goal;
    }
    if (!sane(w) || (version==6 && encode(w)!=bytes)) return false;
    if (old) { w.reveal(); w.settle(); }
    out=w; return true;
}
bool read(const std::filesystem::path& file,World& w) {
    try {
        const auto n=std::filesystem::file_size(file);
        if (n>byteLimit) return false;
        std::string data(std::size_t(n),'\0');
        std::ifstream src(file,std::ios::binary);
        return src.read(data.data(),std::streamsize(n)) && decode(data,w);
    } catch (...) { return false; }
}
bool write(const std::filesystem::path& file,const World& w) {
    namespace fs=std::filesystem;
    try {
        auto tmp=file,old=file;
        tmp+=".new"; old+=".bak";
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        out<<encode(w); out.close();
        World test;
        if (!out || !read(tmp,test) || test!=w) return false;
        if (fs::exists(file) && read(file,test)) fs::copy_file(file,old,fs::copy_options::overwrite_existing);
        fs::rename(tmp,file);
        return true;
    } catch (...) { return false; }
}
}
