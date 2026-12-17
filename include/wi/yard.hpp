#pragma once
#include "wi/depot.hpp"
#include <string>

namespace wi::depot {
enum class Product { silo, generator, factory, scout, tank };
enum class Act { place, cancelSite, train, cancelUnit, rally, gate, grid, repeat, truck, dockGate };
enum class Result { ok, badSite, occupied, duplicate, broke, missing, full, invalid, stale, badRally, empty, offline };
struct Spec { int cost,ticks,width; };
constexpr Spec spec(Product k) {
    switch (k) {
        case Product::silo: return {12,120,2};
        case Product::generator: return {16,150,2};
        case Product::factory: return {32,240,3};
        case Product::scout: return {4,96,1};
        case Product::tank: return {8,144,1};
    }
    return {};
}
struct Action {
    Act act;
    Product kind=Product::silo;
    Cell cell{};
    int arg=0;
    bool operator==(const Action&) const=default;
};
struct Entry {
    Step tick;
    Action action;
    bool operator==(const Entry&) const=default;
};
struct Task {
    int id;
    Product kind;
    Cell cell;
    int progress=0,paid=0;
    bool ready() const { return progress==spec(kind).ticks; }
    bool operator==(const Task&) const=default;
};
struct Unit {
    int id;
    Product kind;
    Cell target;
    std::vector<Cell> path;
    int elapsed=0;
    int interval() const { return kind==Product::tank?9:6; }
    bool parked() const { return elapsed==int(path.size()-1)*interval(); }
    Cell at() const { return path[elapsed/interval()]; }
    bool operator==(const Unit&) const=default;
};
enum class Line { reserve, charge, refund, release, income, finish };
constexpr int installment(int work,int price,int ticks) { return work*price/ticks; }
inline void postTo(Account& bank,Line type,int amount) {
    switch (type) {
        case Line::reserve: bank.reserved+=amount; break;
        case Line::charge:
            bank.reserved-=amount;
            bank.balance-=amount;
            bank.refundable+=amount;
            break;
        case Line::release: bank.reserved-=amount; break;
        case Line::refund:
            bank.balance+=amount;
            bank.refundable-=amount;
            break;
        case Line::finish: bank.refundable-=amount; break;
        case Line::income: break; // Already credited by the processor on this tick.
    }
}
struct Posting {
    int seq;
    Step tick;
    Line type;
    int source,amount,balance,reserved,refundable;
    bool operator==(const Posting&) const=default;
};

// The factory, processor and building sites share one account. A paid
// order keeps enough headroom to refund its progress right up to delivery.
class Yard {
    Depot mine;
    std::vector<Task> plots,jobs;
    std::vector<Unit> units;
    std::vector<Posting> journal;
    std::vector<Entry> history;
    int serial=1;
    Cell flag{26,10};
    bool power=true,closed=false,loop=false;
    Product repeatKind=Product::scout;
    int trained=0;
    void post(Line type,int source,int amount);
    void enqueue(Product kind);
    void progress(Task& t);
    void cancel(std::vector<Task>& list,int id);
    std::vector<Cell> route() const;
public:
    Yard();
    const Depot& depot() const { return mine; }
    const Account& funds() const { return mine.account(); }
    const auto& buildings() const { return plots; }
    const auto& queue() const { return jobs; }
    const auto& vehicles() const { return units; }
    const auto& log() const { return journal; }
    const auto& commands() const { return history; }
    int count(Product kind) const;
    int supply() const;
    int demand() const;
    bool gridOn() const { return power; }
    bool powered() const { return power && supply()>=demand(); }
    bool gateClosed() const { return closed; }
    bool repeating() const { return loop; }
    Product repeatingKind() const { return repeatKind; }
    Cell rally() const { return flag; }
    Cell door() const;
    bool busy() const { return !units.empty() && !units.back().parked(); }
    int produced() const { return trained; }
    bool complete() const;
    Result preview(Action a) const;
    Result send(Action a);
    void tick();
    std::string save() const;
    bool restore(const std::string& bytes);
    bool operator==(const Yard&) const=default;
};
}
