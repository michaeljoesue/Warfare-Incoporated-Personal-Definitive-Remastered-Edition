// Standalone T01 replay generator. Do not link the engine or reuse its pathfinder.
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr int width = 30, height = 17, count = width * height;
constexpr int start = 7 * width + 4;
using Distances = std::array<int, count>;

std::array<int,4> neighbours(int at) {
    // Horizontal edges must not wrap onto another row.
    return {at - width, at % width == width-1 ? -1 : at+1,
            at + width, at % width == 0 ? -1 : at-1};
}

struct Replay {
    std::string tiles;
    std::ofstream input, expected;
    int position = start, tick = 0, lines = 0;
    std::vector<int> route;

    Replay(const char* map, const char* commands, const char* results)
        : input(commands), expected(results) {
        std::ifstream file(map);
        for (std::string row; std::getline(file, row); ) {
            if (!row.empty() && row.back() == '\r') row.pop_back();
            if (row.size() != width) throw std::runtime_error("Invalid T01 row");
            tiles += row;
        }
        if (tiles.size() != count || tiles[start] != 'S' || tiles[5*width+24] != 'A'
            || tiles[11*width+23] != 'B') throw std::runtime_error("Wrong T01 map");
    }

    void record(std::string_view result = "ok") {
        ++lines;
        expected << tick << ' ' << position % width << ' ' << position / width
                 << ' ' << route.size() << ' ' << result << '\n';
    }

    // Flood backwards from the goal. Descend distances in N/E/S/W order.
    // Failed moves must leave any current route intact.
    std::string_view plan(int x, int y) {
        if (x < 0 || x >= width || y < 0 || y >= height) return "outside";
        const int target = y*width + x;
        if (tiles[target] == '#') return "blocked";
        if (target == position) { route.clear(); return "already_there"; }
        Distances distance;
        distance.fill(-1);
        distance[target] = 0;
        std::vector<int> queue{target};
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const int here = queue[i];
            for (int n : neighbours(here)) {
                if (n < 0 || n >= count || tiles[n] == '#' || distance[n] >= 0) continue;
                distance[n] = distance[here] + 1;
                queue.push_back(n);
            }
        }
        if (distance[position] < 0) return "unreachable";
        route.clear();
        for (int here = position; here != target; ) {
            const int before = here;
            for (int n : neighbours(here)) {
                if (n >= 0 && n < count && distance[n] == distance[here] - 1) {
                    route.push_back(n);
                    here = n;
                    break;
                }
            }
            if (here == before) throw std::logic_error("Broken distance gradient");
        }
        return "accepted";
    }

    std::string_view move(int x, int y) {
        input << "move " << x << ' ' << y << '\n';
        auto result = plan(x,y);
        record(result);
        return result;
    }
    void step() {
        input << "step\n";
        ++tick;
        if (!route.empty()) { position = route.front(); route.erase(route.begin()); }
        record();
    }
    void finish() { while (!route.empty()) step(); }
    void stop() { input << "stop\n"; route.clear(); record(); }
    void reset() {
        input << "reset\n";
        tick = 0;
        position = start;
        route.clear();
        record();
    }
};
} // namespace

int main(int argc, char** argv) try {
    if (argc != 4) return 2;
    Replay r(argv[1], argv[2], argv[3]);
    r.move(24,5);
    r.move(23,11);
    r.move(10,7);
    r.move(-1,1);
    r.move(30,17);
    r.finish();
    r.reset();
    r.move(24,5);
    r.step();
    r.move(4,7);
    r.step();
    r.move(24,5);
    r.stop();
    r.step();
    r.move(4,7);

    int accepted = 0, blocked = 0, unreachable = 0, same = 0;
    for (int i = 0; i < count; ++i) {
        r.reset();
        auto result = r.move(i % width, i / width);
        if (result == "accepted") ++accepted;
        if (result == "blocked") ++blocked;
        if (result == "unreachable") ++unreachable;
        if (result == "already_there") ++same;
        r.finish();
    }
    r.input.close();
    r.expected.close();
    if (!r.input || !r.expected) throw std::runtime_error("Cannot write replay data");
    if (r.lines != 7582 || accepted != 351 || blocked != 146 || unreachable != 12 || same != 1)
        throw std::runtime_error("Unexpected T01 case counts");
    std::cout << count << " cells, " << r.lines << " operations generated\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
