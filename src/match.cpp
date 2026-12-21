#include "wi/match.hpp"
#include <algorithm>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace wi::basin {
namespace {
constexpr int sq(int v) { return v*v; }
void seam(World& w,int x,int y) {
    for (int j=-2;j<=2;++j) for (int i=-3;i<=3;++i)
        if (const int p=cell(x+i,y+j);valid(p) && i*i+2*j*j<=7 && !w.rock[p]) w.paint(p,50);
}
// One long ridge between two bases, with a pass to the north, one to the
// south and a notch in the middle. East mirrors west.
void crossing(World& w) {
    for (int x=0;x<32;++x) for (int y=0;y<height;++y) {
        const int bend=(y/5)%3;
        const bool ridge=x>=29-bend && x<=31 && !(y>=12 && y<=18) && !(y>=45 && y<=51) && !(y>=30 && y<=32);
        const bool spur=(x>=18 && x<=20 && y>=20 && y<=27) || (x>=18 && x<=20 && y>=36 && y<=43);
        const bool knoll=sq(x-12)+sq(y-4)<7 || sq(x-12)+sq(y-60)<7 || sq(x-24)+sq(y-5)<6 || sq(x-24)+sq(y-58)<6;
        if (ridge || spur || knoll) { w.paint(cell(x,y),-1); w.paint(cell(63-x,y),-1); }
    }
    for (const auto& [x,y]:{std::pair{5,22},{5,41},{13,12},{13,51},{24,15},{24,48},{24,31}}) { seam(w,x,y); seam(w,63-x,y); }
}
int put(World& w,int side,int kind,int x,int y) {
    const int id=w.spawn(side,kind,cell(x,y));
    if (!id) throw std::logic_error("blocked start");
    if (kind==bullpup) w.get(id)->action=seek;
    return id;
}
std::vector<Mission> makeMissions() {
    using enum When;
    using enum Then;
    const int second=1250;
    auto minutes=[&](double n){ return int(n*60*second/100); };
    std::vector<Mission> all(missions);
    all[0]={"HOLD THE RELAY",
        {"THE RELAY KEEPS THE WEST VALLEY ON THE AIR.","RAIDERS COME THROUGH BOTH PASSES.","DIG IN, MINE, AND HOLD."},
        {{clock,minutes(2),wave,0,"RAIDERS IN THE NORTH PASS"},
         {clock,minutes(2),wave,1,"RAIDERS IN THE SOUTH PASS",1},
         {clock,minutes(2.5),wave,2,"THE MAIN FORCE IS COMING",2},
         {delivered,8000,say,0,"MINING QUOTA MET"},
         {relayLost,0,lose,0,"THE RELAY HAS FALLEN"},
         {cleared,0,win,0,"THE RELAY STANDS",3,4}},
        {{"KEEP THE RELAY STANDING",relayLost,0,0},{"DELIVER 8000 CREDITS",delivered,8000,4},{"BEAT ALL THREE WAVES",cleared,3,6}},
        {{61,15,{{guard,5},{eagle,2}}},{61,48,{{guard,4},{eagle,3},{broadsword,1}}},
         {61,31,{{guard,4},{eagle,3},{broadsword,3},{trooper,2}}}}};
    all[1]={"MANUAL SIGNAL",
        {"COMMAND WANTS THE RAIDERS DRAWN OUT.","PRESS B TO SEND THE SIGNAL. EACH ONE","BRINGS A WAVE. THREE IN 15 MINUTES."},
        {{signal,1,wave,0,"SIGNAL SENT   /   THE NORTH PASS ANSWERS"},
         {signal,2,wave,1,"SIGNAL SENT   /   THE SOUTH PASS ANSWERS"},
         {signal,3,wave,2,"SIGNAL SENT   /   BOTH PASSES ANSWER"},
         {relayLost,0,lose,0,"THE RELAY HAS FALLEN"},
         {clock,minutes(15),lose,0,"OUT OF TIME"},
         {cleared,0,win,0,"THE VALLEY IS CLEAR",3}},
        {{"KEEP THE RELAY STANDING",relayLost,0,0},{"SEND THREE SIGNALS   B",signal,3,3},{"BEAT EVERY WAVE IN 15 MINUTES",clock,minutes(15),6}},
        {{61,15,{{guard,4},{eagle,3},{trooper,1}}},{61,48,{{broadsword,3},{eagle,3},{trooper,2}}},
         {61,31,{{broadsword,4},{hydra,2},{liberator,1},{cyclops,2},{guard,4}}}},3};
    all[2]={"TWIN PASSES",
        {"THE RAIDERS HAVE A BASE OF THEIR OWN.","THEY MINE AND BUILD WHAT THEY SEND.","BREAK THREE ATTACKS, OR THEIR YARD."},
        {{relayLost,0,lose,0,"THE RELAY HAS FALLEN"},
         {repelled,1,say,0,"FIRST ATTACK BROKEN"},
         {repelled,2,say,0,"SECOND ATTACK BROKEN"},
         {repelled,3,win,0,"THE PASSES ARE OURS"}},
        {{"KEEP THE RELAY STANDING",relayLost,0,0},{"BREAK THREE ATTACKS",repelled,3,4},{"OR DESTROY THE EAST YARD",cleared,-1,0}},
        {}};
    all[3]={"BEACON RUN",
        {"AN OLD BEACON STANDS IN THE NORTH PASS.","REACH IT IN TWO MINUTES AND HOLD FOR","THREE SECONDS. THEN BREAK THREE ATTACKS."},
        {{holding,38,link,0,"BEACON LINKED   /   THE PASS IS IN VIEW"},
         {relayLost,0,lose,0,"THE RELAY HAS FALLEN"},
         {clock,minutes(2),lose,0,"THE BEACON WENT DARK"},
         {repelled,3,win,0,"THE PASSES ARE OURS",1}},
        {{"LINK THE BEACON IN 2 MINUTES",holding,38,1},{"KEEP THE RELAY STANDING",relayLost,0,0},{"BREAK THREE ATTACKS",repelled,3,4}},
        {},0,cell(31,15)};
    return all;
}
}
const Mission& mission(int n) {
    static const auto all=makeMissions();
    return all.at(std::size_t(n));
}
Match Match::begin(const Setup& s,const std::filesystem::path& maps) {
    Match m;
    m.setup=s;
    auto& w=m.world;
    if (s.mode==Mode::sandbox) { w=World::start(s.map); return m; }
    if (s.map<0 || s.map>=(s.mode==Mode::story?missions:fields) || s.level<0 || s.level>=levels || s.seed<1 || s.fog<1 || s.fog>2)
        throw std::invalid_argument("match setup");
    m.cpu.level=s.level; m.cpu.random=std::uint32_t(s.seed)*2654435761u|1u;
    if (s.fourWay()) {
        if (!readMap(maps/"FourRivers.map",w) || w.sides()!=4) throw std::runtime_error("FourRivers.map");
        for (int i=0;i<4;++i) {
            const auto* yard=w.get(w.first(i,hq));
            if (!yard || yard->pos!=riverStart[i]) throw std::runtime_error("FourRivers.map start");
        }
        for (int i=0;i<2;++i) {
            auto& ai=m.rivals[i];
            ai.side=i+2; ai.level=s.level; ai.builds=true;
            ai.random=(m.cpu.random^((i+1)*2246822519u))|1u;
        }
    } else if (s.mode==Mode::skirmish && s.map) w=World::start(s.map-1);
    else {
        w=World::start(2);
        crossing(w);
        put(w,0,hq,4,30);
        if (s.mode==Mode::skirmish || s.map>=2) put(w,1,hq,width-4-spec[hq].w,30);
    }
    w.regrowth=1;
    for (auto& t:w.team) t.credits=s.funds;
    if (s.mode==Mode::story) w.light={};
    if (s.mode==Mode::skirmish) {
        m.cpu.builds=true;
        // Outposts start complete. The empty map waits for what the player puts there.
        if (s.map<2) for (int side=0;side<2;++side) {
            const auto* base=w.get(w.first(side,hq));
            const int x=side?col(base->pos)-2:col(base->pos)+4,y=row(base->pos);
            put(w,side,eagle,x,y); put(w,side,guard,x,y+1); put(w,side,guard,x,y-1);
        }
    } else {
        m.relay=put(w,0,command,22,33);
        put(w,0,generator,4,26); put(w,0,processor,5,34); put(w,0,hrc,9,26);
        put(w,0,bullpup,9,37);
        for (int y:{28,30,34,36}) put(w,0,guard,25,y);
        w.team[0].credits=3000;
        if (s.map>=2) {
            put(w,0,vts,9,30); put(w,0,generator,1,26); put(w,0,eagle,26,15); put(w,0,eagle,26,48);
            m.cpu.builds=true;
            put(w,1,generator,58,26); put(w,1,processor,56,34); put(w,1,hrc,52,26); put(w,1,vts,52,30);
            put(w,1,generator,61,26); put(w,1,bullpup,54,38);
            w.team[0].credits=3500; w.team[1].credits=3500;
            if (valid(mission(s.map).beacon)) {
                for (int y:{13,15,17}) put(w,1,guard,33,y);
                put(w,1,broadsword,35,15);
            }
            m.cpu.known.push_back({w.get(m.relay)->pos,command,m.relay});
        }
    }
    w.fog=s.fog;
    m.survey();
    w.settle();
    return m;
}
void Match::survey() {
    for (int side=0;side<world.sides();++side) if (const auto* base=world.get(world.first(side,hq))) {
        const int x=col(base->pos),y=row(base->pos);
        for (int p=0;p<tiles;++p) {
            const bool known=setup.fourWay()?sq(2*(col(p)-x)-3)+sq(2*(row(p)-y)-3)<=sq(30):
                                             sq(col(p)-x-1)+sq(row(p)-y)<=sq(15);
            if (known) world.sight[p]|=1<<side;
        }
    }
    world.reveal();
}
bool Match::signal() {
    const auto* s=story();
    if (!s || signals>=s->signals || world.result) return false;
    ++signals;
    return true;
}
int Match::progress(When what) const {
    switch (what) {
        case When::clock: return world.ticks;
        case When::delivered: return world.team[0].delivered;
        case When::holding: return held;
        case When::repelled: return cpu.broken;
        case When::signal: return signals;
        case When::relayLost: { const auto* a=world.get(relay); return a && a->side==0?a->hp*100/a->def().hp:0; }
        case When::cleared: {
            int n=0;
            if (const auto* s=story()) for (std::size_t i=0;i<s->rules.size();++i)
                n+=int(s->rules[i].then==Then::wave && fired[i]);
            return n;
        }
    }
    return 0;
}
std::string Match::title() const {
    return setup.mode==Mode::sandbox?"BASIN":setup.mode==Mode::story?story()->title:fieldNames[setup.map];
}
void Match::script() {
    const auto& s=*story();
    if (valid(s.beacon) && !linked) {
        bool friends=false,foes=false;
        for (const auto& a:world.all) if (a.alive() && portable(a.kind) && span(a.pos,s.beacon)<=s.reach)
            (a.side?foes:friends)=true;
        held=friends && !foes?held+1:0;
    }
    const auto before=fired;
    const int now=world.ticks;
    auto ready=[&](std::size_t i) {
        const auto& r=s.rules[i];
        if (before[i] || (r.after && !before[r.after-1]) || (r.also && !before[r.also-1])) return false;
        if (r.then==Then::lose && r.when==When::clock && linked) return false;
        switch (r.when) {
            case When::clock: return now-(r.after?before[r.after-1]:0)>=r.value;
            case When::relayLost: return progress(When::relayLost)==0;
            case When::cleared:
                return std::none_of(world.all.begin(),world.all.end(),[](const auto& a){
                    return a.alive() && a.side==1 && portable(a.kind) && a.def().period; });
            default: return progress(r.when)>=r.value;
        }
    };
    // Defeat is settled before victory, both before anything else.
    for (Then kind:{Then::lose,Then::win,Then::wave,Then::link,Then::say})
        for (std::size_t i=0;i<s.rules.size();++i) if (s.rules[i].then==kind && ready(i)) {
            const auto& r=s.rules[i];
            fired[i]=now; news.push_back(r.text);
            if (kind==Then::lose || kind==Then::win) { world.result=kind==Then::win?1:2; return; }
            if (kind==Then::link) linked=1;
            if (kind!=Then::wave) continue;
            const auto& wave=s.waves[std::size_t(r.arg)];
            std::vector<int> ids;
            // Three quarters of it on easy, half as much again on hard.
            for (const auto& [k,n]:wave.units) for (int j=0;j<(n*(setup.level==2?6:3+setup.level)+2)/4;++j)
                for (int d=0;d<400;++d) {
                    const int p=cell(wave.x-d/21,wave.y+((d%21)%2?1:-1)*((d%21+1)/2));
                    if (!valid(p)) continue;
                    if (const int id=world.spawn(1,k,p)) { ids.push_back(id); break; }
                }
            const auto* goal=world.get(relay);
            cpu.attack(world,ids,goal?goal->pos:cell(22,33));
        }
    if (linked && valid(s.beacon)) for (int p=0;p<tiles;++p)
        if (sq(col(p)-col(s.beacon))+sq(row(p)-row(s.beacon))<=64) world.sight[p]|=5;
}
void Match::step() {
    news.clear();
    const int previous=world.eliminated;
    world.step();
    if (free() || world.result) return;
    if (world.active(1)) cpu.think(world);
    if (setup.fourWay()) {
        for (auto& ai:rivals) if (world.active(ai.side)) ai.think(world);
        for (int i=1;i<4;++i) if ((world.eliminated^previous)&(1<<i))
            news.push_back(std::string(riverColors[i])+" ELIMINATED");
    }
    if (setup.mode==Mode::story) script();
}

