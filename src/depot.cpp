#include "wi/depot.hpp"
#include <algorithm>

namespace wi::depot {
Depot::Depot(Trial mode):count(mode==Trial::shared?2:3),sites(count-1) {
    if (mode==Trial::d02) funds.capacity=124;
    for (int i=0;i<count;++i) {
        auto& a=trucks[i];
        if (mode==Trial::shared) {
            a.at=a.next={6,pit(i).y};
            a.ore=20;
        } else {
            a.at=a.next=i<2?berth(0,i):Cell{9,11};
            a.cargo=loadLimit;
            dispatch(i);
            if (i<2) {
                a.job=Job::queued;
                a.ticket=nextTicket++;
            }
        }
    }
}

int Depot::nearest(Cell at) const {
    int best=-1;
    auto distance=[&](int k) { return atlas::separation(pixel(at),pixel(dock(k))); };
    for (int p=0;p<sites;++p)
        if (plants[p].online && (best<0 || distance(p)<distance(best))) best=p;
    return best;
}

void Depot::dispatch(int i,int destination) {
    auto& a=trucks[i];
    a.work=0;
    a.blocked=false;
    if (!a.cargo) {
        a.job=a.ore?Job::outbound:Job::home;
        return;
    }
    a.job=Job::hauling;
    a.plant=destination>=0?destination:nearest(a.at);
}

Answer Depot::preview(int i,Command cmd,int p) const {
    if (i<0 || i>=count) return Answer::unknownTruck;
    if (cmd==Command::stop || cmd==Command::automatic)
        return p==-1?Answer::accepted:Answer::invalid;
    if (cmd!=Command::deliver) return Answer::invalid;
    if (p<0 || p>=sites) return Answer::unknownPlant;
    if (!plants[p].online) return Answer::offline;
    if (!trucks[i].cargo) return Answer::empty;
    return Answer::accepted;
}

Answer Depot::order(int i,Command cmd,int p) {
    const auto answer=preview(i,cmd,p);
    if (answer!=Answer::accepted) return answer;
    auto& a=trucks[i];
    // Repeated clicks on the same factory must not reorder or restart a batch.
    if (cmd==Command::deliver && a.plant==p) return answer;
    if (cmd==Command::automatic && a.job!=Job::stopped && !a.cargo) return answer;
    if (cmd==Command::automatic && a.plant>=0 && a.plant==nearest(a.at)) return answer;
    if (a.plant>=0 && plants[a.plant].owner==i) plants[a.plant].owner=-1;
    a.plant=-1;
    a.ticket=0;
    a.work=0;
    a.blocked=false;
    a.job=Job::stopped;
    if (cmd!=Command::stop) {
        dispatch(i,p);
        // Resuming at an occupied dock must still respect its exit gate.
        if (!a.cargo) for (int k=0;k<sites;++k) {
            if (plants[k].online && plants[k].owner<0 && a.next==dock(k)) {
                a.job=Job::leaving;
                a.plant=k;
                plants[k].owner=i;
            }
        }
    }
    return answer;
}

bool Depot::setOnline(int p,bool enabled) {
    if (p<0 || p>=sites) return false;
    plants[p].online=enabled;
    if (!enabled) {
        plants[p].owner=-1;
        for (int i=0;i<count;++i) if (trucks[i].plant==p) {
            auto& a=trucks[i];
            a.plant=-1;
            a.ticket=0;
            dispatch(i);
        }
    }
    return true;
}
bool Depot::closeExit(int p,bool closed) {
    if (p<0 || p>=sites) return false;
    plants[p].gateClosed=closed;
    return true;
}
bool Depot::expand() {
    if (funds.capacity>=openingBalance+40) return false;
    funds.capacity+=32;
    return true;
}

Cell Depot::target(int i) const {
    const auto& a=truck(i);
    switch (a.job) {
        case Job::outbound: case Job::home: return pit(i);
        case Job::hauling: if (a.plant>=0) return berth(a.plant,i); break;
        case Job::entering: return dock(a.plant);
        case Job::leaving: return exitPad(a.plant);
        default: break;
    }
    return a.at;
}

void Depot::work(int i) {
    auto& a=trucks[i];
    if (a.moving()) return;
    if (a.job==Job::hauling && a.plant<0) {
        dispatch(i);
        if (a.plant<0) return;
    }
    if (a.at!=target(i)) return;
    if (a.job==Job::outbound) a.job=Job::mining;
    if (a.job==Job::entering) a.job=Job::unloading;
    switch (a.job) {
        case Job::mining:
            if (++a.work==digTime) {
                a.work=0;
                --a.ore;
                ++a.cargo;
                if (a.cargo==loadLimit || !a.ore) dispatch(i);
            }
            break;
        case Job::hauling:
            a.job=Job::queued;
            a.ticket=nextTicket++;
            break;
        case Job::unloading:
            if (funds.room()>0 && ++a.work==transferTime) {
                const int amount=std::min({2,a.cargo,funds.room()});
                book.push_back({book.size()+1,time+1,i,a.plant,amount,funds.balance+amount});
                funds.balance+=amount;
                a.cargo-=amount;
                a.work=0;
                if (!a.cargo) a.job=Job::leaving;
            }
            break;
        case Job::leaving:
            plants[a.plant].owner=-1;
            a.plant=-1;
            dispatch(i);
            break;
        case Job::home: a.job=Job::idle; break;
        default: break;
    }
}

void Depot::grant(int p) {
    auto& plant=plants[p];
    if (!plant.online || plant.owner>=0) return;
    int first=-1;
    for (int i=0;i<count;++i) {
        const auto& a=trucks[i];
        // A stopped or redirected vehicle can still physically occupy the dock.
        if (a.at==dock(p) || a.next==dock(p)) return;
        if (a.job==Job::queued && a.plant==p && (first<0 || a.ticket<trucks[first].ticket)) first=i;
    }
    if (first<0) return;
    plant.owner=first;
    trucks[first].job=Job::entering;
    trucks[first].ticket=0;
}

void Depot::record(int i,bool credited) {
    auto& a=trucks[i];
    Wait reason=Wait::none;
    // A transfer that filled the warehouse was productive. Only count
    // subsequent ticks spent blocked by capacity or the exit gate.
    if (!a.moving() && !credited) {
        if (a.job==Job::queued) reason=Wait::line;
        else if (a.job==Job::unloading && !funds.room()) reason=Wait::storage;
        else if (a.job==Job::leaving && plants[a.plant].gateClosed) reason=Wait::exit;
        else if (a.job==Job::hauling && a.plant<0) reason=Wait::offline;
        else if (a.blocked) reason=Wait::road;
    }
    if (reason!=a.waiting) {
        if (a.streak) waits.push_back(a.streak);
        a.streak=0;
        if (reason!=Wait::none) ++a.episodes;
        if (reason==Wait::road) ++a.yields;
    }
    a.waiting=reason;
    if (reason==Wait::none) return;
    ++a.total;
    if (++a.streak>a.peak) {
        a.peak=a.streak;
        a.peakAt=a.at;
        a.peakCause=reason;
    }
}

Step Depot::wait95() const {
    if (waits.empty()) return 0;
    auto sorted=waits;
    std::sort(sorted.begin(),sorted.end());
    return sorted[(sorted.size()*95+99)/100-1];
}

void Depot::tick() {
    std::array<bool,3> credited{};
    for (int i=0;i<count;++i) {
        const int before=trucks[i].cargo;
        work(i);
        credited[i]=trucks[i].cargo<before;
    }
    for (int p=0;p<sites;++p) grant(p);
    for (int i=0;i<count;++i) {
        auto& a=trucks[i];
        if (time%leg==0) {
            const bool gate=a.job==Job::leaving && plants[a.plant].gateClosed;
            a.blocked=!gate && target(i)!=a.at && !advance(i);
        }
        record(i,credited[i]);
    }
    ++time;
    if (time%leg==0)
        for (int i=0;i<count;++i) trucks[i].at=trucks[i].next;
}

bool Depot::done() const {
    for (int i=0;i<count;++i) if (trucks[i].job!=Job::idle) return false;
    return true;
}
}
