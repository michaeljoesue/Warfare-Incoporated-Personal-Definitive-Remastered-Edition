#pragma once
#include "wi/atlas.hpp"
#include <array>
#include <utility>
#include <cstdint>

namespace wi::atlas {
enum class Kind { infantry, light, heavy, miner };
// Sandbox segments have independent clocks. Zero duration retains the
// common progress contract of the original Atlas exercises.
// entry and exit are the updates lost to speeding up and braking. Either
// ramp lasts twice as long and covers half of its length in cruise.
struct Timing {
    int duration=0,elapsed=0,entry=0,exit=0;
    int remaining() const { return duration-elapsed; }
    double fraction(double offset=0) const;
    bool operator==(const Timing&) const=default;
};
struct Body {
    Point start, end;
    Kind kind;
    int group;
    int wait=0, longest=0;
    double facing=0, turn=0;
    Timing motion{};
    bool moving() const { return start!=end; }
    int radius() const { return std::array{6,8,10,9}[int(kind)]; }
    int range() const { return std::array{3,6,4,5}[int(kind)]; }
};

struct Pose { double x,y,angle; };
struct Tally {
    int arrived=0, moving=0, ordered=0, unreachable=0;
    int cycles=0, yields=0, follows=0, edits=0, changes=0, angled=0;
    int longest=0;
    std::uint64_t ticks=0;
};

// An RTS order may name a point or the perimeter of a target footprint.
// speed and the remainder carried between legs are in 1/256 cells.
struct Request {
    bool operator==(const Request&) const=default;
    int goal=-1, reach=0, width=1, height=1, waited=0, team=0;
    int speed=16,carry=0,heading=-1,committed=-1;
    bool waypoint=false;
    Timing motion{};
    // A resting ally may be asked to step aside. press is the remaining time
    // for which a blocked driver keeps its claim on the lane ahead.
    bool soft=false;
    int press=0;
    // Count range in the original whole tiles, where a diagonal is one.
    bool tiles=false;
    // A nimble driver may stop anywhere, so its legs run at any angle and
    // can be replaced while under way. from and to are the current leg, or
    // twice the place where it stands. turned says that the order is newer
    // than the leg. Everybody else drives whole edges between cell centres.
    bool nimble=false,turned=false;
    Point from{},to{};
};
struct Pullout {
    int member=-1;
    std::vector<int> path;
    bool operator==(const Pullout&) const=default;
};
double ease(double fraction);
// spare asks for more room than the two need.
bool safePair(const Body& a,const Body& b,int spare=0);
class Fleet {
    // ground is the bare map. field also has walls for resting strangers.
    Terrain field,ground;
    int w,h;
    std::vector<Body> cars;
    struct Order {
        int goal=-1;
        std::vector<unsigned char> bay;
        std::vector<int> distance,step;
        // A crowd fills its formation from the far side, so nobody parks in
        // the doorway. rest prices a free place by how near the door it is.
        bool crowd=false;
        std::vector<int> rest;
        // Where the drivers still outside are, on average.
        Point middle{};
    };
    // Already in place, with nothing better left further in.
    bool settled(int car) const;
    static bool deeper(const Order&,int from,int to);
    std::vector<Order> orders=std::vector<Order>(2);
    std::vector<Request> live;
    std::vector<int> strength;
    bool steer(int car);
    std::vector<int> owner,queue,priority;
    std::vector<unsigned char> taken;
    Tally stats;
    int elapsed=0,duration=0;
    bool dirty=true,idle=false;
    int yielding=-1;
    std::vector<int> escape;
    std::vector<Point> single;
    int current=-1;
    int id(Point p) const { return p.y/32*w+p.x/32; }
    Point pos(int k) const { return centre(k%w,k/w); }
    // The cell a driver answers for. A nimble one may stand off its centre.
    std::vector<std::vector<int>> places;
    std::vector<int> seats,peer;
    void enter(int car,int cell);
    void leave(int car,int cell);
    std::vector<unsigned char> fresh,rolling;
    std::vector<double> course;
    std::vector<int> chain;
    int seat(int i) const { return live.empty()?id(cars[i].start):seats[i]; }
    bool nimble(int i) const { return !live.empty() && live[i].nimble; }
    bool due(int car) const;
    bool renew(int car);
    // Room kept between hulls under way, beyond what they need, in pixels.
    static constexpr int comfort=3;
    int spare=0;
    bool glide(int car);
    bool cruise(int car,bool waiting);
    Point berth(int car,Point nearest) const;
    bool halt(int car);
    void buildBays();
    void wave(Order&);
    // Passable neighbours of each cell as bits, for the live waves.
    std::vector<unsigned char> links;
    bool waiting(int group) const;
    bool reserve(int car,int target) { return reserve(car,target,pos(target)); }
    bool reserve(int car,int target,Point stop);
    bool advance(int car);
    bool shift(int group,int car=-1);
    bool passing();
    // Priority inheritance. A blocked driver of a senior order hands its
    // claim down the chain of cars in front, back to the nearest vacancy.
    static constexpr int lane=8,patience=7,hold=40;
    std::vector<int> lead,claim,pressed;
    bool senior(int group,int other) const;
    bool pushable(int car,int group) const;
    void claimLanes();
    bool push(int car);
    void begin();
    void count();
public:
    explicit Fleet(Terrain);
    bool add(int x,int y,Kind type,int group=0);
    // Drivers under way may share a cell, at different corners of it.
    void enlist(Point at,Kind type);
    bool order(int x,int y,int group=0);
    bool toggle(int x,int y);
    void stop(int group);
    // Shift a stopped formation one short leg, preserving relative offsets.
    bool translate(int dx,int dy,int group=0);
    bool travelling() const { return duration!=0; }
    // Keep in-flight legs and schedule ready drivers. Use the same
    // waves, turn order, reservations, passing and settling as tick().
    void dispatch(const std::vector<Request>& batch,Pullout& pullout);
    bool parked(int i) const;
    // The driver was given another leg in this dispatch.
    bool renewed(int i) const { return fresh.at(i)!=0; }
    int pressure(int i) const { return pressed.empty()?0:pressed.at(i); }
    void tick();
    Pose pose(int index) const;
    const Terrain& terrain() const { return field; }
    const std::vector<Body>& units() const { return cars; }
    const Tally& metrics() const { return stats; }
    bool done() const { return stats.ordered>0 && stats.arrived==stats.ordered && !duration && !dirty; }
    bool holding() const { return idle && !done(); }
    Point target(int group=0) const;
    const std::vector<Point>& route() const { return single; }
    std::uint64_t hash() const;
};

// Open terrain at each end, a generated obstacle field between them.
Terrain landscape(int w,int h,unsigned seed);
Fleet exercise(int count,unsigned seed=1,int active=-1);
}
