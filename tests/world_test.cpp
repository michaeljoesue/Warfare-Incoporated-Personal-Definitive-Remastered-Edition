#include "wi/world.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
void expect(bool pass, const char* message) {
    if (!pass) { std::cerr << message << '\n'; std::exit(1); }
}
void reject(const std::string& data) {
    std::istringstream input(data);
    try { wi::Grid map(input); }
    catch (const std::invalid_argument&) { return; }
    expect(false, "Accepted malformed grid");
}
}

int main(int argc, char** argv) {
    using wi::Cell;
    using wi::Result;
    expect(argc == 2, "Expected map argument");
    std::ifstream src(argv[1]);
    wi::World world{wi::Grid{src}};
    expect(world.position() == Cell{4,7}, "Wrong spawn");
    expect(world.move({24,5}) == Result::accepted && world.remaining() == 30, "Detour length");
    expect(world.move({23,11}) == Result::unreachable, "Enclosed target");
    expect(world.move({-1,0}) == Result::outside, "Out of bounds");
    expect(world.move({10,7}) == Result::blocked && world.remaining() == 30, "Route loss");
    for (int n = 0; n < 30; ++n) {
        Cell prev = world.position();
        world.advance();
        Cell cur = world.position();
        expect(world.map().passable(cur), "Crossed an obstacle");
        expect(std::abs(prev.x-cur.x) + std::abs(prev.y-cur.y) == 1, "Invalid step");
    }
    expect(world.position() == Cell{24,5} && world.remaining() == 0, "Arrival");
    world.advance();
    expect(world.tick() == 31 && world.position() == Cell{24,5}, "Drift");
    world.reset();
    expect(world.position() == Cell{4,7} && world.tick() == 0, "Reset");
    world.move({24,5});
    world.advance();
    expect(world.move({4,7}) == Result::accepted && world.remaining() == 1, "Reroute");
    world.advance();
    world.move({24,5});
    expect(world.move(world.position()) == Result::already_there && !world.remaining(), "Same cell");
    world.move({24,5});
    world.stop();
    world.advance();
    expect(world.position() == Cell{4,7} && !world.remaining(), "Stop");
    std::istringstream tie("S..\r\n...\r\n");
    wi::Grid g(tie);
    const auto route = g.path({0,0},{1,1});
    expect(route.size() == 2 && route[0] == Cell{1,0}, "Tie order");
    reject(""); reject(".."); reject("SS"); reject("S#\n."); reject("S?");
    reject("S" + std::string(256,'.'));
    std::cout << "T01 native movement checks passed\n";
}
