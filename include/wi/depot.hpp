#pragma once
#include "wi/atlas.hpp"
#include "wi/cell.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace wi::depot {
using Step=std::uint64_t;
constexpr int leg=12, loadLimit=8, digTime=12, transferTime=24;
constexpr int openingBalance=100;
constexpr Cell pit(int i) { return {3,3+4*i}; }
constexpr Cell berth(int p,int i) { return p==0?Cell{14,3+3*i}:Cell{22,8+3*i}; }
constexpr Cell dock(int p) { return p==0?Cell{18,4}:Cell{26,12}; }
constexpr Cell exitPad(int p) { return {dock(p).x,dock(p).y+1}; }
inline atlas::Point pixel(Cell c) { return atlas::centre(c.x,c.y); }
atlas::Terrain site();

enum class Trial { shared, d02 };
enum class Job { outbound, mining, hauling, queued, entering, unloading, leaving, home, idle, stopped };
enum class Wait { none, line, storage, exit, offline, road };
enum class Command { automatic, stop, deliver };
enum class Answer { accepted, unknownTruck, unknownPlant, offline, empty, invalid };

struct Hauler {
    Cell at{},next{};
    Job job=Job::outbound;
    int ore=0, cargo=0, work=0, plant=-1;
    Step ticket=0;
    bool blocked=false;
    Wait waiting=Wait::none, peakCause=Wait::none;
    Step total=0, streak=0, peak=0, episodes=0, yields=0;
    Cell peakAt{};
    bool moving() const { return at!=next; }
    bool operator==(const Hauler&) const=default;
};
struct Plant {
    bool online=true, gateClosed=false;
    int owner=-1;
    bool operator==(const Plant&) const=default;
};
struct Receipt {
    Step id,tick;
    int truck,plant,amount,balance;
    bool operator==(const Receipt&) const=default;
};
struct Account {
    int capacity=111, balance=openingBalance, reserved=0, refundable=0;
    int available() const { return balance-reserved; }
    int room() const { return capacity-balance-refundable; }
    bool operator==(const Account&) const=default;
};

// Shared service primitives for the fixed yard and arbitrary live depots.
// A ticket of zero means the vehicle has left or cancelled its request.
struct DockQueue {
    int first=-1;
    Step oldest=0;
    void offer(int id,Step ticket) {
        if (ticket && (!oldest || ticket<oldest)) { first=id; oldest=ticket; }
    }
};
inline int transfer(Account& funds,int& cargo,int quantum,int rate=1) {
    int amount=cargo<quantum?cargo:quantum;
    if (funds.room()<amount*rate) amount=funds.room()/rate;
    if (amount<=0) return 0;
    cargo-=amount;
    funds.balance+=amount*rate;
    return amount*rate;
}
// One simulation thread. Commands are applied in input order between ticks.
// A cancelled leg keeps just its swept space until the next cell centre.
class Depot {
    friend class Yard;
    bool industrial=false;
    std::array<Hauler,3> trucks{};
    std::array<Plant,2> plants{};
    Account funds;
    std::vector<Receipt> book;
    std::vector<Step> waits;
    int count,sites;
    Step time=0,nextTicket=1;
    int nearest(Cell at) const;
    void dispatch(int i,int destination=-1);
    void work(int i);
    void grant(int p);
    void record(int i,bool credited);
    bool advance(int i);
public:
    explicit Depot(Trial mode=Trial::shared);
    int size() const { return count; }
    int plantCount() const { return sites; }
    const Hauler& truck(int i) const { return trucks.at(i); }
    const Plant& plant(int p) const { return plants.at(p); }
    const Account& account() const { return funds; }
    const auto& ledger() const { return book; }
    Step clock() const { return time; }
    Step wait95() const;
    Cell target(int i) const;
    Answer preview(int i,Command cmd,int p=-1) const;
    Answer order(int i,Command cmd,int p=-1);
    bool setOnline(int p,bool enabled);
    bool closeExit(int p,bool closed);
    bool expand();
    void tick();
    bool done() const;
    bool operator==(const Depot&) const=default;
};
}
