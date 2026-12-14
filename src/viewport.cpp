#include "wi/viewport.hpp"

#include <algorithm>
#include <cmath>

namespace wi::viewport {
namespace {
bool positive(double v) { return std::isfinite(v) && v > 0; }
bool finite(Point p) { return std::isfinite(p.x) && std::isfinite(p.y); }

bool valid(Rect r, MapSize map, Point dpi) {
    return std::isfinite(r.left) && std::isfinite(r.top) &&
           positive(r.width) && positive(r.height) &&
           map.width > 0 && map.height > 0 && positive(dpi.x) && positive(dpi.y);
}

bool inside(Point p, double width, double height) {
    return p.x >= 0 && p.x < width && p.y >= 0 && p.y < height;
}

Point offset(Rect r, Point window, Point dpi) {
    return {window.x * dpi.x - r.left, window.y * dpi.y - r.top};
}

double constrainAxis(double origin, double span) {
    return span < 0 ? span * 0.5 : std::clamp(origin, 0.0, span);
}

Cell cellAt(Point p) {
    return {static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.y))};
}
} // namespace

std::optional<View> constrain(View view) {
    const auto& r = view.content;
    if (!valid(r, view.map, view.dpi) || !positive(view.pixelsPerCell) ||
        !finite(view.origin)) return {};
    const double w = r.width / view.pixelsPerCell;
    const double h = r.height / view.pixelsPerCell;
    if (!positive(w) || !positive(h)) return {};
    view.origin = {constrainAxis(view.origin.x, view.map.width - w),
                   constrainAxis(view.origin.y, view.map.height - h)};
    return view;
}

std::optional<Point> windowToWorld(View view, Point window) {
    const auto v = constrain(view);
    if (!v) return {};
    const Point d = offset(v->content, window, v->dpi);
    if (!inside(d, v->content.width, v->content.height)) return {};
    const Point world{v->origin.x + d.x / v->pixelsPerCell,
                      v->origin.y + d.y / v->pixelsPerCell};
    if (!inside(world, v->map.width, v->map.height)) return {};
    return world;
}

std::optional<Point> worldToWindow(View view, Point world) {
    const auto v = constrain(view);
    if (!v || !inside(world, v->map.width, v->map.height)) return {};
    const Point d{(world.x - v->origin.x) * v->pixelsPerCell,
                  (world.y - v->origin.y) * v->pixelsPerCell};
    if (!inside(d, v->content.width, v->content.height)) return {};
    const Point p{(v->content.left + d.x) / v->dpi.x,
                  (v->content.top + d.y) / v->dpi.y};
    if (!finite(p)) return {};
    return p;
}

std::optional<Cell> pick(View view, Point window) {
    const auto world = windowToWorld(view, window);
    if (!world) return {};
    return cellAt(*world);
}

std::optional<View> zoomAt(View view, Point window, double newPixelsPerCell) {
    if (!positive(newPixelsPerCell)) return {};
    const auto anchor = windowToWorld(view, window);
    if (!anchor) return {};
    const Point d = offset(view.content, window, view.dpi);
    view.origin = {anchor->x - d.x / newPixelsPerCell,
                   anchor->y - d.y / newPixelsPerCell};
    view.pixelsPerCell = newPixelsPerCell;
    return constrain(view);
}

std::optional<Cell> minimapCell(Rect content, MapSize map, Point window, Point dpi) {
    if (!valid(content, map, dpi)) return {};
    const Point d = offset(content, window, dpi);
    if (!inside(d, content.width, content.height)) return {};
    const Point world{d.x / content.width * map.width, d.y / content.height * map.height};
    if (!inside(world, map.width, map.height)) return {};
    return cellAt(world);
}
} // namespace wi::viewport
