#include "wi/session.hpp"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {
using namespace wi;
constexpr Nanoseconds ms = 1'000'000;
void check(bool ok, const char* why) {
    if (!ok) { std::cerr << why << '\n'; std::exit(1); }
}
bool near(viewport::Point a, double x, double y) {
    return std::abs(a.x-x) < 1e-9 && std::abs(a.y-y) < 1e-9;
}

void cadence(const Grid& grid, unsigned hz, bool fast) {
    Session sim(grid);
    sim.clock.doubleSpeed(fast, 0);
    check(sim.order({24,5}) == Result::accepted, "Route A");
    const auto path = grid.path(grid.start(), {24,5});
    const Nanoseconds period = StepClock::period / (fast ? 2 : 1);
    for (Nanoseconds i = 0; i < hz * 3; ++i) {
        const auto t = i * 1'000'000'000 / hz;
        sim.update(t);
        const auto& w = sim.world();
        const auto tick = t / period;
        check(w.tick() == tick, "Tick drift");
        check(w.position() == (tick ? path.at(tick - 1) : grid.start()), "Route drift");
        if (!w.remaining()) {
            check(tick == 30 && w.position() == Cell{24,5}, "Arrival step changed");
            check(!sim.destination(), "Stale destination");
            sim.update(t + period);
            check(near(sim.center(),24.5,5.5), "Final pose");
            return;
        }
    }
    check(false, "No arrival");
}

void transitions(const Grid& grid) {
    Session sim(grid);
    sim.update(50*ms);
    sim.order({5,7});
    sim.update(170*ms);
    check(near(sim.center(),5,7.5) && near(sim.center(false),5.5,7.5), "Midpoint");
    sim.clock.pause(true,170*ms);
    sim.clock.focus(false,200*ms);
    sim.clock.focus(true,9'000*ms);
    check(!sim.update(10'170*ms).steps && near(sim.center(),5,7.5), "Pause lost pose");
    sim.clock.pause(false,10'170*ms);
    check(sim.update(10'209*ms).steps == 0, "Pause time leaked");
    check(sim.update(10'210*ms).steps == 1, "Fraction lost on resume");
    sim.clock.focus(false,10'210*ms);
    sim.clock.focus(true,25'000*ms);
    check(!sim.update(25'001*ms).steps, "Focus catch-up");
    sim.clock.rebase(40'000*ms);
    check(!sim.update(40'001*ms).steps, "Resize catch-up");
    sim.order({24,5});
    const auto n = sim.world().remaining();
    check(sim.order({23,11}) == Result::unreachable && sim.world().remaining() == n &&
          sim.destination() == Cell{24,5}, "Bad order replaced route");
    sim.stop();
    check(!sim.destination() && !sim.world().remaining(), "Stop");
    sim.reset(41'000*ms);
    check(!sim.world().tick() && near(sim.center(),4.5,7.5), "Reset");
    check(!sim.update(41'079*ms).steps, "Reset accumulator");
}
void debt() {
    StepClock c;
    c.sample(0);
    auto f = c.sample(1'000*ms);
    check(f.steps == 5 && f.pending == 7 && f.alpha == 1.0, "Overrun cap");
    c.pause(true,1'000*ms);
    check(c.sample(2'000*ms).steps == 0, "Paused backlog");
    c.pause(false,2'000*ms);
    check(c.sample(2'000*ms).pending == 2, "Lost backlog");
    f = c.sample(2'000*ms);
    check(f.steps == 2 && f.pending == 0 && f.alpha == 0.5, "Remainder");
    c.doubleSpeed(true,2'000*ms);
    check(c.sample(2'020*ms).steps == 1, "Speed change");
    check(!c.sample(0).steps, "Reverse time underflow");
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const Grid grid(input);
    for (unsigned hz : {30,60,120,144,165}) {
        cadence(grid,hz,false);
        cadence(grid,hz,true);
    }
    check(near(interpolate({0,1},{1,1},0),0.5,1.5) &&
          near(interpolate({0,1},{1,1},0.5),1,1.5) &&
          near(interpolate({0,1},{1,1},1),1.5,1.5), "Interpolation endpoints");
    transitions(grid);
    debt();
    std::cout << "T02.2: 30/60/120/144/165 Hz x 1x/2x, arrival step 30, pause/focus/debt passed\n";
}
