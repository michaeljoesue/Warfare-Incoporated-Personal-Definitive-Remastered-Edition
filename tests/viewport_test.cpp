#include "wi/viewport.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
using namespace wi::viewport;
using wi::Cell;

void expect(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
bool close(Point a, Point b) {
    return std::abs(a.x-b.x) < 1e-9 && std::abs(a.y-b.y) < 1e-9;
}

void bounds() {
    View v{{80,40,960,544}, {30,17}, {0,0}, 32};
    expect(pick(v,{80,40}) == Cell{0,0}, "Origin");
    expect(pick(v,{1039,583}) == Cell{29,16}, "Last cell");
    expect(!pick(v,{79,40}) && !pick(v,{80,39}) &&
           !pick(v,{1040,40}) && !pick(v,{80,584}), "Outside content");
    expect(!worldToWindow(v,{30,16}) && !worldToWindow(v,{0,-0.1}), "Outside map");
    v.map = {40,30};
    v.origin = {3.25,2.5};
    expect(pick(v,{103,55}) == Cell{3,2} && pick(v,{104,56}) == Cell{4,3},
           "Fractional camera lost precision");
    expect(!worldToWindow(v,{3,3}), "Cell outside view");
    v.origin = {-5,100};
    auto bounded = constrain(v);
    expect(bounded && close(bounded->origin,{0,13}), "Camera clamp");

    v.map = {10,7};
    expect(!pick(v,{399.99,200}) && !pick(v,{400,199.99}), "Negative fraction in inner bars");
    expect(pick(v,{400,200}) == Cell{0,0} && pick(v,{719,423}) == Cell{9,6}, "Centered map");
    expect(!pick(v,{720,200}) && !pick(v,{400,424}), "Far inner bars");
    expect(!zoomAt(v,{399,200},64), "Zoom from an inner bar");
    v.map = {10,30};
    bounded = constrain(v);
    expect(bounded && close(bounded->origin,{-10,13}), "Center and clamp independently");
}

void dpiAndMinimap() {
    View v{{96,48,960,544}, {40,30}, {3,2}, 48, {1.5,1.5}};
    expect(pick(v,{256,160}) == Cell{9,6}, "150 percent DPI");
    v.dpi.y = 2;
    expect(pick(v,{256,120}) == Cell{9,6}, "Independent DPI axes");
    auto pixel = worldToWindow(v,{9.25,6.375});
    expect(pixel && close(*pixel,{264,129}), "Inverse scaling");
    auto world = windowToWorld(v,*pixel);
    expect(world && close(*world,{9.25,6.375}), "World round trip");
    constexpr Rect mini{900,600,300,170};
    constexpr MapSize map{30,17};
    expect(minimapCell(mini,map,{1050,685},{1,1}) == Cell{15,8}, "Minimap center");
    expect(minimapCell(mini,map,{600,400},{1.5,1.5}) == Cell{0,0}, "Minimap DPI");
    expect(minimapCell(mini,map,{1199,769},{1,1}) == Cell{29,16}, "Minimap last cell");
    expect(!minimapCell(mini,map,{1200,685},{1,1}) &&
           !minimapCell(mini,map,{1050,770},{1,1}), "Minimap edges");
}

void zoom() {
    View v{{80,40,960,544}, {40,30}, {3.25,2.5}, 32};
    constexpr Point cursor{240,136};
    for (int i = 0; i < 10; ++i) {
        auto large = zoomAt(v,cursor,64);
        expect(large && close(large->origin,{5.75,4}), "Zoom origin");
        auto anchor = windowToWorld(*large,cursor);
        expect(anchor && close(*anchor,{8.25,5.5}), "Zoom changed the world anchor");
        auto small = zoomAt(*large,cursor,32);
        expect(small && close(small->origin,{3.25,2.5}), "Zoom drift");
        v = *small;
    }
    v.origin = {0,0};
    v.pixelsPerCell = 64;
    auto edge = zoomAt(v,cursor,32);
    expect(edge && close(edge->origin,{0,0}), "Map constraint overrides anchor");
    v.dpi = {1.5,1.5};
    v.origin = {4.125,3.75};
    auto fractional = zoomAt(v,cursor,83.75);
    expect(fractional.has_value(), "Non-integer zoom");
    auto before = windowToWorld(v,cursor);
    auto after = windowToWorld(*fractional,cursor);
    expect(before && after && close(*before,*after), "Scaled cursor drift");
}

void invalidInput() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    View v{{0,0,100,100}, {30,17}, {0,0}, 32};
    expect(!pick(v,{nan,0}) && !zoomAt(v,{0,0},0) && !zoomAt(v,{0,0},nan), "Invalid zoom or input");
    expect(!minimapCell(v.content,{0,1},{0,0},v.dpi), "Invalid minimap dimensions");
    v.dpi.y = -1;
    expect(!constrain(v), "Invalid DPI");
    v.dpi.y = 1;
    v.content.width = 0;
    expect(!constrain(v), "Minimized window");
    v.content.width = 100;
    v.pixelsPerCell = std::numeric_limits<double>::infinity();
    expect(!constrain(v), "Infinite pixel scale");
    v.pixelsPerCell = 32;
    v.origin.x = nan;
    expect(!constrain(v), "Invalid camera origin");
}
} // namespace

int main() {
    bounds();
    dpiAndMinimap();
    zoom();
    invalidInput();
    std::cout << "T02.1 viewport checks passed\n";
}
