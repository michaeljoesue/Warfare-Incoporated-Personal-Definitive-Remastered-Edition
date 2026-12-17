#pragma once

#include "wi/squad.hpp"
#include <SDL3/SDL.h>
#include <string_view>
#include <filesystem>
#include <string>

namespace wi::client {
using viewport::Point;
using viewport::Rect;
using viewport::View;

constexpr Cell beaconA{24,5}, beaconB{23,11};
constexpr Rect board{0,54,1080,612}, radar{1090,101,180,102};
constexpr Rect sendA{1094,423,172,42}, sendB{1094,474,172,42};
constexpr Rect stopButton{1094,525,172,42}, homeButton{1094,588,172,42};

struct Scene {
    explicit Scene(Grid grid, bool multi = false);
    std::optional<ux::Squad> squad;
    ux::PresentedFrame presented, pending;
    bool switching = false, selecting = false;
    unsigned roster=traffic::convoy;
    Point anchor{};
    void presentedNow();
    void cancelInput();
    void moveCamera(Nanoseconds now);
    bool squadInput(const SDL_Event& e, Nanoseconds now, SDL_Keymod mods);
    Session sim;
    View view{};
    // Virtual HUD coordinates are fitted to the physical output, including bars.
    double scale = 1, left = 0, top = 0;
    bool valid = false, smooth = true, fast = false, focused = true, minimized = false;
    bool dragging = false, running = true, rebuild = false;
    Point cursor{-1,-1};
    std::string_view status = "READY";
    std::optional<Cell> rejected;
    std::filesystem::path saveDirectory;
    std::string notice;
    bool noticeError=false;
    Nanoseconds noticeUntil=0;
    unsigned completedMoves = 0;

    void resize(int logicalW, int logicalH, int pixelsW, int pixelsH, Nanoseconds now);
    Rect pixels(Rect box) const;
    Point screen(Point world) const;
    bool over(Rect box) const;
    void event(const SDL_Event& e, Nanoseconds now, SDL_Keymod mods);
    FrameStep update(Nanoseconds now);
    void order(Cell target, bool append = false);
    void editBarrier(std::optional<Cell> tile,Nanoseconds now);
    void trial(bool enabled,bool crossing,Nanoseconds now,std::optional<bool> foot={});
    void march(Nanoseconds now);
    void columnTrial(Nanoseconds now);
    const traffic::Fleet* fleet() const { return squad ? squad->fleet() : nullptr; }
private:
    Point grip_{}, velocity_{};
    std::optional<Point> focusTarget_;
    std::array<bool,4> arrows_{};
    std::optional<Nanoseconds> cameraTime_;
    std::optional<unsigned> lastGroup_;
    Nanoseconds groupAt_ = 0;
    ux::Mask pressed_ = 0;
    bool toggle_ = false, double_ = false;
    void focusOn(Point center);
    void cancelPan();
    unsigned long long orderTick_ = 0;
    void key(SDL_Keycode key, Nanoseconds now);
    void click(Uint8 button);
    void pan(double x, double y);
    void zoom(Point at, double factor);
    void home();
    void stop();
    void checkpoint(bool save,bool previous,Nanoseconds now);
};
} // namespace wi::client
