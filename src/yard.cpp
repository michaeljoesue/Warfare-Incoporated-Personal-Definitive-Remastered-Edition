#include "wi/yard.hpp"
#include <algorithm>
#include <limits>
#include <utility>

namespace wi::depot {
Yard::Yard() {
    mine.industrial=true;
    for (int i=0;i<2;++i) mine.trucks[i].ore=96;
}
int Yard::count(Product kind) const {
    int n=0;
    for (const auto& t:plots) if (t.kind==kind && t.ready()) ++n;
    return n;
}
int Yard::supply() const { return power?3+6*count(Product::generator):0; }
int Yard::demand() const { return 1+count(Product::silo)+2*count(Product::factory); }
Cell Yard::door() const {
    for (const auto& t:plots) if (t.kind==Product::factory) return {18,t.cell.y+1};
    return {18,12};
}
bool Yard::complete() const {
    return powered() && count(Product::generator) && count(Product::silo) &&
           count(Product::factory) && trained>=5 && !busy() && !mine.ledger().empty();
}

Result Yard::preview(Action a) const {
    const auto k=a.kind;
    const auto c=a.cell;
    switch (a.act) {
        case Act::place: {
            if (k!=Product::generator && k!=Product::silo && k!=Product::factory) return Result::invalid;
            if (c.y<11 || c.y>13 || (k==Product::factory?c.x!=15:(c.x<1 || c.x>12)))
                return Result::badSite;
            for (const auto& t:plots) {
                if (k==Product::factory && t.kind==k) return Result::duplicate;
                if (c.x<t.cell.x+spec(t.kind).width && t.cell.x<c.x+spec(k).width &&
                    c.y<t.cell.y+2 && t.cell.y<c.y+2) return Result::occupied;
            }
            return funds().available()<spec(k).cost?Result::broke:Result::ok;
        }
        case Act::cancelSite:
            for (const auto& t:plots) if (t.id==a.arg && !t.ready()) return Result::ok;
            return Result::stale;
        case Act::cancelUnit:
            for (const auto& t:jobs) if (t.id==a.arg) return Result::ok;
            return Result::stale;
        case Act::train:
        case Act::repeat:
            if (k!=Product::scout && k!=Product::tank) return Result::invalid;
            if (!count(Product::factory)) return Result::missing;
            if (a.act==Act::repeat) return Result::ok;
            if (a.arg!=1 && a.arg!=5) return Result::invalid;
            if (int(jobs.size())+a.arg>50) return Result::full;
            return funds().available()<spec(k).cost*a.arg?Result::broke:Result::ok;
        case Act::rally:
            if (!count(Product::factory)) return Result::missing;
            if (c.x<21 || c.x>29 || c.y<7 || c.y>15) return Result::badRally;
            return Result::ok;
        case Act::truck: {
            if (a.arg<0 || a.arg>=mine.size() || c.x<0 || c.x>2) return Result::invalid;
            const auto answer=mine.preview(a.arg,Command(c.x),c.x==2?0:-1);
            if (answer==Answer::offline) return Result::offline;
            if (answer==Answer::empty) return Result::empty;
            return answer==Answer::accepted?Result::ok:Result::invalid;
        }
        case Act::gate: case Act::grid: case Act::dockGate: return Result::ok;
    }
    return Result::invalid;
}

void Yard::post(Line type,int source,int amount) {
    auto& bank=mine.funds;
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
    journal.push_back({int(journal.size())+1,mine.clock(),type,source,amount,
                       bank.balance,bank.reserved,bank.refundable});
}
void Yard::cancel(std::vector<Task>& list,int id) {
    for (auto it=list.begin();it!=list.end();++it) if (it->id==id) {
        const int remaining=spec(it->kind).cost-it->paid;
        if (remaining) post(Line::release,id,remaining);
        if (it->paid) post(Line::refund,id,it->paid);
        list.erase(it);
        return;
    }
}
void Yard::enqueue(Product k) {
    jobs.push_back({serial++,k,{}});
    post(Line::reserve,jobs.back().id,spec(k).cost);
}
Result Yard::send(Action a) {
    const auto verdict=preview(a);
    if (verdict!=Result::ok) return verdict;
    history.push_back({mine.clock(),a});
    switch (a.act) {
        case Act::place:
            plots.push_back({serial++,a.kind,a.cell});
            post(Line::reserve,plots.back().id,spec(a.kind).cost);
            break;
        case Act::cancelSite: cancel(plots,a.arg); break;
        case Act::cancelUnit: cancel(jobs,a.arg); loop=false; break;
        case Act::rally: flag=a.cell; break;
        case Act::train:
            for (int i=0;i<a.arg;++i) enqueue(a.kind);
            break;
        case Act::gate: closed=!closed; break;
        case Act::grid:
            power=!power;
            mine.setOnline(0,power);
            break;
        case Act::dockGate: mine.closeExit(0,!mine.plant(0).gateClosed); break;
        case Act::repeat:
            loop=!loop || repeatKind!=a.kind;
            repeatKind=a.kind;
            break;
        case Act::truck: mine.order(a.arg,Command(a.cell.x),a.cell.x==2?0:-1); break;
    }
    return verdict;
}

void Yard::progress(Task& t) {
    ++t.progress;
    const auto rate=spec(t.kind);
    const int due=t.progress*rate.cost/rate.ticks;
    if (due>t.paid) post(Line::charge,t.id,due-t.paid);
    t.paid=due;
}

// One assembly lane, with an unparkable spine in column 20. Search only
// reachable cells. An occupied rally point falls back to the nearest free
// stop, with BFS order resolving ties. A parked vehicle is always solid.
std::vector<Cell> Yard::route() const {
    constexpr int width=30;
    auto index=[](Cell c) { return c.y*30+c.x; };
    std::array<int,480> parent;
    parent.fill(-1);
    for (const auto& u:units) parent[index(u.at())]=-2;
    const Cell start=door();
    parent[index(start)]=index(start);
    std::vector<Cell> open{start};
    int best=-1,distance=std::numeric_limits<int>::max();
    for (std::size_t j=0;j<open.size();++j) {
        const auto c=open[j];
        const int dx=c.x-flag.x,dy=c.y-flag.y;
        if (c.x>=21 && dx*dx+dy*dy<distance) {
            best=index(c);
            distance=dx*dx+dy*dy;
            if (!distance) break;
        }
        for (Cell d:{Cell{1,0},Cell{0,-1},Cell{0,1},Cell{-1,0}}) {
            Cell n{c.x+d.x,c.y+d.y};
            if (n.x<18 || n.x>=width || n.y<7 || n.y>15 || (n.x<20 && n.y!=start.y)) continue;
            if (parent[index(n)]!=-1) continue;
            parent[index(n)]=index(c);
            open.push_back(n);
        }
    }
    std::vector<Cell> path;
    if (best<0) return path;
    for (int k=best;;k=parent[k]) {
        path.push_back({k%width,k/width});
        if (k==index(start)) break;
    }
    std::reverse(path.begin(),path.end());
    return path;
}

void Yard::tick() {
    const auto n=mine.ledger().size();
    mine.tick();
    // This district has one processor and therefore at most one receipt per tick.
    if (mine.ledger().size()>n) {
        const auto& r=mine.ledger().back();
        post(Line::income,int(r.id),r.amount);
    }
    if (busy()) ++units.back().elapsed;
    if (!power) return;
    // A local starter motor lets generators finish during a brownout.
    // Process all sites against the same grid snapshot.
    const bool live=powered();
    for (auto& b:plots) if (!b.ready() && (live || b.kind==Product::generator)) {
        progress(b);
        if (b.ready()) {
            post(Line::finish,b.id,b.paid);
            if (b.kind==Product::silo) mine.funds.capacity+=64;
        }
    }
    if (!powered()) return;
    if (loop && jobs.empty() && funds().available()>=spec(repeatKind).cost) enqueue(repeatKind);
    if (jobs.empty()) return;
    auto& t=jobs.front();
    if (!t.ready()) progress(t);
    if (!t.ready() || closed || busy()) return;
    auto path=route();
    if (path.empty()) return;
    units.push_back({t.id,t.kind,flag,std::move(path)});
    ++trained;
    post(Line::finish,t.id,t.paid);
    jobs.erase(jobs.begin());
}
}
