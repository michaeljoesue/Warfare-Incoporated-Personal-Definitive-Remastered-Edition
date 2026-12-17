#pragma once
#include "wi/depot.hpp"
#include "wi/gait.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace wi::watch {
inline constexpr int width=25,height=13,beat=18,guards=3,maximum=10;
inline constexpr int tower=maximum,guardHP=90,raiderHP=40,towerHP=100;
inline constexpr Cell relay{4,6},line{9,6};
inline constexpr unsigned squad=7;
using Step=std::uint64_t;
enum class Mode { delivery, manual };
enum class Outcome { active, won, lost };
enum class Verb { move, hold, attack, retreat, toggle };
enum class Event { open, close, decide, deploy, shot, down, won, lost };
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
struct Pawn {
    int hp=0,target=-1,reload=0;
    Cell at{},next{},goal{};
    Verb order=Verb::hold;
    ux::Gait gait;
    Step flashed=0,hit=0;
    Cell aim{};
    bool alive() const { return hp>0; }
    bool moving() const { return at!=next; }
    bool operator==(const Pawn&) const=default;
};

const atlas::Terrain& ground();
bool clearShot(Cell from,Cell to,int range);

class Match {
    Mode mode;
    unsigned initial;
    std::uint32_t random;
    depot::Depot economy;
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
    bool accepts(Command c) const;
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