namespace {
std::uint32_t digest(const std::string& s) {
    std::uint32_t v=2166136261u;
    for (unsigned char c:s) v=(v^c)*16777619u;
    return v;
}
// Everything but the world, as plain numbers.
template<class C,class F> void commanderNumbers(C& c,F visit) {
    int builds=c.builds;
    visit(builds); visit(c.side); visit(c.level); visit(c.random);
    if constexpr (!std::is_const_v<C>) c.builds=builds!=0;
    for (auto* v:{&c.phase,&c.stage,&c.target,&c.since,&c.nextRaid,&c.waves,&c.broken,&c.scout,&c.infantry,&c.vehicles}) visit(*v);
    int n=int(c.raid.size()),k=int(c.known.size());
    visit(n); visit(k);
    if (n<0 || n>limit || k<0 || k>tiles) throw std::runtime_error("match sizes");
    if constexpr (!std::is_const_v<C>) { c.raid.resize(std::size_t(n)); c.known.resize(std::size_t(k)); }
    for (auto& v:c.raid) visit(v);
    for (auto& v:c.known) { visit(v.pos); visit(v.kind); visit(v.id); }
}
template<class M,class F> void numbers(M& m,F visit) {
    int mode=int(m.setup.mode);
    visit(mode); visit(m.setup.map); visit(m.setup.level); visit(m.setup.funds); visit(m.setup.fog); visit(m.setup.seed);
    if constexpr (!std::is_const_v<M>) m.setup.mode=Mode(mode);
    commanderNumbers(m.cpu,visit);
    if (m.setup.fourWay()) for (auto& ai:m.rivals) commanderNumbers(ai,visit);
    for (auto& v:m.fired) visit(v);
    for (auto* v:{&m.relay,&m.held,&m.signals,&m.linked}) visit(*v);
}
bool sane(const Match& m) {
    const auto& s=m.setup;
    if ((s.mode!=Mode::skirmish && s.mode!=Mode::story) || s.map<0 || s.map>=(s.mode==Mode::story?missions:fields) ||
        s.level<0 || s.level>=levels || s.fog<1 || s.fog>2 || s.seed<1 || s.funds<0 || s.funds>1000000) return false;
    if (m.world.sides()!=(s.fourWay()?4:2)) return false;
    for (int side=1;side<m.world.sides();++side) {
        const auto& c=side==1?m.cpu:m.rivals[side-2];
        if (c.level!=s.level || c.side!=side || !c.random || c.phase<0 || c.phase>2 ||
            (c.stage!=-1 && !valid(c.stage)) || (c.target!=-1 && !valid(c.target)) ||
            (s.fourWay() && !c.builds)) return false;
        for (const auto& k:c.known) if (!valid(k.pos) || k.kind<hrc || k.kind>=count || k.id<0) return false;
        for (int v:{c.since,c.nextRaid,c.waves,c.broken,c.scout,c.infantry,c.vehicles}) if (v<0) return false;
    }
    for (int v:{m.relay,m.held,m.signals,m.linked}) if (v<0) return false;
    for (int v:m.fired) if (v<0 || v>m.world.ticks) return false;
    return m.linked<=1 && (m.tools() || m.world.fog==s.fog);
}
}
std::string encode(const Match& m) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    numbers(m,[&](auto v){ out<<v<<' '; });
    const auto body=out.str()+"\n"+encode(m.world);
    return "MATCH-1 "+std::to_string(digest(body))+"\n"+body;
}
bool decode(const std::string& bytes,Match& out) {
    try {
        const auto a=bytes.find('\n'),b=a==std::string::npos?a:bytes.find('\n',a+1);
        if (b==std::string::npos || a>32) return false;
        if (bytes.substr(0,a)!="MATCH-1 "+std::to_string(digest(bytes.substr(a+1)))) return false;
        Match m;
        std::istringstream in(bytes.substr(a+1,b-a-1));
        in.imbue(std::locale::classic());
        numbers(m,[&](auto& v){ if (!(in>>v)) throw std::runtime_error("match numbers"); });
        if (!decode(bytes.substr(b+1),m.world) || !sane(m) || encode(m)!=bytes) return false;
        out=std::move(m); return true;
    } catch (const std::exception&) { return false; }
}
bool read(const std::filesystem::path& file,Match& m) {
    try {
        const auto n=std::filesystem::file_size(file);
        if (n>2200*1024) return false;
        std::string data(std::size_t(n),'\0');
        std::ifstream src(file,std::ios::binary);
        return src.read(data.data(),std::streamsize(n)) && decode(data,m);
    } catch (...) { return false; }
}
bool write(const std::filesystem::path& file,const Match& m) {
    namespace fs=std::filesystem;
    try {
        auto tmp=file,old=file;
        tmp+=".new"; old+=".bak";
        { std::ofstream out(tmp,std::ios::binary|std::ios::trunc); out<<encode(m); out.close(); if (!out) return false; }
        Match test;
        if (!read(tmp,test) || test!=m) return false;
        if (fs::exists(file) && read(file,test)) fs::copy_file(file,old,fs::copy_options::overwrite_existing);
        fs::rename(tmp,file);
        return true;
    } catch (...) { return false; }
}
}
