#pragma once
#include "wi/fleet.hpp"
#include <algorithm>
#include <cmath>
#include <array>
#include <filesystem>
#include <string>
#include <cstdint>

namespace wi::basin {
constexpr int width=64,height=64,tiles=width*height,limit=1100,queueMax=50;
constexpr int maxSides=4;
constexpr int cell(int x,int y) { return x>=0 && x<width && y>=0 && y<height?y*width+x:-1; }
constexpr bool valid(int p) { return p>=0 && p<tiles; }
constexpr int col(int p) { return p%width; }
constexpr int row(int p) { return p/width; }
constexpr int offset(int p,int x,int y) { return cell(col(p)+x,row(p)+y); }
constexpr int orderMax=16;
// The original distance table, in whole tiles. A diagonal neighbour is one
// tile away and (2,1) is two. Within five tiles it equals d*d<=r*(r+1).
constexpr int metric(int dx,int dy) {
    constexpr int rows[10][10]={
        {0,1,2,3,4,5,6,7,8,9},{1,1,2,3,4,5,6,7,8,9},{2,2,3,4,4,5,6,7,8,9},{3,3,4,4,5,6,7,8,9,9},
        {4,4,4,5,6,6,7,8,9,10},{5,5,5,6,6,7,8,9,9,10},{6,6,6,7,7,8,8,9,10,11},{7,7,7,8,8,9,9,10,11,11},
        {8,8,8,9,9,9,10,11,11,12},{9,9,9,9,10,10,11,11,12,13}};
    dx=dx<0?-dx:dx; dy=dy<0?-dy:dy;
    return dx>9 || dy>9?(dx>dy?dx:dy):rows[dx][dy];
}
constexpr int span(int a,int b) { return metric(col(a)-col(b),row(a)-row(b)); }
enum Kind { guard,trooper,raider,eagle,broadsword,hydra,liberator,cyclops,bullpup,dominion,
    hrc,processor,generator,hq,vts,warehouse,wall,gatling,rocket,count };
struct Spec {
    const char *name,*image;
    int price,hp,speed,w,h,watts,duration,range,period,infantry,vehicle,building;
};
// Single-player values. Time units are 80 ms except the UI's 60 Hz clock.
inline constexpr std::array<Spec,count> spec{{
    {"GUARD","ShortRangeInfantry",150,39,18,1,1,0,200,2,10,9,3,3},
    {"TROOPER","LongRangeInfantry",300,50,11,1,1,0,200,3,20,6,17,6},
    {"RAIDER","TakeoverSpecialist",550,50,10,1,1,0,200,1,13,0,0,0},
    {"EAGLE","MachineGunVehicle",300,75,24,1,1,0,200,3,13,8,4,4},
    {"BROADSWORD","LightTank",450,125,16,1,1,0,200,3,19,6,9,15},
    {"HYDRA","RocketVehicle",450,100,14,1,1,0,200,3,16,5,20,8},
    {"LIBERATOR","MediumTank",600,150,15,1,1,0,200,3,13,16,6,4},
    {"CYCLOPS","Artillery",500,50,10,1,1,0,200,4,38,7,24,48},
    {"BULLPUP","GalaxMiner",600,200,14,1,1,0,200,0,0,0,0,0},
    {"DOMINION","MobileHeadquarters",1200,200,12,1,1,0,200,0,0,0,0,0},
    {"BARRACKS","Barracks",1000,250,0,3,3,-10,187,0,0,0,0,0},
    {"PROCESSOR","Processor",1500,350,0,3,2,-10,187,0,0,0,0,0},
    {"GENERATOR","Generator",750,200,0,2,2,40,125,0,0,0,0,0},
    {"CONSTRUCTION YARD","ConstructionYard",750,500,0,4,4,0,187,0,0,0,0,0},
    {"VTS","VehicleTransportStation",1250,300,0,3,2,-10,187,0,0,0,0,0},
    {"WAREHOUSE","Warehouse",750,200,0,2,2,-7,187,0,0,0,0,0},
    {"WALL","Wall00",100,300,0,1,1,0,12,0,0,0,0,0},
    {"GATLING","MachineGunTower",750,150,0,1,1,-10,125,3,17,16,5,6},
    {"ROCKET TOWER","RocketTower",850,150,0,1,1,-10,125,3,19,6,18,6},
}};
constexpr bool portable(int k) { return k<hrc; }
constexpr bool factory(int k) { return k==hrc || k==vts; }
// -1 is a legacy placement. Facing 0..3 is clockwise from the authored view.
// Footprints and lanes belong to the simulation, never to optional artwork.
constexpr bool rotatable(int k) { return k==hrc || k==vts || k==generator || k==hq; }
inline constexpr Spec warFactory=[] {
    Spec s=spec[vts]; s.w=s.h=4; s.name="WAR FACTORY"; return s;
}();
constexpr const Spec& footprint(int k,int facing) {
    return k==vts && facing>=0?warFactory:spec[k];
}
struct Apron {
    std::array<int,6> cells{};
    int size=0;
    auto begin() const { return cells.begin(); }
    auto end() const { return begin()+size; }
    bool contains(int p) const { return valid(p) && std::find(begin(),end(),p)!=end(); }
};
// Only the chosen direction reserves space. The first entries are landing
// cells (near then far for infantry), the last two vehicle cells are lanes.
inline Apron apron(int k,int pos,int facing,bool parking=false) {
    Apron a;
    if (!factory(k) && k!=processor) return a;
    const auto& d=footprint(k,facing);
    auto add=[&](int x,int y) {
        for (int i=0;i<facing;++i) { int t=x; x=d.w-1-y; y=t; }
        a.cells[a.size++]=offset(pos,x,y);
    };
    if (facing<0 || !factory(k)) {
        for (int y=0;y<1+int(parking && k==processor);++y)
            for (int x=0;x<d.w;++x) add(x,d.h+y);
    } else if (k==hrc) { add(2,3); add(3,2); }
    else { add(4,4); add(3,4); add(4,3); }
    return a;
}
// Space for units walking out and for trucks docking at a processor.
constexpr int exitRows(int k) { return k==processor?2:int(factory(k)); }
constexpr bool constructible(int k) { return (k>=hrc && k<=warehouse && k!=hq) || k==gatling || k==rocket; }
constexpr bool turreted(int k) { return (k>=eagle && k<=liberator) || k==gatling || k==rocket; }
constexpr bool tower(int k) { return k==gatling || k==rocket; }
// Firing interval in hundredths of a second, for comparing damage rates.
constexpr int interval(int k) {
    constexpr int table[]{75,160,100,100,150,125,100,300};
    return k<=cyclops?table[k]:k==gatling?133:k==rocket?150:0;
}
constexpr int hitOn(int from,int to) {
    const auto& gun=spec[from];
    return to<eagle?gun.infantry:portable(to)?gun.vehicle:gun.building;
}
// Automatic weapons land three hits per burst and twin cannons two.
constexpr int volleys(int k) { return k==eagle || k==gatling?3:k==liberator?2:1; }
// Hit points removed by a complete burst, including per-round rounding.
constexpr int burstHit(int from,int to) { return hitOn(from,to)/volleys(from)*volleys(from); }
constexpr int oreValue=10;
constexpr int cadence(int k) { return k==eagle?3:2; }
constexpr int velocity(int k) {
    return k==trooper || k==hydra || k==rocket?85:k==broadsword || k==liberator || k==cyclops?128:256;
}
// As in the original: a new building within three tiles of the base, a
// tower within four. Towers never extend the base.
constexpr int buildReach(int k) { return tower(k)?4:3; }
constexpr int dockIn=25,dockOut=25;
constexpr int capacity(int k) { return k==processor?3000:k==warehouse?5000:0; }
constexpr int cost(int k) { return spec[k].price; }
constexpr int duration(int k) { return spec[k].duration; }
enum Activity { idle,travel,attack,seek,haul,sweep,guarding,barrage,defend,escort,patrol,settling };
// placed remains the legacy visual cue. Rules 8+ use the actor clock instead.
enum Event { destroyed,shot,forced,built,taken,expanded,salvaged,wounded,placed };
constexpr int legacyFade=25,buildUp=50,sellDown=50; // 80 ms per simulation tick
struct Effect {
    int kind,side,origin,dest,start,due,end,target,damage;
    int from=0,facing=-1;
    bool operator==(const Effect&) const=default;
};
// Dispatch is 63 samples at 30 Hz. A recruit enters the field during
// samples 15..42, crossing the threshold before the shutters close.
constexpr int doorOpen=7,doorCycle=27,walkOut=10;
// T48 uses the same 360 CY02 poses at 30 Hz, but loops only the weld.
struct YardCycle {
    int delay=0;           // paid ticks of the next job during the previous return
    int pose=-1,ready=-1;  // work pose and world tick at completion
    static int working(int frame) { return frame<150?frame:150+(frame-150)%120; }
    // Return the next dry/finish pose, or zero once parked.
    int returning(int frame) const;
    bool operator==(const YardCycle&) const=default;
};
struct Actor {
    int id=0,side=0,kind=0,pos=0,hp=0;
    int action=idle,goal=-1,target=0,cargo=0,timer=0,home=0;
    atlas::Timing motion{};
    int next=-1,dir=2,delay=0,aim=-1,flash=0;
    // A yard's work runs to its building's duration times 100. enabled is 0
    // while a yard's building or a factory's current job is on hold.
    int work=0,paid=0,n=0,rally=-1,repair=0,freeMiner=0;
    int wait=0,stops=0,enabled=1;
    int last=-1;
    int dispatch=0,recruit=-1,exitFrom=-1;
    int facing=-1,exitFacing=-1; // Placement and walk-out headings are independent.
    int cancelTick=-1;
    // Saved transition, independent of work, door and fan clocks. Level is Q12.
    int lightTick=-1, lightFrom=0, fadingLane=0;
    static double eased(double frame,double length) {
        const double t=std::clamp(frame/length,0.,1.);
        return t*t*(3.-2.*t);
    }
    double roomLevel(int now,double fraction=0.) const {
        if (dispatch) {
            if (n || exitBlocked()) return 1.;
            const double frame=(dispatch-1+fraction)*4.8;
            return kind==hrc?1.-eased(frame-102,23):1.-eased(frame-176,27);
        }
        if (lightTick<0) return n?1.:0.;
        const double start=lightFrom/4096.;
        const double t=eased((now-lightTick+fraction)*4.8,n?24.:18.);
        return start+((n?1.:0.)-start)*t;
    }
    void changeRoom(int now,int lane=0) {
        if (!factory(kind) || facing<0 || dispatch) return;
        lightFrom=int(roomLevel(now)*4096.+.5);
        lightTick=now;
        fadingLane=std::max(lane,0);
    }
    int openAt() const { return kind==vts?16:doorOpen; }
    int cycleTicks() const { return kind==vts?43:doorCycle; }
    int crossing() const { return kind>=eagle?13:walkOut; }
    bool exitBlocked() const { return recruit>=0 && dispatch>openAt(); }
    YardCycle yard;
    int credit=0,oldDir=2,ticket=0,service=0,receipt=0,repeat=-1,born=0;
    // pos is always the cell under the hull and next the one it will stop
    // in. The leg between them runs from one map pixel to another, 32 to a
    // cell. lean is how far off its centre a unit at rest stands, and bound
    // and within are the order it last set off for.
    atlas::Point from{},to{},lean{};
    int bound=-1,within=0;
    struct Spot { double x,y; };
    Spot display(int ticks,double fraction) const {
        auto p=place(fraction);
        if (exitFrom<0) return p;
        const double t=std::clamp((ticks-born+fraction)/crossing(),0.,1.);
        if (exitFacing>=0) {
            // Start just inside the wall on the axis of the assigned bay.
            const int widthPx=kind>=eagle?128:96;
            const double x=col(exitFrom)*32.,y=row(exitFrom)*32.;
            const double u=std::clamp(p.x-x,16.,double(widthPx-16));
            const double v=std::clamp(p.y-y,16.,double(widthPx-16));
            return {std::lerp(x+u,p.x,t),std::lerp(y+v,p.y,t)};
        }
        // Near threshold on the centred 111 px canvas. Keep the reserved
        // landing cell stationary for Atlas while the sprite walks out.
        return {std::lerp(col(exitFrom)*32.+50,p.x,t),std::lerp(row(exitFrom)*32.+69,p.y,t)};
    }
    // New legs begin on a whole pixel. What that rounds away, in 1/256 of a
    // pixel, fades out over the first few updates instead of showing.
    atlas::Point slip{};
    static constexpr int settleIn=8;
    Spot place(double offset=0) const {
        auto p=track(offset);
        const double left=std::max(0.,1-(motion.elapsed+offset)/settleIn)/256;
        if (next>=0) { p.x+=slip.x*left; p.y+=slip.y*left; }
        return p;
    }
    Spot track(double offset=0) const {
        if (next<0) return {col(pos)*32.+16+lean.x,row(pos)*32.+16+lean.y};
        const double f=motion.fraction(offset);
        return {from.x+(to.x-from.x)*f,from.y+(to.y-from.y)*f};
    }
    std::array<int,orderMax> route{},orders{},refs{};
    int post=-1,patch=-1,press=0;
    // Turret bearing in sixteenths from north, the target a tower is
    // holding, the last alarm passed to its neighbours, and a field that
    // could not be reached.
    int turret=4,lock=0,alarm=0,avoid=-1;
    void clearOrders();
    void onward();
    std::array<int,queueMax> queue{};
    bool canPayTraining(int credits) const {
        return n && (kind!=hrc || credits>0) &&
               credits>=cost(queue[0])*(work+1)/duration(queue[0])-paid;
    }
    bool alive() const { return id>0 && hp>0; }
    bool ready() const { return alive(); }
    // Signed (start tick + 1). Zero is the normal operating state. This
    // belongs to the actor, not the bounded list of transient effects.
    int transition=0;
    // Replay context only. Saves resume with current rules. Both replay
    // endpoints reconstruct this bit from the tape revision, never the art.
    bool legacyConnection=false;
    bool connected() const { return !transition || legacyConnection; }
    bool selling() const { return transition<0; }
    // HP and meters stay live. Both directions use the intact material until
    // completion. Death is handled separately by the existing wreck event.
    bool damagedAppearance() const { return !transition && hp*2<def().hp; }
    bool operating() const { return ready() && connected() && !selling(); }
    int transitionStart() const { return (selling()?-transition:transition)-1; }
    int transitionTicks() const { return selling()?sellDown:buildUp; }
    int remaining(int now) const { return transition?transitionTicks()-(now-transitionStart()):0; }
    bool canSell() const { return ready() && !transition && !portable(kind) && kind!=wall; }
    const Spec& def() const { return footprint(kind,facing); }
    bool covers(int p) const;
    int range(int p) const;
    bool operator==(const Actor&) const=default;
};
// Updates since a resting unit last shifted its weight. Every so often it
// looks around, and half of the time turns an eighth.
constexpr int restless=73;
inline int fidget(const Actor& a,int ticks) { return (ticks+a.id*37)%restless; }
struct Scar {
    int x,y,kind;
    bool operator==(const Scar&) const=default;
};
constexpr int scarMax=300,corpse=125,wreck=100;
struct Faction {
    int credits=5000,delivered=0,spent=0;
    int trained=0,builtCount=0,kills=0,lost=0,captured=0;
    bool operator==(const Faction&) const=default;
};
struct Grid { int power=0,load=0,storage=0,depots=0,mobiles=0,structures=0;
    bool brownout() const { return power<load; }
};
// A full day is 750 updates per game minute. origin is a save-game
// property only. A .map starts at its authored phase with a fresh clock.
struct Daylight {
    enum Phase { dawn, day, dusk, night };
    int start=day,minutes=0,origin=0;
    bool validAt(int tick) const {
        return start>=dawn && start<=night && minutes>=0 && minutes<=120 &&
               origin<=tick && (minutes?origin>-minutes*750:!origin);
    }
    double position(int tick,double fraction=0) const {
        if (!minutes) return start;
        const int period=minutes*750;
        const double p=start+4.*(((tick-origin)%period)+fraction)/period;
        return p>=4?p-4:p;
    }
    int nearest(int tick) const { return int(position(tick)+.5)%4; }
    void changePeriod(int tick,int length) {
        // Preserve the time of day when changing speed. On a longer cycle
        // its notional start can lie before the first simulation update.
        const int elapsed=minutes?(tick-origin)%(minutes*750):0;
        origin=tick-(minutes?(elapsed*length+minutes/2)/minutes:0);
        minutes=length;
    }
    bool operator==(const Daylight&) const=default;
};
// Playback chooses the rules of the recording. A normal game, including a
// resumed save, always uses current rules. Values are stable on disk in V2.
enum class Rules { original=1, campaigns=2, queues=3, vision=4, flow=5, facings=6, clearance=7, structures=8, vulnerableSites=9, isolatedSites=10, commanders=11 };
inline constexpr Rules currentRules=Rules::commanders;
inline bool legacyProtection(const Actor& a,Rules rules) {
    return rules==Rules::structures && a.transition!=0;
}
struct World {
    Daylight light;
    int ticks=0,serial=1,regrowth=0;
    std::vector<Faction> team=std::vector<Faction>(2);
    int sides() const { return int(team.size()); }
    int sideMask() const { return (1<<sides())-1; }
    int eliminated=0;
    // Per-side settings are supplied by the match, independent of ownership.
    std::array<int,maxSides> alliance{},banner{0,1,2,3},starts{-1,-1,-1,-1};
    bool allied(int a,int b) const { return a==b || (alliance[a] && alliance[a]==alliance[b]); }
    bool active(int side) const { return side>=0 && side<sides() && !(eliminated&(1<<side)); }
    std::vector<int> ore=std::vector<int>(tiles),rock=ore,vein=ore;
    // Maps carry ground, roads, water and bridge decks. Atlas still uses rock.
    // An empty layer means the original, generated layout.
    std::string land;
    char surface(int p) const;
    bool horizontalBridge(int p) const;
    bool landscape(int p,char material);
    std::vector<Actor> all=std::vector<Actor>(limit);
    int transit=0,legs=0,following=0,yields=0;
    atlas::Pullout escape;
    // 0: everything, 1: explored ground goes dark again, 2: the original,
    // where explored ground stays in view.
    int fog=0;
    int bases=0,result=0;
    std::vector<Effect> effects;
    // Scorch marks, oldest first. Positions are 1/32 tile.
    std::vector<Scar> scars;
    bool fireAt(int id,int dest);
    bool protect(int id,int p,bool patrolRoute=false,int ally=0);
    std::vector<int> sight=std::vector<int>(tiles);
    // Low bits remember exploration, high bits are the current sight of each side.
    int sightBits(int side) const { return ((1<<sides())|1)<<side; }
    bool visible(int side,int p) const { return valid(p) && (!fog || (sight[p]&(fog==2?sightBits(side):1<<(sides()+side)))); }
    bool known(int side,int p) const { return valid(p) && (!fog || (sight[p]&(1<<side))); }
    bool seen(int side,const Actor& a) const;
    void reveal(Rules rules=currentRules);
    void settle(Rules rules=currentRules);
    int docked(int plant) const;
    int nextTicket=1,receipts=0;
    bool protectedCell(int p,int ignore=0) const;
    bool safe() const;
    void route(const std::vector<atlas::Request>& intents,Rules rules=currentRules);
    static atlas::Kind body(int k);
    static World start(int preset=0);
    int index(int id) const;
    Actor* get(int id);
    const Actor* get(int id) const;
    int at(int p) const;
    int first(int side,int kind) const;
    int producer(int team,int kind,int preferred=0,Rules rules=currentRules) const;
    bool blockedRally(const Actor& barracks,int dest) const;
    Grid grid(int side) const;
    bool powered(const Actor& a) const;
    const char* requirement(int side,int kind) const;
    // Buildings come out of the yard finished and are then placed. One is
    // under way per side at a time. building() is the yard making it.
    int constructionPace(int side) const;
    int building(int side) const;
    bool finished(int side) const;
    const char* place(int side,int pos,int facing=-1,Rules rules=currentRules);
    bool fits(int kind,int pos,int ignore=0,int facing=-1) const;
    bool near(int side,int pos,int kind,int facing=-1) const;
    int spawn(int side,int kind,int pos,int facing=-1);
    const char* order(int id,int kind,int pos=-1);
    const char* direct(int id,int dest,bool append=false,bool attackMove=false);
    bool cancel(int id);
    // OpenD2K's right click on a unit: the first holds every factory of the
    // side making it, later ones take one off the queues, the unpaid tail
    // first. 0 when none is queued, 1 when held, 2 when one is removed.
    int hold(int side,int kind);
    // Takes a held unit off hold. False when none of that kind is held.
    bool resume(int side,int kind);
    bool sell(int id,Rules rules=currentRules);
    bool deploy(int id,int at=-1);
    // Drive to a chosen site and unfold there. at is the HQ's north-west tile.
    const char* settleAt(int id,int at,int facing=-1);
    bool canSettle(int id,int at) const;
    bool erase(int id);
    bool paint(int pos,int amount);
    void step(Rules rules=currentRules);
    void regrow();
    const Actor* acquire(const Actor& a,int from,int range,bool towers) const;
    // Read-only view of the same clearance decision used by release().
    int productionLane(const Actor& a) const {
        return a.kind==hrc && a.n && a.facing>=0?openLane(a,a.queue[0],currentRules):0;
    }
    int dispatchLane(const Actor& a) const {
        return factory(a.kind) && a.recruit>=0?openLane(a,a.recruit,currentRules):-1;
    }
    bool operator==(const World&) const=default;
private:
    void signal(const Actor& a,int event);
    void retire(Actor& a,bool take=false,int owner=0);
    void completeSale(Actor& a);
    void produce(Actor& a,Rules rules);
    void move(Actor& a,int to,int range,int object=0);
    std::vector<atlas::Request> requests;
    void gather(Actor& a);
    void book(int side,int amount,bool refund);
    void act(Actor& a);
    void fire(Actor& a,int pos,const Actor* enemy);
    bool aim(Actor& a,int pos);
    int score(const Actor& a,const Actor& b) const;
    void alarm(Actor& a,int assailant);

    int approach(int from,int goal,bool parking=false,const Apron* exit=nullptr) const;
    int findOre(const Actor& a) const;
    int findPlant(const Actor& a,int skip=0) const;
    void impacts(Rules rules);
    int openLane(const Actor& a,int kind,Rules rules) const;
    void clearExit(const Actor& a);
    int release(Actor& a,int kind,Rules rules=currentRules);
};
std::string encode(const World& w);
bool decode(const std::string& bytes,World& out);
bool write(const std::filesystem::path& file,const World& w);
bool read(const std::filesystem::path& file,World& w);
bool incompatibleSave(const std::filesystem::path& file);
bool readMap(const std::filesystem::path& file,World& w);
bool writeMap(const std::filesystem::path& file,const World& w);
}
