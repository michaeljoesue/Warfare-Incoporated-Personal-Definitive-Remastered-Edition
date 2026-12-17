#pragma once

#include "wi/session.hpp"
#include "wi/gait.hpp"
#include "wi/traffic.hpp"
#include <array>
#include <deque>
#include <memory>
#include <vector>

namespace wi::ux {
using viewport::Point;
using viewport::Rect;
using viewport::View;
using Mask = unsigned;
constexpr unsigned count = 4;
constexpr Mask all = (1u << count) - 1;
constexpr Mask bit(unsigned slot) { return 1u << slot; }

struct Rover {
    Cell at{}, previous{}, heading{1,0};
    std::deque<Cell> path;
};
enum class Light { unknown, explored, visible };
struct Image {
    unsigned slot;
    Point center; // Physical output pixels, including the viewport offset.
    Cell heading;
    Rect hit;
    double degrees = 0;
    FootPose feet{};
};

// The renderer and input adapter use the same ordered, clipped set of images.
// A reset invalidates slot IDs even when the trial changes the fleet size.
struct PresentedFrame {
    View view{};
    unsigned epoch = 0;
    std::vector<Image> images;
    std::array<Point,traffic::column> radar{};
    std::optional<Cell> contact;
    Mask pick(Point window) const;
    Mask within(Point first, Point last) const;
    Mask onScreen() const;
};

class Squad {
public:
    explicit Squad(const Grid& map);
    void reset(const Grid& map);
    bool mode(const Grid& map,bool enabled,bool crossing=false,bool large=false,bool infantry=false);
    bool deploy(const Grid& map,unsigned number,bool crossing,bool infantry);
    bool march(const Grid& map);
    unsigned crossed() const;
    unsigned queued() const;
    unsigned longestWait() const { return longestWait_; }
    bool infantry() const { return infantry_; }
    bool finishingStride() const;
    const Gait& gait(unsigned i) const { return gait_.at(i); }
    FootPose feet(unsigned i,bool smooth) const { return gait(i).pose(smooth?alpha_:1); }
    unsigned slots() const { return static_cast<unsigned>(rovers_.size()); }
    Mask activeMask() const { return (1u<<slots())-1; }
    bool gate();
    traffic::Edit barrier(Cell cell);
    bool clearBarriers();
    const traffic::Dispatch* dispatch() const { return dispatch_.get(); }
    const traffic::Fleet* fleet() const { return dispatch_ ? &dispatch_->fleet() : nullptr; }
    unsigned budget() const {
        if (slowPlan || preview_) return traffic::Dispatch::inspectBudget;
        return slots()>traffic::convoy?traffic::Dispatch::columnBudget:traffic::Dispatch::normalBudget;
    }
    unsigned frameNodes() const { return frameNodes_; }
    void armSplit() { splitIn_=18; }
    unsigned splitIn() const { return splitIn_; }
    void toggleBudget() {
        slowPlan=budget()!=traffic::Dispatch::inspectBudget;
        preview_=false;
    }
    bool slowPlan = false;
    bool curves = true;
    void advance(FrameStep frame);
    Result order(const Grid& map, Cell target, bool append);
    void stop();
    const Rover& rover(unsigned id) const { return rovers_.at(id); }
    Light light(Cell c) const;
    PresentedFrame compose(const View& view, bool smooth) const;
    bool select(const PresentedFrame& frame, Mask hits, bool toggle);
    Mask selection() const { return selected_; }
    void assign(unsigned slot);
    Mask group(unsigned slot) const { return groups_.at(slot); }
    std::optional<Point> recall(unsigned slot);
    unsigned epoch() const { return epoch_; }

private:
    std::vector<Rover> rovers_;
    std::array<Mask,10> groups_{};
    std::array<Light,30*17> fog_{};
    Mask selected_ = all;
    unsigned epoch_ = 0;
    unsigned substep_ = 0;
    double alpha_ = 1;
    friend struct wi::QuickSave;
    // PlanJob holds references into Dispatch. Swapping sessions must keep
    // the dispatcher's address stable, including during checkpoint restore.
    std::unique_ptr<traffic::Dispatch> dispatch_;
    unsigned frameNodes_=0,splitIn_=0;
    Mask eastStart_=0,crossed_=0;
    unsigned longestWait_=0;
    void observePass();
    bool preview_=false;
    bool infantry_=false,secondHalf_=false;
    std::array<Gait,traffic::column> gait_{};
    void updateGait(bool advanced);
    void interpolateFleet(double fraction);
    void cancelSplit() { splitIn_=0; preview_=false; }
    void syncFleet();
    void reveal();
};
} // namespace wi::ux
