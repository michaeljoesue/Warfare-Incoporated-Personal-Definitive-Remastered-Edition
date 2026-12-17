#include "wi/flow.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>

namespace wi::flow {
namespace {
constexpr std::array<Cell,4> axes{{{1,0},{-1,0},{0,-1},{0,1}}};
constexpr long long blocked=1LL<<20;
}

bool Passage::retarget(std::span<const unsigned> ids,Cell goal) {
    if (ids.empty() || !canRetarget(goal)) return false;
    std::vector<unsigned char> selected(team_.size());
    for (auto i:ids) {
        if (i>=team_.size()) return false;
        selected[i]=1;
    }
    bool all=true,upstream=true;
    unsigned changed=0,continuing=0;
    for (std::size_t i=0;i<team_.size();++i) {
        const auto& u=team_[i];
        if (u.assigned && id(u.motion.to)!=entry_ && !east_.reachable[id(u.motion.to)]) return false;
        if (!u.arrived && (!selected[i] || u.goal==goal)) ++continuing;
        if (u.goal==goal) continue;
        if (selected[i]) {
            ++changed;
            if (u.assigned || id(u.motion.to)==entry_) upstream=false;
        } else all=false;
    }
    if (!changed) return false;
    if (all) return retarget(goal);

    const bool transfer=handoff_==Handoff::carry && !redirected() &&
                        stage_==Stage::ready && stats_.passed<team_.size();
    ++serial_;
    stats_.retained=stats_.diverted=0;
    stats_.retries=stats_.retryNodes=0;
    // Preserve existing departures when at least as many active units
    // are keeping their goals. A mass turn otherwise queues hundreds of
    // competing splice searches behind routes that are being abandoned.
    const bool adaptive=split() && repeat_!=Repeat::legacy;
    const bool keepQueue=adaptive && continuing>=changed;
    if (split() && amendSplit(selected,goal,keepQueue)) {
        // Only charge work since this order, even when an unselected
        // vehicle's search was already in progress.
        split_->searchNodes=0;
        split_->compact=repeat_==Repeat::compact && keepQueue && changed>=32;
        east_.goal=id(goal);
        return true;
    }
    for (std::size_t i=0;i<team_.size();++i) {
        auto& u=team_[i];
        if (selected[i] && u.goal!=goal) {
            u.goal=goal;
            if (u.arrived) { u.arrived=false; --stats_.arrived; }
        }
    }
    if (transfer && upstream) pending_=id(goal);
    else {
        startSplit(id(goal),transfer);
        auto& s=*split_;
        s.batchRebuild=adaptive && s.drained && changed>=32;
        s.turnColumn=s.batchRebuild && !keepQueue;
    }
    return true;
}

void Passage::startSplit(int goal,bool transfer) {
    ++builds_;
    pending_=-1;
    east_.goal=goal;
    stats_.candidates=stats_.inherited=stats_.continued=0;
    if (!transfer) places_.clear();
    for (auto& u:team_) {
        u.bay=-1;
        u.launch=0;
        u.diverting=false;
        if (!transfer || id(u.goal)!=rally_) u.exit.clear();
    }
    // The approach belongs to the fixed gate. Only the east-side
    // reservations have to be replaced when a subset changes orders.
    if (stage_!=Stage::tree) stage_=Stage::ready;
    beginSplit();
    if (transfer) {
        auto& s=*split_;
        // Sample after the commanded vehicles have given up their
        // spaces, before any bystander is asked to move. Keep the
        // policy stable for this split as the rest of the fleet arrives.
        s.denseHandoff=4ULL*stats_.arrived>=team_.size();
        s.preferred.assign(parent_.size(),-1);
        for (int i=0;i<int(team_.size());++i) {
            const auto& u=team_[i];
            if (!u.exit.empty()) {
                ++stats_.candidates;
                s.preferred[u.exit.front()]=i;
            }
        }
    }
}

bool Passage::amendSplit(std::span<const unsigned char> selected,Cell goal,bool keepQueue) {
    auto& s=*split_;
    // Validate the entire edit first. An approaching unit has no booking
    // yet. A finished bay is off the through roads and has remained solid
    // since booking, so no other path relies on its owner leaving.
    bool restart=false;
    for (int i=0;i<int(team_.size());++i) {
        const auto& u=team_[i];
        if (!selected[i] || u.goal==goal) continue;
        if (!u.assigned && id(u.motion.to)!=entry_) continue;
        // A unit already in the work queue has no reservation to cancel.
        // Its occupied origin and its dependency order must not change.
        if (keepQueue && s.live && u.passed && !u.arrived && u.bay<0) continue;
        if (!s.live || u.bay<0 || s.solid[u.bay]!=i || s.roads[u.bay] ||
            std::find(s.bays.begin(),s.bays.end(),u.bay)==s.bays.end()) return false;
        // An in-flight car may continue on its old reservation while
        // a replacement is searched. Never freeze it on a shared lane.
        if (!u.arrived) {
            if (!u.passed) return false;
            if (u.motion.from==u.motion.to && !u.diverting &&
                (!keepQueue || u.exit.empty())) return false;
        } else if (u.bay!=id(u.motion.to)) return false;
        restart=true;
    }
    if (restart) {
        s.reusing=true;
        if (s.head==s.work.size()) {
            s.work.clear();
            s.head=0;
        }
        s.drained=stats_.passed==team_.size();
    }
    s.yields=0;
    for (int i=0;i<int(team_.size());++i) {
        auto& u=team_[i];
        if (!selected[i] || u.goal==goal) {
            if (!u.arrived && u.bay>=0 && !u.diverting) ++stats_.retained;
            continue;
        }
        u.goal=goal;
        if (!u.arrived) {
            if (!u.assigned) continue;
            if (!s.retryAfter.empty()) s.retryAfter[i]=0;
            // Replacing a pending order invalidates both search candidates,
            // never a committed edge or the unit's existing queue entry.
            if (s.head<s.work.size() && s.work[s.head]==i) {
                s.frontier={};
                s.destination=-1;
                s.fallback.clear();
            }
            if (u.bay<0) continue;
            u.diversionOrder=serial_;
            if (!u.diverting) {
                u.diverting=true;
                if (u.motion.from==u.motion.to) {
                    if (s.onDeparture.empty()) s.onDeparture.resize(team_.size());
                    s.onDeparture[i]=true;
                } else s.restarts.push_back(i);
            }
            continue;
        }
        // Keep the old bay solid until reserve() has booked the departure.
        s.restarts.push_back(i);
        u.arrived=false;
        --stats_.arrived;
        u.bay=-1;
        u.launch=0;
    }
    return true;
}

bool Passage::routing() const {
    if (planning()) return true;
    if (!split()) return false;
    const auto& s=*split_;
    return !s.indexed || !s.restarts.empty() || s.head<s.work.size();
}

unsigned Passage::yielding() const { return split()?split_->yields:0; }

void Passage::beginSplit() {
    auto& s=split_.emplace();
    s.drained=stats_.passed==team_.size();
    const auto size=parent_.size();
    s.solid.assign(size,-1); s.roads.resize(size);
    s.parent.assign(size,-1);
    s.cost.assign(size,std::numeric_limits<long long>::max());
    s.calendar.resize(size); s.release.resize(size); s.last.resize(size); s.travel.resize(size);
    for (int i=0;i<int(team_.size());++i) {
        const int k=id(team_[i].motion.to);
        if (east_.reachable[k]) s.solid[k]=i;
    }
    // Start on open pavement. The tree prefers continuous aisles over
    // parking rows and penalizes crossing a parked unit most heavily.
    int root=-1;
    for (int k=0;k<int(size);++k) {
        if (!east_.reachable[k] || s.solid[k]>=0) continue;
        root=k;
        const auto p=cell(k);
        if (p.x%3 || p.y%3) continue;
        if (std::all_of(axes.begin(),axes.end(),[&](Cell d){
            const Cell q{p.x+d.x,p.y+d.y};
            return grid_.contains(q) && east_.reachable[id(q)] && s.solid[id(q)]<0;
        })) break;
    }
    if (root<0) throw std::logic_error("No free road in split sector");
    s.cost[root]=0; s.parent[root]=root;
    s.frontier.emplace(0,0,root);
}

void Passage::buildRoads(unsigned budget) {
    auto& s=*split_;
    while (!s.frontier.empty() && stats_.nodes<budget) {
        const auto [cost,unused,k]=s.frontier.top(); s.frontier.pop();
        if (cost!=s.cost[k]) continue;
        ++stats_.nodes;
        s.order.push_back(k);
        const auto p=cell(k);
        // Connect the open intersections and each occupied origin that
        // must leave. Unrelated parked units stay put whenever possible.
        if ((cost<blocked && !(p.x%3) && !(p.y%3) &&
             (s.preferred.empty() || s.preferred[k]<0)) ||
            (s.solid[k]>=0 && !team_[s.solid[k]].arrived)) s.roads[k]=1;
        for (auto d:axes) {
            const Cell q{p.x+d.x,p.y+d.y};
            if (!grid_.contains(q)) continue;
            const int next=id(q);
            if (!east_.reachable[next]) continue;
            const int occupant=s.solid[next];
            const auto toll=occupant<0?0LL:blocked*(team_[occupant].arrived?1024:1);
            const bool claimed=!s.preferred.empty() && s.preferred[next]>=0;
            const auto candidate=cost+toll+(claimed?64:0)+((q.x%3 && q.y%3)?6:1);
            if (candidate>=s.cost[next]) continue;
            s.cost[next]=candidate;
            s.parent[next]=k;
            s.frontier.emplace(candidate,0,next);
        }
    }
    if (!s.frontier.empty()) return;
    s.roads[id({entry().x+1,entry().y})]=1;
    for (auto it=s.order.rbegin();it!=s.order.rend();++it)
        if (s.roads[*it]) s.roads[s.parent[*it]]=1;

    if (parking_==Parking::nearby && (s.denseHandoff || s.drained))
        s.yielding.resize(team_.size());
    // Parent before child lets a boxed-in unit use an aisle opened by
    // its neighbors. A yielding neighbor retains its own rally.
    for (int k:s.order) {
        if (s.roads[k]) {
            const int who=s.solid[k];
            if (who<0) continue;
            auto& u=team_[who];
            if (u.arrived) {
                if (!s.yielding.empty()) s.yielding[who]=true;
                u.arrived=false;
                --stats_.arrived;
                ++s.yields;
            }
            s.work.push_back(who);
        } else if (s.solid[k]<0) {
            const auto p=cell(k);
            for (auto d:axes) {
                const Cell q{p.x+d.x,p.y+d.y};
                if (grid_.contains(q) && s.roads[id(q)] && s.cost[id(q)]<blocked) {
                    s.bays.push_back(k);
                    break;
                }
            }
        }
    }
    if (!s.preferred.empty()) {
        // Clear the front of an outbound column first. Never move a
        // dependent in front of a car required to open its escape road.
        const auto rank=[&](int who) {
            const int k=id(team_[who].motion.to);
            return std::pair{s.cost[k]/blocked,-depth_[k]};
        };
        std::stable_sort(s.work.begin(),s.work.end(),[&](int a,int b){return rank(a)<rank(b);});
    }
    // Fix the classification before incoming gate requests are appended.
    // A small edit of an already parked column keeps the old bay rules.
    s.localParking=!s.yielding.empty() && s.yields>0 &&
                   (s.denseHandoff || s.work.size()>=32);
    if (s.batchRebuild) s.localParking=true;
    if (s.turnColumn) {
        // A road parent must leave before its dependents. Within a
        // dependency tier, clear bystanders and the nearer origins first.
        const auto rank=[&](int i) {
            const auto& u=team_[i];
            const auto p=u.motion.to;
            const int x=p.x-u.goal.x,y=p.y-u.goal.y;
            return std::tuple{s.cost[id(p)]/blocked,id(u.goal)==east_.goal,x*x+y*y};
        };
        std::stable_sort(s.work.begin(),s.work.end(),[&](int a,int b){return rank(a)<rank(b);});
    }
    s.indexed=true;
}

void Passage::dispatchTeams(unsigned budget) {
    auto& s=*split_;
    const auto before=stats_.nodes;
    if (!s.indexed) buildRoads(budget);
    bool moving=false;
    for (int i=0;i<int(team_.size());++i) {
        auto& u=team_[i];
        const auto& m=u.motion;
        if (u.assigned && m.from!=m.to) moving=true;
        if (m.from==m.to && id(m.to)==entry_ && u.bay<0 && s.indexed &&
            (s.work.empty() || s.work.back()!=i)) {
            // A car already assigned at the gate owns its ordinal,
            // even if its new goal invalidated that route.
            if (!s.preferred.empty() && !u.assigned) ++taken_;
            u.assigned=true;
            s.work.push_back(i);
        }
    }
    // The old order may still own part of a diagonal. Never revoke it.
    if (s.indexed && !moving) s.live=true;
    if (s.live) {
        // Serve an incoming gate request first. While the gate is still
        // feeding, admit one parked restart per tick instead of placing
        // the entire batch in front of the next arrival.
        auto scan=s.restarts.size();
        auto allowance=s.drained?scan:std::size_t{1};
        while (stats_.nodes<budget) {
            if (s.head==s.work.size()) {
                if (s.restarts.empty() || !allowance) break;
                const bool defer=s.compact && !s.retryAfter.empty();
                if (defer && !scan) break;
                // Scan the queue at most once. Deferred requests cost no
                // search budget and cannot block a ready request behind them.
                if (scan) --scan;
                const auto next=s.restarts.front();
                s.restarts.pop_front();
                if (defer && s.retryAfter[next]>stats_.ticks) {
                    s.restarts.push_back(next);
                    continue;
                }
                s.work.push_back(next);
                --allowance;
            }
            const int who=s.work[s.head];
            if (s.destination>=0 && s.origin!=id(team_[who].motion.to)) {
                // A sliced search lost its junction while the old route ran.
                retryDiversion(who);
                continue;
            }
            if (s.destination<0) {
                if (!s.preferred.empty() && carryRoute(who)) continue;
                startRoute(who);
            }
            bookRoute(who);
        }
        for (int i=0;i<int(team_.size());++i) {
            auto& u=team_[i];
            if (u.bay<0 || u.exit.empty() || u.motion.from!=u.motion.to || u.launch>stats_.ticks)
                continue;
            const auto p=u.motion.to,q=cell(u.exit.back());
            depart(i,u.exit.back(),p.x!=q.x && p.y!=q.y?4:3);
            u.exit.pop_back();
            if (!s.onDeparture.empty() && s.onDeparture[i]) {
                s.onDeparture[i]=false;
                s.restarts.push_back(i);
            }
        }
    }
    const auto work=stats_.nodes-before;
    if (work && !before) ++stats_.planning;
    stats_.expanded+=work;
    stats_.peak=std::max(stats_.peak,stats_.nodes);
}
} // namespace wi::flow
