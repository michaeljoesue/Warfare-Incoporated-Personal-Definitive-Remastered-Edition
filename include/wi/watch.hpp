#pragma once
#include "wi/yard.hpp"
#include "wi/watch_rules.hpp"
#include "wi/gait.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace wi::watch {
inline constexpr int tower=maximum,guardHP=90,raiderHP=40,towerHP=100;
inline constexpr unsigned squad=7;
enum class Verb { move, hold, attack, retreat, toggle };
enum class Event { open, close, decide, deploy, shot, down, won, lost, linked, report, group, delayed, timeout, blocked };
struct Command {
    Verb verb;
    unsigned mask=0;
    Cell cell{};
    int target=-1;
    bool operator==(const Command&) const=default;
};
struct Input {
    Step tick;
    Command command;
    bool operator==(const Input&) const=default;
};
struct Record {
    Step tick;
    unsigned serial;
    Event event;
    int actor,value;
    bool operator==(const Record&) const=default;
};
enum class State { idle, moving, engaging, blocked, disabled };
struct Pawn {
    int lane=0,transport=0;
    bool waiting=false,armored=false;
    int hp=0,target=-1,reload=0;
    Cell at{},next{},goal{};
    Verb order=Verb::hold;
    ux::Gait gait;
    Step flashed=0,hit=0;
    Cell aim{};
    bool alive() const { return hp>0; }
    bool moving() const { return at!=next; }
    State state() const {
        if (!alive()) return State::disabled;
        if (moving()) return State::moving;
        if (waiting) return State::blocked;
        return reload || order==Verb::attack?State::engaging:State::idle;
    }
    bool operator==(const Pawn&) const=default;
};

const atlas::Terrain& ground();
bool clearShot(Cell from,Cell to,int range);

// Only filtered contacts are passed to hit testing, radar and drawing.
struct Intel {
    Sight sight;
    std::array<Pawn,maximum> units{};
    std::array<Record,6> feed{};
    int contacts=0,lines=0,repelled=0;
    bool operator==(const Intel&) const=default;
};
struct Commander {
    depot::Yard rear;
    depot::Action order{};
    Step dispatch=0,nextReview=1;
    unsigned issued=0,queued=0,divisions=0;
    int used=0;
    bool operator==(const Commander&) const=default;
    bool ready(int count) const;
    void plan(Step now,const Operation& op);
};
class Match {
    Mode mode;
    unsigned initial;
    std::uint32_t random;
    depot::Depot economy;
    Commander cpu;
    Script script;
    Step held=0;
    bool linked=false,expired=false;
    std::array<Sight,2> fog{};
    std::vector<Record> feed;
    void vision();
    void execute(bool settlement);
    void expose(const Record& e);
    bool apply(Side side,Command c);
    void assignGroup(unsigned mask,int lane);
    void march(int id);
    std::array<Pawn,maximum> pawns{};
    std::vector<Input> tape;
    std::vector<Record> events;
    Outcome result=Outcome::active;
    int health=towerHP,added=guards,waves=0,flank=0;
    bool gate=false,pending=false;
    Step decision=0,arrival=0,second=0,first=0;
    void record(Event e,int actor,int value);
    void triggers();
    void deploy();
    void create(int id,Cell c);
    Cell formation(unsigned mask,int i,Cell target) const;
    bool legal(int i,int target) const;
    int nearest(int i,int radius) const;
    void advance(int i,Cell target);
    void engage();
public:
    explicit Match(Mode m=Mode::delivery,unsigned seed=1);
    const Operation& rules() const { return operation(mode); }
    const Commander& commandPost() const { return cpu; }
    bool connected() const { return linked; }
    bool timedOut() const { return expired; }
    Step progress() const { return held; }
    const Sight& sight(Side side) const { return fog[static_cast<int>(side)]; }
    bool spotted(Side side,int id) const;
    Intel intel() const;
    bool accepts(Side side,Command c) const;
    bool accepts(Command c) const { return accepts(Side::west,c); }
    bool send(Command c);
    void tick();
    Mode scenario() const { return mode; }
    unsigned seed() const { return initial; }
    unsigned rng() const { return random; }
    Outcome outcome() const { return result; }
    Step clock() const { return economy.clock(); }
    Step firstDecision() const { return first; }
    Step due() const { return arrival?arrival:decision?decision:second; }
    bool enabled() const { return gate; }
    bool switching() const { return pending; }
    int wave() const { return waves; }
    int baseHP() const { return health; }
    int credits() const { return economy.account().balance; }
    int size() const { return added; }
    int enemies() const;
    unsigned living() const;
    const Pawn& unit(int i) const { return pawns.at(i); }
    const auto& log() const { return events; }
    const auto& commands() const { return tape; }
    std::string save() const;
    bool restore(const std::string& bytes);
    bool operator==(const Match&) const=default;
};
}
