#include "wi/basin.hpp"
#include <algorithm>
#include <cmath>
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
template<class W,class F> void fields(W& w,bool doors,F visit) {
    visit(w.ticks,w.serial,w.regrowth);
    for (auto& b:w.team) visit(b.credits,b.tech,b.delivered,b.spent);
    for (auto& b:w.team) visit(b.trained,b.builtCount,b.kills,b.lost,b.captured,b.copies);
    visit(w.fog,w.bases,w.result);
    if (w.sides()>2) visit(w.eliminated);
    int effects=int(w.effects.size());
    visit(effects);
    if (effects<0 || effects>limit*8) return;
    if constexpr (!std::is_const_v<W>) w.effects.resize(effects);
    for (auto& e:w.effects) visit(e.kind,e.side,e.origin,e.dest,e.start,e.due,e.end,e.target,e.damage,e.from);
    int marks=int(w.scars.size());
    visit(marks);
    if (marks<0 || marks>scarMax) return;
    if constexpr (!std::is_const_v<W>) w.scars.resize(marks);
    for (auto& m:w.scars) visit(m.x,m.y,m.kind);
    for (auto& v:w.sight) visit(v);
    visit(w.transit,w.legs,w.following,w.yields,w.nextTicket,w.receipts,w.escape.member);
    int n=int(w.escape.path.size());
    visit(n);
    if (n<0 || n>tiles) return;
    if constexpr (!std::is_const_v<W>) w.escape.path.resize(n);
    for (auto& v:w.escape.path) visit(v);
    for (int p=0;p<tiles;++p) visit(w.ore[p],w.vein[p],w.rock[p]);
    for (auto& a:w.all) {
        visit(a.id);
        if (!a.id) continue;
        visit(a.side,a.kind,a.pos,a.hp,a.action,a.goal,a.target,a.cargo,a.timer,a.home,
              a.next,a.motion.elapsed,a.dir,a.delay,a.aim,a.flash,a.work,a.paid,a.n,a.site,
              a.builder,a.rally,a.repair,a.freeMiner,a.wait,a.stops,a.enabled);
        visit(a.motion.duration,a.motion.entry,a.motion.exit);
        visit(a.credit,a.oldDir,a.ticket,a.service,a.receipt,a.repeat,a.born,a.last);
        if (doors) visit(a.dispatch,a.recruit,a.exitFrom);
        for (auto& v:a.route) visit(v);
        for (auto& v:a.queue) visit(v);
        visit(a.press,a.turret,a.lock,a.alarm,a.avoid);
        visit(a.from.x,a.from.y,a.to.x,a.to.y,a.lean.x,a.lean.y,a.bound,a.within,a.slip.x,a.slip.y);
        visit(a.post,a.patch);
        for (auto& v:a.orders) visit(v);
        for (auto& v:a.refs) visit(v);
    }
}
int cellOf(Actor::Spot p) { return cell(int(std::lround(p.x))/32,int(std::lround(p.y))/32); }
bool within(atlas::Point p,int k) {
    return p.x>=0 && p.y>=0 && p.x<32*width && p.y<32*height && (k<0 || cell(p.x/32,p.y/32)==k);
}
bool sane(const World& w) {
    if (w.bases<0 || w.bases>w.sideMask() || w.result<0 || w.result>3 ||
        (w.eliminated & ~w.bases) || (w.eliminated && w.bases!=w.sideMask())) return false;
    if (w.fog<0 || w.fog>2) return false;
    for (int v:w.sight) if (v<0 || v>=(1<<(2*w.sides()))) return false;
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
        if (e.kind<0 || e.kind>=count || e.side<0 || e.side>=w.sides() || !valid(e.origin) ||
            !valid(e.dest) || e.start<0 || e.start>w.ticks+8 || e.due<e.start || e.due>e.start+32 ||
            e.end<=w.ticks || e.end>e.due+corpse || e.from<0 || e.from>=w.serial || e.target<0 || e.target>=w.serial ||
            (e.damage<destroyed || e.damage>wounded)) return false;
    std::set<int> ids;
    std::array<bool,tiles> used{};
    for (const auto& a:w.all) if (a.id) {
        if (a.dispatch<0 || a.dispatch>doorCycle || a.recruit< -1 || a.recruit>raider ||
            (a.dispatch && (a.kind!=hrc || a.builder)) ||
            (a.recruit>=0 ? !a.dispatch || a.dispatch>doorOpen+1 : a.dispatch && a.dispatch<=doorOpen) ||
            (a.exitFrom!=-1 && (!valid(a.exitFrom) || a.kind>raider || a.next>=0 ||
              a.born<0 || w.ticks-a.born>=walkOut ||
              !valid(a.pos) || row(a.pos)!=row(a.exitFrom)+spec[hrc].h ||
              col(a.pos)<col(a.exitFrom) || col(a.pos)>=col(a.exitFrom)+spec[hrc].w))) return false;
        if (a.id<1 || a.id>=w.serial || !ids.insert(a.id).second || a.kind<0 || a.kind>=count ||
            !w.active(a.side) || !valid(a.pos) || a.hp<1 || a.hp>a.def().hp ||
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
    const bool doors=std::any_of(w.all.begin(),w.all.end(),[](const Actor& a){
        return a.alive() && (a.dispatch || a.exitFrom>=0);
    });
    fields(w,doors,[&](auto... x){ ((out<<x<<' '),...); });
    const bool lighting=doors || w.sides()>2 || w.light!=Daylight{};
    if (lighting) out<<w.light.start<<' '<<w.light.minutes<<' '<<w.light.origin<<' '<<!w.land.empty()<<' ';
    if (!w.land.empty()) out<<w.land;
    const auto data=out.str();
    const char* version=doors?(w.sides()==4?"BASIN-11 ":"BASIN-10 "):
        w.sides()==4?"BASIN-9 ":lighting?"BASIN-8 ":w.land.empty()?"BASIN-6 ":"BASIN-7 ";
    return version+std::to_string(digest(data))+"\n"+data;
}
bool decode(const std::string& bytes,World& out) {
    const auto pos=bytes.find('\n');
    if (bytes.size()>byteLimit || pos>32) return false;
    const auto data=bytes.substr(pos+1);
    const auto hash=std::to_string(digest(data));
    bool hasLand=bytes.substr(0,pos)=="BASIN-7 "+hash;
    const bool newFour=bytes.substr(0,pos)=="BASIN-11 "+hash;
    const bool doors=newFour || bytes.substr(0,pos)=="BASIN-10 "+hash;
    const bool four=newFour || bytes.substr(0,pos)=="BASIN-9 "+hash;
    const bool lighting=doors || four || bytes.substr(0,pos)=="BASIN-8 "+hash;
    if (!lighting && !hasLand && bytes.substr(0,pos)!="BASIN-6 "+hash) return false;
    World w;
    if (four) w.team.resize(4);
    std::istringstream in(data);
    in.imbue(std::locale::classic());
    fields(w,doors,[&](auto&... x){ ((in>>x),...); });
    if (lighting && (!(in>>w.light.start>>w.light.minutes>>w.light.origin>>hasLand) ||
                     !w.light.validAt(w.ticks))) return false;
    if (hasLand) {
        if (!(in>>w.land) || w.land.size()!=tiles || w.land.find_first_not_of(".+~=")!=std::string::npos) return false;
        for (int p=0;p<tiles;++p) {
            if (w.land[p]!='.' && ((w.land[p]=='~')!=bool(w.rock[p]))) return false;
            if ((w.land[p]=='=' || w.land[p]=='~') && w.vein[p]) return false;
        }
    }
    if (!in || !sane(w) || encode(w)!=bytes) return false;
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
