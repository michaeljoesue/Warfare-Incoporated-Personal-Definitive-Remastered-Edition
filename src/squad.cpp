#include "wi/squad.hpp"
#include "wi/relay.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace wi::ux {
namespace {
constexpr Cell relay{18,7};
constexpr unsigned ticksPerCell = 3;
bool inside(Point p, Rect r) {
    return p.x >= r.left && p.x < r.left+r.width && p.y >= r.top && p.y < r.top+r.height;
}
Point pixels(Point p, Point dpi) { return {p.x*dpi.x,p.y*dpi.y}; }
bool intersects(Rect a, Rect b) {
    return a.left < b.left+b.width && a.left+a.width > b.left &&
           a.top < b.top+b.height && a.top+a.height > b.top;
}
} // namespace

Mask PresentedFrame::pick(Point point) const {
    const auto p = pixels(point,view.dpi);
    if (!inside(p,view.content)) return 0;
    for (auto it=images.rbegin();it!=images.rend();++it)
        if (inside(p,it->hit)) return bit(it->slot);
    return 0;
}
Mask PresentedFrame::within(Point first, Point last) const {
    const Point a = pixels(first,view.dpi), b = pixels(last,view.dpi);
    Mask hits = 0;
    for (const auto& image : images) {
        const auto p = image.center;
        if (inside(p,view.content) && p.x >= std::min(a.x,b.x) && p.x <= std::max(a.x,b.x) &&
            p.y >= std::min(a.y,b.y) && p.y <= std::max(a.y,b.y)) hits |= bit(image.slot);
    }
    return hits;
}
Mask PresentedFrame::onScreen() const {
    Mask result = 0;
    for (const auto& image : images) result |= bit(image.slot);
    return result;
}

Squad::Squad(const Grid& map) { reset(map); }
void Squad::reset(const Grid& map) {
    if (map.width()!=30 || map.height()!=17 || !map.passable(relay))
        throw std::invalid_argument("Expected the UX01 map");
    rovers_.resize(count);
    const Cell starts[] = {map.start(),{7,5},{4,10},{7,10}};
    for (unsigned i=0;i<slots();++i) {
        if (!map.passable(starts[i])) throw std::invalid_argument("Invalid UX01 start");
        rovers_[i] = Rover{};
        rovers_[i].previous = rovers_[i].at = starts[i];
    }
    dispatch_.reset();
    infantry_=secondHalf_=false;
    cancelSplit();
    frameNodes_=0;
    eastStart_=crossed_=longestWait_=0;
    ++epoch_;
    selected_ = all;
    groups_.fill(0);
    substep_ = 0;
    alpha_ = 1;
    fog_.fill(Light::unknown);
    // The west approach has been surveyed. East of the pass starts uncharted.
    for (int y=0;y<17;++y) for (int x=0;x<=14;++x) fog_[30*y+x] = Light::explored;
    reveal();
}
bool Squad::mode(const Grid& map,bool enabled,bool crossing,bool large,bool infantry) {
    if (!enabled) { reset(map); return true; }
    return deploy(map,large?traffic::convoy:traffic::size,crossing,infantry);
}

bool Squad::deploy(const Grid& map,unsigned number,bool crossing,bool infantry) {
    if (number!=traffic::size && number!=traffic::convoy && number!=traffic::column)
        throw std::invalid_argument("Unsupported trial size");
    reset(map);
    static_assert(count==traffic::size);
    traffic::Cells starts{};
    for (unsigned i=0;i<slots();++i) starts[i]=rovers_[i].at;
    if (number==traffic::column) {
        rovers_.resize(number);
        dispatch_=std::make_unique<traffic::Dispatch>(map,crossing?relay::massSides:relay::massWest);
        if (crossing) eastStart_=activeMask() & ~((1u<<(number/2))-1u);
    } else if (number==traffic::convoy) {
        rovers_.resize(number);
        dispatch_=std::make_unique<traffic::Dispatch>(map,crossing?relay::sides:relay::west);
    } else {
        dispatch_=std::make_unique<traffic::Dispatch>(map,crossing?relay::fourSides:starts);
    }
    infantry_=infantry;
    if (infantry_) for (unsigned i=0;i<slots();++i) gait_[i].reset(i);
    selected_=activeMask();
    const bool ok=!crossing || dispatch_->crossing();
    syncFleet();
    return ok;
}

bool Squad::march(const Grid& map) {
    mode(map,true,false,false,true);
    constexpr traffic::Cells starts{{{2,7},{4,7},{2,9},{4,9}}};
    constexpr std::array<Cell,8> route{{
        {3,0},{2,-2},{0,-1},{-1,-1},{-4,0},{-1,1},{0,2},{1,1}
    }};
    dispatch_=std::make_unique<traffic::Dispatch>(map,starts);
    syncFleet();
    return dispatch_->formationRoute(route);
}

bool Squad::finishingStride() const {
    if (!infantry_) return false;
    for (unsigned i=0;i<slots();++i) if (gait_[i].travel) return true;
    return false;
}

