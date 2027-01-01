#pragma once
#include "wi/atlas.hpp"
#include <array>
#include <span>
#include <utility>

namespace wi::atlas {
enum class Kind { infantry, light, heavy, miner };
// Every driver's leg has its own clock, in updates of 80 ms. entry and exit
// are the updates lost to speeding up and braking. Either ramp lasts twice
// as long and covers half of its length in cruise.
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
    int wait=0;
    Timing motion{};
    bool moving() const { return start!=end; }
    int radius() const { return std::array{6,8,10,9}[int(kind)]; }
    int range() const { return std::array{3,6,4,5}[int(kind)]; }
};

// An RTS order may name a point or the perimeter of a target footprint.
// speed and the remainder carried between legs are in 1/256 cells.
struct Request {
    bool operator==(const Request&) const=default;
    int goal=-1, reach=0, width=1, height=1, waited=0, team=0;
    int speed=16,carry=0;
    // More stops follow, so there is no need to settle here.
    bool waypoint=false;
    // Has business at that very place. Others sent there are not its group.
    bool visitor=false;
    // A resting ally may be asked to step aside. press is the remaining time
    // for which a blocked driver keeps its claim on the lane ahead.
    bool soft=false;
    int press=0;
    // The leg under way, if any. Legs run at any angle between any two
    // points and can be replaced. turned says the order is newer than it.
    bool turned=false;
    Point to{};
    Timing motion{};
    // A miner still travelling towards ore may yield in an emergency.
    bool seekingOre=false;
};
struct Pullout {
    int member=-1;
    std::vector<int> path;
    bool operator==(const Pullout&) const=default;
};
// spare asks for more room than the two need.
bool safePair(const Body& a,const Body& b,int spare=0);

// Plans one update for everybody on the map at once. Build it, enlist the
// roster, dispatch, and read the legs back.
class Fleet {
    // ground is the bare map. field also has walls for resting strangers.
    Terrain field,ground;
    int w,h;
    std::vector<Body> cars;
    struct Order {
        int goal=-1;
        // Rebuilt from this dispatch's stationary members, never saved separately.
        int longestWait=0;
        bool singleFile=false;
        std::vector<unsigned char> bay;
        std::vector<int> distance,step;
        // A crowd fills its formation from the far side, so nobody parks in
        // the doorway. rest prices a free place by how near the door it is.
        bool crowd=false;
        std::vector<int> rest;
        // Where the drivers still outside are, on average.
        Point middle{};
    };
    std::vector<Order> orders;
    std::vector<Request> live;
    std::vector<int> strength;
    std::vector<int> owner,queue,priority;
    std::vector<unsigned char> taken,doors;
    int yielding=-1;
    int gate=-1,firstInLine=-1;
    bool relief(int car) const;
    bool needsSingleFile(int group,std::span<const int> fixed);
    std::vector<int> escape;
    int id(Point p) const { return p.y/32*w+p.x/32; }
    Point pos(int k) const { return centre(k%w,k/w); }
    // Already in place, with nothing better left further in.
    bool settled(int car) const;
    static bool deeper(const Order&,int from,int to);
    std::vector<std::vector<int>> places;
    // The cell a driver answers for. It may stand off its centre.
    std::vector<int> seats,peer;
    void enter(int car,int cell);
    void leave(int car,int cell);
    std::vector<unsigned char> fresh,rolling;
    std::vector<double> course;
    std::vector<int> chain;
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
    // Passable neighbours of each cell as bits.
    std::vector<unsigned char> links;
    bool waiting(int group) const;
    bool reserve(int car,int target) { return reserve(car,target,pos(target)); }
    bool reserve(int car,int target,Point stop);
    bool shift(int group,int car=-1);
    bool passing(bool stalledTrucks=false);
    // Priority inheritance. A blocked driver of a senior order hands its
    // claim down the chain of cars in front, back to the nearest vacancy.
    static constexpr int lane=8,patience=7,hold=40,overdue=60,starved=3*overdue;
    std::vector<int> lead,claim,pressed;
    bool senior(int group,int other) const;
    bool pushable(int car,int group) const;
    void claimLanes();
    // Allow time for the normal gate claim and a full pullout before
    // asking a stationary friendly queue to open a lateral vacancy.
    static constexpr int trapped=2*starved;
    bool push(int car,int alternate=-1);
    bool sidestep(int car);
    void plan();
public:
    int follows=0,yields=0;
    explicit Fleet(Terrain);
    // Drivers under way may share a cell, at different corners of it.
    void enlist(Point at,Kind type);
    // Doorsteps. Nobody in a group is given a place to stop there.
    void keepClear(int x,int y) { if (ground.open(x,y)) doors[y*w+x]=1; }
    enum class Queues { original, priority, flow };
    // The permanent terrain mask excludes buildings and other temporary
    // closures. It affects queue priority only, never collision checks.
    void dispatch(const std::vector<Request>& batch,Pullout& pullout,Queues policy=Queues::flow,
                  std::span<const int> fixed={});
    bool parked(int i) const;
    // The driver was given a new leg in this dispatch.
    bool renewed(int i) const { return fresh.at(i)!=0; }
    int pressure(int i) const { return pressed.at(i); }
    const std::vector<Body>& units() const { return cars; }
private:
    Queues queues=Queues::flow;
};
}
