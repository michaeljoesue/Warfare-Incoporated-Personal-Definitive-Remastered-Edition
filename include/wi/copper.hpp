#pragma once
#include "wi/atlas.hpp"
#include "wi/fleet.hpp"
#include "wi/cell.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace wi::copper {
using Word=std::uint32_t;
constexpr int cols=25,rows=15,capacity=12,total=2*capacity,beat=18;
constexpr int price=40,buildTime=180,hull=100,fort=440;
constexpr Word limit=60*60*30,maxOrders=8192;
constexpr Cell hq[]{{2,7},{22,7}},pump[]{{12,4},{12,10}};
constexpr Cell off{-1,-1};
// New matches always use modern, which drives through Atlas. The first three
// only reopen T06 slots. Number four was CLASSIC and must not be reused.
enum class Rule:Word { cardinal=1,octile=2,drive=3,modern=5 };
constexpr bool profiled(Rule r) { return r==Rule::modern; }
constexpr bool motorized(Rule r) { return r==Rule::drive || profiled(r); }
// Immutable match contracts. Bump revision whenever a V3 simulation changes.
struct Rules {
    const char* name;
    Word revision;
    int unitHP,baseHP,cost,buildTicks,queueMax,start,stipend,well;
    int range,vsUnit,vsBase,reload;
    bool installments;
    constexpr int paid(int work) const { return cost*work/buildTicks; }
};
constexpr Rules rulesFor(Rule r) {
    // T-29 and HQ single-player values. Both sides share the match contract.
    if (r==Rule::modern)  return {"MODERN", 0x65030001,125,500,450,960,8,900,10,15,3,9,15,90,true};
    return {"T06",0,hull,fort,price,buildTime,4,100,2,5,4,20,16,2,false};
}
enum class Order:Word { hold,move,assault,train,cancel,automatic,append };
enum class Result:Word { live,victory,defeat,draw };
// Simultaneous damage and base settlement are common to profile matches
// and free play, independent of the number of active actors.
template<int N>
struct Volley {
    std::array<int,N> hits{};
    int& operator[](int i) { return hits[i]; }
    int remaining(int i,int hp) const { return hp>hits[i]?hp-hits[i]:0; }
};
constexpr Result basesLeft(bool west,bool east) {
    return west?(east?Result::live:Result::victory):(east?Result::defeat:Result::draw);
}
struct OrderLine {
    Word tick;
    Order verb;
    Word mask;
    Cell position;
    bool operator==(const OrderLine&) const=default;
};
// Fixed-point motion uses 1024 units per cell and tenths of a degree.
// Both ends are reserved until the committed leg completes.
struct Motor {
    Cell to=off;
    int distance=0,speed=0,yaw=0;
    Word wait=0,yields=0;
    bool stoppedForFire=false;
    // Atlas leg clock in 80 ms updates, sub-update remainder and lane claim.
    atlas::Timing clock{};
    int carry=0,press=0;
    bool moving() const { return to!=off; }
    bool operator==(const Motor&) const=default;
};
struct Vehicle {
    Motor motor;
    std::array<Cell,6> route{};
    int pending=0;
    Word serial=0;
    int hp=0,delay=0;
    Cell from{},at{},target{},aim{};
    Order job=Order::hold;
    Word fired=0,hit=0;
    int leg() const {
        const int x=motor.to.x-at.x,y=motor.to.y-at.y;
        return int(std::lround(1024*std::sqrt(double(x*x+y*y))));
    }
    // The cell under the hull. A leg may cross several.
    Cell location() const {
        if (!motor.moving()) return at;
        const int n=leg(),d=motor.distance;
        auto along=[&](int a,int b){ return a+(b>=a?1:-1)*((2*std::abs(b-a)*d+n)/(2*n)); };
        return {along(at.x,motor.to.x),along(at.y,motor.to.y)};
    }
    bool active() const { return hp>0; }
    bool operator==(const Vehicle&) const=default;
};
struct Base {
    int hp=fort,credits=100,queue=0,work=0,earned=0,spent=0,built=0;
    bool automatic=false;
    bool operator==(const Base&) const=default;
};
const atlas::Terrain& terrain();
int squareDistance(Cell a,Cell b);

struct World {
    Rule rule;
    Word seed,random,tick=0,nextSerial=1,nextRaid=720;
    Result result=Result::live;
    std::array<Base,2> base{};
    std::array<Vehicle,total> units{};
    std::array<int,2> owner{-1,-1};
    std::array<int,2> control{};
    // A vehicle backing out of a meeting, by serial so that it survives losses.
    atlas::Pullout escape;
    explicit World(Rule rules=Rule::octile,Word start=1);
    Rules config() const { return rulesFor(rule); }
    int income(int team) const;
    Word live(int team=0) const;
    bool sees(int team,Cell c) const;
    bool issue(int team,Order order,Word mask=0,Cell c=off);
    void step();
    bool operator==(const World&) const=default;
private:
    void produce(int team);
    void fight();
    void drive();
    void atlasStep();
    void think();
    void capture();
};
struct Group {
    std::array<Word,capacity> tags{};
    Word members(const World& map) const;
    void assign(const World& map,Word mask);
    bool operator==(const Group&) const=default;
};
struct Session {
    World world;
    std::vector<OrderLine> orders;
    std::vector<Word> checks;
    std::array<Group,10> teams{};
    Word selected=7;
    int speed=1;
    explicit Session(Rule rules=Rule::octile,Word seed=1):world(rules,seed) {}
    bool send(Order order,Word mask=0,Cell where=off);
    void advance();
    bool playbackFrame(const Session& original);
    bool operator==(const Session&) const=default;
};
struct Preview { Word format=0,tick=0,seed=0; Rule rule=Rule::octile; };
std::string inspect(const std::filesystem::path&,Preview&);
Word signature(const World& w);
std::string pack(const Session& s);
std::string unpack(const std::string& bytes,Session& output);
std::string load(const std::filesystem::path& path,Session& out);
std::string save(const std::filesystem::path& path,const Session& s);
}