void Squad::updateGait(bool advanced) {
    for (unsigned n=0;n<slots();++n) {
        const auto& lane=fleet()->lane(n);
        auto& step=gait_[n];
        if (dispatch_->waiting()) step.rest(true);
        else if (lane.current.from!=lane.current.to) {
            if (advanced) step.begin(lane.current);
        } else step.rest(!lane.orders.empty() || !lane.future.empty() ||
                         (dispatch_->affected() & bit(n)));
    }
}

void Squad::interpolateFleet(double fraction) {
    if (dispatch_->waiting()) alpha_=1;
    else if (infantry_) alpha_=((secondHalf_?0.:1.)+fraction)*.5;
    else alpha_=fraction;
}

unsigned Squad::crossed() const { return std::popcount(crossed_); }
unsigned Squad::queued() const {
    unsigned result=0;
    if (fleet()) for (unsigned i=0;i<slots();++i) result+=fleet()->lane(i).wait!=0;
    return result;
}

void Squad::observePass() {
    // Count a completed exit into the opposite half only once per ID.
    // Entering the bottleneck, reversing or an interrupted plan is not a pass.
    for (unsigned i=0;i<slots();++i) {
        const auto& lane=fleet()->lane(i);
        longestWait_=std::max(longestWait_,lane.wait);
        const auto& m=lane.current;
        if (m.part!=m.duration || m.to.x==traffic::gate.x) continue;
        if ((m.to.x>traffic::gate.x)!=bool(eastStart_ & bit(i))) crossed_|=bit(i);
    }
}

void Squad::syncFleet() {
    for (unsigned i=0;i<slots();++i) {
        const auto& track=fleet()->lane(i);
        auto& r=rovers_[i];
        r.previous=track.current.from;
        r.at=track.current.to;
        r.heading=track.heading;
        r.path.clear();
        for (const auto& step:track.future)
            if (step.part==1 && step.from!=step.to) r.path.push_back(step.to);
    }
    reveal();
}

bool Squad::gate() {
    if (!dispatch_ || !dispatch_->toggleGate()) return false;
    cancelSplit();
    syncFleet();
    return true;
}

traffic::Edit Squad::barrier(Cell cell) {
    if (!dispatch_ || light(cell)==Light::unknown) return traffic::Edit::invalid;
    const auto result=dispatch_->toggleBarrier(cell);
    if (result==traffic::Edit::placed || result==traffic::Edit::removed) {
        cancelSplit();
        syncFleet();
    }
    return result;
}

bool Squad::clearBarriers() {
    if (!dispatch_ || !dispatch_->clearBarriers()) return false;
    cancelSplit();
    syncFleet();
    return true;
}

Light Squad::light(Cell c) const {
    if (c.x<0 || c.x>=30 || c.y<0 || c.y>=17) return Light::unknown;
    return fog_[30*c.y+c.x];
}
void Squad::reveal() {
    for (auto& cell : fog_) if (cell==Light::visible) cell = Light::explored;
    for (const auto& r : rovers_) {
        for (int y=0;y<17;++y) for (int x=0;x<30;++x) {
            const int dx = r.at.x-x, dy = r.at.y-y;
            if (dx*dx+dy*dy <= 25) fog_[30*y+x] = Light::visible;
        }
    }
}
void Squad::advance(FrameStep frame) {
    frameNodes_=0;
    if (dispatch_) {
        for (unsigned i=0;i<frame.steps;++i) {
            // On foot one movement interval spans two 80 ms steps. A
            // global plan that holds all positions can still use every step.
            if (infantry_ && secondHalf_) {
                secondHalf_=false;
                updateGait(false);
                continue;
            }
            dispatch_->tick(budget());
            frameNodes_+=dispatch_->lastSlice();
            if (!dispatch_->waiting()) {
                syncFleet();
                if (slots()==traffic::column) observePass();
            }
            if (infantry_) {
                updateGait(true);
                // A stationary team can accept a new order on the very next
                // tick. Only active reservations need a second half-step.
                secondHalf_=!dispatch_->waiting() &&
                    (fleet()->state()==traffic::State::moving || finishingStride());
            }
            if (!dispatch_->pending()) {
                preview_=false;
                // Trigger on movement ticks, independent of display cadence.
                if (splitIn_ && !dispatch_->failed() && --splitIn_==0) {
                    selected_=7u<<(slots()-3);
                    preview_=dispatch_->order(selected_,{23,11})==Result::accepted;
                }
            }
        }
        interpolateFleet(frame.alpha);
        return;
    }
    for (unsigned n=0;n<frame.steps;++n) {
        if (substep_ == 0) {
            for (auto& r : rovers_) {
                r.previous = r.at;
                if (r.path.empty()) continue;
                r.at = r.path.front();
                r.path.pop_front();
                r.heading = {r.at.x-r.previous.x,r.at.y-r.previous.y};
            }
            reveal();
        }
        substep_ = (substep_+1)%ticksPerCell;
    }
    alpha_ = ((substep_+ticksPerCell-1)%ticksPerCell + frame.alpha)/ticksPerCell;
}

