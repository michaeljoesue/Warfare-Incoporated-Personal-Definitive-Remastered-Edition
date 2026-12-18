#pragma once
#include <cstdint>
#include <vector>
#include <string>

namespace wi::atlas {
// Integer map pixels. A cell is 32 x 32. These are simulation coordinates,
// independent of output resolution, camera scale and the sampling rate.
struct Point {
    int x=0,y=0;
    bool operator==(const Point&) const=default;
};
inline Point centre(int x,int y) { return {32*x+16,32*y+16}; }
inline int square(int a) { return a*a; }
inline int separation(Point a,Point b) { return square(a.x-b.x)+square(a.y-b.y); }
double length(Point,Point);

class Terrain {
    int w,h;
    std::vector<std::string> cells;
public:
    explicit Terrain(std::vector<std::string> rows);
    int width() const { return w; }
    int height() const { return h; }
    bool open(int x,int y) const {
        return x>=0 && x<w && y>=0 && y<h && cells[y][x]=='.';
    }
    bool edit(int x,int y,bool wall);
    bool clear(Point a,Point b,int radius=10) const;
    const auto& rows() const { return cells; }
};

struct Route {
    std::vector<Point> path;
    int expanded=0;
    bool found() const { return !path.empty(); }
};

// One immutable terrain snapshot. Exposed convex corners are connected
// lazily and the connections survive subsequent independent orders.
class Navigator {
    Terrain map;
    int margin;
    std::vector<Point> corners;
    // Signs towards the wall each corner goes round.
    std::vector<Point> walls;
    bool taut(int corner,Point other) const {
        const Point p=corners[corner],q=walls[corner];
        return (other.x-p.x)*q.x*((other.y-p.y)*q.y)<=0;
    }
    std::vector<std::vector<signed char>> links;
    std::vector<int> lattice;
    std::vector<unsigned char> exits;
    Route dense(Point,Point);
    bool glimpse(Point,Point) const;
    void tighten(std::vector<Point>& path) const;
public:
    explicit Navigator(Terrain map,int radius=10);
    Route plan(Point from,Point to);
};
}
