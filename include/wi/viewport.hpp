#pragma once

#include "wi/cell.hpp"

#include <optional>

namespace wi::viewport {
struct Point { double x, y; };
struct MapSize { int width, height; };
struct Rect { double left, top, width, height; };

// Rectangles are in output pixels, excluding HUD and outer bars.
// Window input is logical; dpi converts each axis to output pixels.
struct View {
    Rect content;
    MapSize map;
    Point origin;        // Top left in fractional cells, before centering/clamping.
    double pixelsPerCell;
    Point dpi{1.0, 1.0};
};

// All transforms use the same constrained origin. Small maps center on each axis.
std::optional<View> constrain(View view);
// World positions use cells. Window and map bounds are half open.
std::optional<Point> windowToWorld(View view, Point window);
std::optional<Point> worldToWindow(View view, Point world);
std::optional<Cell> pick(View view, Point window);
// Preserve the exact world point under the pointer unless a map edge intervenes.
std::optional<View> zoomAt(View view, Point window, double newPixelsPerCell);
// The minimap shows the entire map and has its own content rectangle.
std::optional<Cell> minimapCell(Rect content, MapSize map, Point window, Point dpi);
} // namespace wi::viewport
