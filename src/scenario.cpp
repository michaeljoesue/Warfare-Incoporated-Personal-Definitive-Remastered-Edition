#include "wi/world.hpp"

#include <exception>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

// A line-oriented interface for replays, independent of any window or GPU.
int main(int argc, char** argv) try {
    std::ifstream map(argc > 1 ? argv[1] : "T01.map");
    if (!map) { std::cerr << "Cannot open map\n"; return 2; }
    wi::World game{wi::Grid{map}};
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        std::string op, extra;
        if (!(input >> op)) continue;
        const char* state = "ok";
        if (op == "move") {
            wi::Cell target{};
            if (!(input >> target.x >> target.y)) return 2;
            switch (game.move(target)) {
                case wi::Result::accepted:      state = "accepted"; break;
                case wi::Result::already_there: state = "already_there"; break;
                case wi::Result::blocked:       state = "blocked"; break;
                case wi::Result::outside:       state = "outside"; break;
                case wi::Result::unreachable:   state = "unreachable"; break;
            }
        } else if (op == "step") {
            game.advance();
        } else if (op == "stop") {
            game.stop();
        } else if (op == "reset") {
            game.reset();
        } else {
            std::cerr << "Expected move X Y, step, stop or reset\n";
            return 2;
        }
        if (input >> extra) return 2;
        auto p = game.position();
        std::cout << game.tick() << ' ' << p.x << ' ' << p.y << ' '
                  << game.remaining() << ' ' << state << '\n';
    }
    return 0;
} catch (const std::exception& err) {
    std::cerr << err.what() << '\n';
    return 2;
}
