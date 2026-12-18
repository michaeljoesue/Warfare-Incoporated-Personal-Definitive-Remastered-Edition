#include "wi/atlas.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace wi::atlas {
double length(Point a,Point b) { return std::sqrt(double(separation(a,b))); }
Terrain::Terrain(std::vector<std::string> rows):
    w(rows.empty()?0:int(rows.front().size())),h(int(rows.size())),cells(std::move(rows)) {
    if (w<1 || h<1 || w>256 || h>256) throw std::invalid_argument("Terrain size");
    for (const auto& row:cells)
        if (int(row.size())!=w || row.find_first_not_of(".#")!=std::string::npos)
            throw std::invalid_argument("Terrain row");
}
bool Terrain::edit(int x,int y,bool wall) {
    if (x<0 || x>=w || y<0 || y>=h || open(x,y)!=wall) return false;
    cells[y][x]=wall?'#':'.';
    return true;
}

bool Terrain::clear(Point a,Point b,int r) const {
    if (r<1 || r>15 || std::min(a.x,b.x)<r || std::min(a.y,b.y)<r ||
        std::max(a.x,b.x)>32*w-r || std::max(a.y,b.y)>32*h-r) return false;
    // Select the major axis so each strip crosses only a few cells.
    // Clip the segment to each column expanded by r. Project the clipped
    // interval on the other axis using integer numerators. Both ends
    // exclude tangency, just like the independent swept-box test.
    const bool flip=std::abs(a.y-b.y)>std::abs(a.x-b.x);
    if (flip) { std::swap(a.x,a.y); std::swap(b.x,b.y); }
    if (a.x>b.x) std::swap(a,b);
    const int span=std::max(1,b.x-a.x),slope=b.y-a.y;
    // Quotients are whole or at least 1/(32*span) short of it, and span is
    // below 8192, so a multiplication rounds down like a division would.
    const double unit=1./(32*span);
    const int first=(a.x-r)/32,last=(b.x+r-1)/32;
    for (int k=first;k<=last;++k) {
        int l=std::max(0,k*32-r-a.x);
        int u=std::min(span,k*32+32+r-a.x);
        int lo=l*slope,hi=u*slope;
        if (lo>hi) std::swap(lo,hi);
        int j=int(((a.y-r)*span+lo)*unit+1e-7);
        const int end=int(((a.y+r)*span+hi-1)*unit+1e-7);
        for (;j<=end;++j) if ((flip?cells[k][j]:cells[j][k])!='.') return false;
    }
    return true;
}
}