Result Squad::order(const Grid& map, Cell target, bool append) {
    if (dispatch_) {
        const auto result=dispatch_->order(selected_,target,append);
        if (result==Result::accepted || result==Result::already_there) cancelSplit();
        return result;
    }
    if (!map.contains(target)) return Result::outside;
    if (!map.passable(target)) return Result::blocked;
    if (!selected_) return Result::unreachable;

    // Find separate nearby destinations on the target's connected component.
    // Shared intermediate cells are intentional in this overlap/picking trial.
    auto next = rovers_;
    std::vector<Cell> reserved;
    for (unsigned i=0;i<slots();++i) if (!(selected_ & bit(i))) {
        const auto& r = rovers_[i];
        reserved.push_back(r.path.empty()?r.at:r.path.back());
    }
    std::vector<Cell> candidates{target};
    std::array<bool,30*17> seen{};
    seen[30*target.y+target.x] = true;
    std::size_t head = 0;
    bool routed = false;
    for (unsigned i=0;i<slots();++i) if (selected_ & bit(i)) {
        auto& r = next[i];
        const Cell from = append && !r.path.empty() ? r.path.back() : r.at;
        Cell dest{};
        do {
            if (head==candidates.size()) return Result::unreachable;
            dest = candidates[head++];
            for (Cell d : {Cell{0,-1},Cell{1,0},Cell{0,1},Cell{-1,0}}) {
                Cell c{dest.x+d.x,dest.y+d.y};
                if (!map.passable(c) || seen[30*c.y+c.x]) continue;
                seen[30*c.y+c.x] = true;
                candidates.push_back(c);
            }
        } while (std::find(reserved.begin(),reserved.end(),dest)!=reserved.end());
        auto route = map.path(from,dest);
        if (from!=dest && route.empty()) return Result::unreachable;
        if (!append) r.path.clear();
        r.path.insert(r.path.end(),route.begin(),route.end());
        routed |= !r.path.empty();
    }
    rovers_.swap(next);
    return routed ? Result::accepted : Result::already_there;
}
void Squad::stop() {
    cancelSplit();
    if (dispatch_) { dispatch_->stop(selected_); syncFleet(); return; }
    for (unsigned i=0;i<slots();++i) if (selected_ & bit(i)) rovers_[i].path.clear();
}

PresentedFrame Squad::compose(const View& view, bool smooth) const {
    PresentedFrame out;
    out.epoch = epoch_;
    out.view = view;
    const double tile = view.pixelsPerCell;
    for (unsigned i=0;i<slots();++i) {
        const auto& r = rovers_[i];
        auto w = interpolate(r.previous,r.at,smooth?alpha_:1);
        double angle = r.heading.x==1 ? 0 : r.heading.x==-1 ? 180 : r.heading.y==1 ? 90 : 270;
        if (dispatch_) {
            const auto pose=fleet()->pose(i,smooth?alpha_:1,!infantry_ && smooth && curves);
            w=pose.center;
            angle=pose.degrees;
        }
        out.radar[i] = w;
        const Point p{view.content.left+(w.x-view.origin.x)*tile,
                      view.content.top+(w.y-view.origin.y)*tile};
        const double d=dispatch_?tile*.82:tile;
        const Rect box=infantry_?Rect{p.x-.34*tile,p.y-.82*tile,.68*tile,.99*tile}
                                :Rect{p.x-d*.5,p.y-d*.5,d,d};
        if (intersects(box,view.content))
            out.images.push_back({i,p,r.heading,box,angle,infantry_?feet(i,smooth):FootPose{}});
    }
    std::sort(out.images.begin(),out.images.end(),[](const Image& a,const Image& b) {
        return a.center.y != b.center.y ? a.center.y < b.center.y : a.slot < b.slot;
    });
    if (light(relay)==Light::visible) out.contact = relay;
    return out;
}
bool Squad::select(const PresentedFrame& frame, Mask hits, bool toggle) {
    if (frame.epoch!=epoch_) return false;
    splitIn_=0;
    const Mask visible = hits & frame.onScreen() & activeMask();
    selected_ = toggle ? selected_^visible : visible;
    return true;
}
void Squad::assign(unsigned slot) { groups_.at(slot) = selected_; }
std::optional<Point> Squad::recall(unsigned slot) {
    const Mask group = groups_.at(slot);
    if (!group) return {};
    splitIn_=0;
    selected_ = group;
    Point sum{};
    for (unsigned i=0;i<slots();++i) if (group & bit(i)) {
        sum.x += rovers_[i].at.x+0.5;
        sum.y += rovers_[i].at.y+0.5;
    }
    return Point{sum.x/std::popcount(group),sum.y/std::popcount(group)};
}
} // namespace wi::ux
