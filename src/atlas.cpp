#include "wi/atlas.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <stdexcept>
#include <tuple>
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
    const int first=(a.x-r)/32,last=(b.x+r-1)/32;
    for (int k=first;k<=last;++k) {
        int l=std::max(0,k*32-r-a.x);
        int u=std::min(span,k*32+32+r-a.x);
        int lo=l*slope,hi=u*slope;
        if (lo>hi) std::swap(lo,hi);
        int j=((a.y-r)*span+lo)/(32*span);
        int end=((a.y+r)*span+hi-1)/(32*span);
        for (;j<=end;++j) if ((flip?cells[k][j]:cells[j][k])!='.') return false;
    }
    return true;
}

Navigator::Navigator(Terrain field,int r):map(std::move(field)),margin(r) {
    if (r<1 || r>15) throw std::invalid_argument("Invalid radius");
    for (int y=1;y<map.height();++y) for (int x=1;x<map.width();++x) {
        int count=0;
        Point p,q;
        for (int i:{-1,1}) for (int j:{-1,1})
            if (!map.open(x-(i<0),y-(j<0))) {
                ++count;
                p={32*x-i*(r+1),32*y-j*(r+1)}; q={i,j};
            }
        if (count==1) { corners.push_back(p); walls.push_back(q); }
    }
    if (corners.size()<=768) links.resize(corners.size());
}

namespace {
using Visit=std::tuple<double,double,int>;
using Frontier=std::priority_queue<Visit,std::vector<Visit>,std::greater<Visit>>;
}

// On highly fragmented terrain bound the graph by the tile count instead of
// building a quadratic list of visible pairs. Pull each chain tight afterwards.
Route Navigator::dense(Point from,Point to) const {
    Route out;
    const int w=map.width(),n=w*map.height();
    const auto point=[w](int k){return centre(k%w,k/w);};
    const int s=from.y/32*w+from.x/32,t=to.y/32*w+to.x/32;
    std::vector<int> parent(n,-1);
    std::vector<double> best(n,std::numeric_limits<double>::infinity());
    Frontier queue;
    queue.emplace(0,0,s); best[s]=0;
    while (!queue.empty()) {
        const auto [cost,g,k]=queue.top(); queue.pop();
        if (best[k]<g) continue;
        ++out.expanded;
        if (k==t) break;
        for (int i=-1;i<=1;++i) for (int j=-1;j<=1;++j) {
            const int x=k%w,y=k/w;
            if ((!i && !j) || !map.open(x+i,y+j) || !map.open(x+i,y) || !map.open(x,y+j)) continue;
            int b=k+j*w+i;
            const double d=g+length(point(k),point(b));
            if (d<best[b]) {
                best[b]=d; parent[b]=k;
                queue.emplace(d+length(point(b),point(t)),d,b);
            }
        }
    }
    if (s!=t && parent[t]<0) return out;
    std::vector<Point> chain{to};
    for (int i=t;i>=0;i=parent[i]) chain.push_back(point(i));
    out.path.push_back(from);
    int j=int(chain.size())-1;
    while (j>=0) {
        while (j>0 && map.clear(out.path.back(),chain[j-1],margin)) --j;
        if (!map.clear(out.path.back(),chain[j],margin)) return {{},out.expanded};
        if (chain[j]!=out.path.back()) out.path.push_back(chain[j]);
        --j;
    }
    return out;
}

Route Navigator::plan(Point from,Point to) {
    if (!map.clear(from,from,margin) || !map.clear(to,to,margin)) return {};
    if (from==to) return {{from},0};
    if (map.clear(from,to,margin)) return {{from,to},0};
    if (corners.size()>768) return dense(from,to);
    int n=int(corners.size());
    // An actual feasible path is an upper bound. Exclude every vertex
    // outside the ellipse that could contain a shorter path. A failing
    // estimate never eliminates candidates.
    Route fallback;
    double limit=std::numeric_limits<double>::infinity();
    if (n>=96) {
        fallback=dense(from,to);
        if (fallback.found()) {
            limit=1e-7;
            for (std::size_t i=1;i<fallback.path.size();++i)
                limit+=length(fallback.path[i-1],fallback.path[i]);
        }
    }
    std::vector<double> ahead(n);
    std::vector<int> active;
    std::vector<double> best(n+1,std::numeric_limits<double>::infinity());
    std::vector<int> parent(n+1,-1);
    Frontier queue;
    auto relax=[&](int u,int v,double d) {
        if (d>=best[v]) return;
        parent[v]=u; best[v]=d;
        queue.emplace(d+(v==n?0:ahead[v]),d,v);
    };
    for (int i=0;i<n;++i) {
        double start=length(from,corners[i]);
        ahead[i]=length(corners[i],to);
        if (start+ahead[i]>limit) continue;
        active.push_back(i);
        if (taut(i,from) && map.clear(from,corners[i],margin)) relax(-1,i,start);
    }
    std::vector<int> sift(active.size()+1);
    Route out;
    out.expanded=fallback.expanded;
    while (!queue.empty()) {
        const auto [f,g,u]=queue.top(); queue.pop();
        if (best[u]<g) continue;
        ++out.expanded;
        if (u==n) {
            out.path.push_back(to);
            for (int i=parent[u];i>=0;i=parent[i]) if (out.path.back()!=corners[i]) out.path.push_back(corners[i]);
            if (out.path.back()!=from) out.path.push_back(from);
            std::reverse(out.path.begin(),out.path.end());
            return out;
        }
        if (taut(u,to) && map.clear(corners[u],to,margin)) {
            relax(u,n,g+length(corners[u],to));
            continue;
        }
        // Leaving a corner the route must also turn towards its wall.
        const Point at=corners[u],wall=walls[u],before=parent[u]<0?from:corners[parent[u]];
        const int ix=at.x-before.x,iy=at.y-before.y,side=ix*wall.y-iy*wall.x;
        auto& row=links[u];
        if (row.empty()) row.resize(n);
        // A shortest path only bends round a wall it touches. Any pair that
        // would cut across a corner, or turn away from one, can be skipped
        // unmeasured. Most are, so sift them without branching.
        int some=0,open=0;
        for (const int v:active) {
            const Point p=corners[v],q=walls[v];
            const int dx=p.x-at.x,dy=p.y-at.y;
            const int turn=ix*dy-iy*dx;
            sift[some]=v;
            some+=(best[v]>g) & (row[v]>=0) & (dx*wall.x*(dy*wall.y)<=0) & (dx*q.x*(dy*q.y)<=0) &
                !((side>0) & (turn<0)) & !((side<0) & (turn>0));
            active[open]=v;
            open+=v!=u;
        }
        active.resize(open);
        for (int i=0;i<some;++i) {
            const int v=sift[i];
            double d=g+length(corners[u],corners[v]);
            if (d>=best[v] || d+ahead[v]>limit) continue;
            if (row[v]==0) {
                if (!links[v].empty() && links[v][u]) row[v]=links[v][u];
                else row[v]=map.clear(corners[u],corners[v],margin)?1:-1;
            }
            if (row[v]>0) relax(u,v,d);
        }
    }
    fallback.expanded=out.expanded;
    return fallback;
}
}
