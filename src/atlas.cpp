#include "wi/atlas.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <queue>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace wi::atlas {
namespace { constexpr int stepX[]{1,0,-1,0,1,-1,-1,1},stepY[]{0,1,0,-1,1,1,-1,-1}; }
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

Navigator::Navigator(Terrain field,int r):map(std::move(field)),margin(r) {
    if (r<1 || r>15) throw std::invalid_argument("Invalid radius");
    const int w=map.width(),h=map.height();
    lattice.assign((w+1)*(h+1),-1);
    exits.resize(w*h);
    for (int y=0;y<h;++y) for (int x=0;x<w;++x) if (map.open(x,y)) for (int i=0;i<8;++i)
        if (map.open(x+stepX[i],y+stepY[i]) && (i<4 || (map.open(x+stepX[i],y) && map.open(x,y+stepY[i])))) exits[y*w+x]|=1<<i;
    for (int y=1;y<map.height();++y) for (int x=1;x<map.width();++x) {
        int count=0;
        Point p,q;
        for (int i:{-1,1}) for (int j:{-1,1})
            if (!map.open(x-(i<0),y-(j<0))) {
                ++count;
                p={32*x-i*(r+1),32*y-j*(r+1)}; q={i,j};
            }
        if (count==1) { lattice[y*(map.width()+1)+x]=int(corners.size()); corners.push_back(p); walls.push_back(q); }
    }
    if (corners.size()<=768) links.resize(corners.size());
}

namespace {
using Visit=std::tuple<double,double,int>;
using Frontier=std::priority_queue<Visit,std::vector<Visit>,std::greater<Visit>>;
}

// On highly fragmented terrain bound the graph by the tile count instead of
// building a quadratic list of visible pairs. Pull each chain tight afterwards.
Route Navigator::dense(Point from,Point to) {
    Route out;
    const int w=map.width(),h=map.height(),n=w*h;
    const auto point=[w](int k){return centre(k%w,k/w);};
    const int s=from.y/32*w+from.x/32,t=to.y/32*w+to.x/32;
    const int near[]{1,w,-1,-w,1+w,w-1,-1-w,1-w};
    // Scratch space only. Nothing in it outlives the call.
    struct Open { float g; int k; };
    static thread_local std::vector<int> parent;
    static thread_local std::vector<float> best;
    static thread_local std::vector<std::vector<Open>> ring;
    parent.assign(n,-1); best.assign(n,std::numeric_limits<float>::infinity());
    // The grid distance never overestimates, so estimates only grow, by at
    // most two diagonals a step. A short ring of buckets replaces a heap.
    constexpr int buckets=64;
    constexpr float straight=32,slant=45.2548340f,width=2;
    ring.resize(buckets);
    for (auto& r:ring) r.clear();
    const int tx=t%w,ty=t/w;
    auto ahead=[&](int x,int y) {
        x=std::abs(x-tx); y=std::abs(y-ty);
        return straight*float(std::max(x,y))+(slant-straight)*float(std::min(x,y));
    };
    const float base=ahead(s%w,s/w);
    int left=1;
    ring[0].push_back({0,s}); best[s]=0;
    for (int slot=0;left;++slot) {
        auto& now=ring[slot%buckets];
        for (std::size_t i=0;i<now.size();++i,--left) {
            const auto [g,k]=now[i];
            if (best[k]<g) continue;
            ++out.expanded;
            const int x=k%w,y=k/w;
            for (int set=exits[k];set;set&=set-1) {
                const int side=std::countr_zero(unsigned(set)),v=k+near[side];
                const float d=g+(side>3?slant:straight);
                if (d>=best[v]) continue;
                best[v]=d; parent[v]=k;
                ring[std::max(slot,int((d+ahead(x+stepX[side],y+stepY[side])-base)/width))%buckets].push_back({d,v}); ++left;
            }
        }
        now.clear();
        if (best[t]<std::numeric_limits<float>::infinity() && best[t]-base<float(slot+1)*width) break;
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
    tighten(out.path);
    return out;
}

// Slide every turn onto the best corner close to it.
void Navigator::tighten(std::vector<Point>& path) const {
    const int w=map.width(),h=map.height();
    for (int pass=0;pass<3;++pass) {
        bool better=false;
        for (std::size_t i=1;i+1<path.size();++i) {
            const Point a=path[i-1],b=path[i+1],p=path[i];
            Point pick=p;
            double least=length(a,p)+length(p,b)-1e-6;
            const int x=(p.x+16)/32,y=(p.y+16)/32;
            for (int v=std::max(0,y-2);v<=std::min(h,y+2);++v) for (int u=std::max(0,x-2);u<=std::min(w,x+2);++u) {
                const int c=lattice[v*(w+1)+u];
                if (c<0) continue;
                const double d=length(a,corners[c])+length(corners[c],b);
                if (d<least && map.clear(a,corners[c],margin) && map.clear(corners[c],b,margin)) { least=d; pick=corners[c]; }
            }
            if (pick!=p) { path[i]=pick; better=true; }
        }
        for (std::size_t i=1;i+1<path.size();)
            if (map.clear(path[i-1],path[i+1],margin)) { path.erase(path.begin()+i); better=true; } else ++i;
        if (!better) break;
    }
}

// Most blocked pairs already have a wall at one of a few points between them.
bool Navigator::glimpse(Point a,Point b) const {
    const int dx=b.x-a.x,dy=b.y-a.y,w=map.width();
    for (int i:{8,4,12,2,6,10,14}) if (!exits[((a.y+dy*i/16)>>5)*w+((a.x+dx*i/16)>>5)]) return false;
    return true;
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
    std::vector<double> ahead(n),best(n+1,std::numeric_limits<double>::infinity());
    std::vector<int> active,parent(n+1,-1);
    active.reserve(n+4);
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
        if (taut(i,from) && glimpse(from,corners[i]) && map.clear(from,corners[i],margin)) relax(-1,i,start);
    }
    const int count=int(active.size());
    active.resize((count+3)&~3);
    std::vector<int> sift(active.size()+1),keep(active.size());
    std::vector<float> px(count),py(count),qx(count),qy(count),rest(count);
    for (int i=0;i<count;++i) {
        const Point p=corners[active[i]],q=walls[active[i]];
        rest[i]=float(ahead[active[i]]);
        px[i]=float(p.x); py[i]=float(p.y); qx[i]=float(q.x); qy[i]=float(q.y);
    }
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
        // unmeasured. Most are. Only signs matter here, so four at a time in
        // single precision will do, with slack where a product may round.
        const float ax=float(at.x),ay=float(at.y),sx=float(wall.x),sy=float(wall.y);
        const float way=float((side>0)-(side<0)),mx=float(ix)*way,my=float(iy)*way;
        const float room=float(limit-g)+.25f;
        for (int i=0;i<count;++i) {
            const float dx=px[i]-ax,dy=py[i]-ay;
            keep[i]=int(dx*sx*(dy*sy)<=0) & int(dx*qx[i]*(dy*qy[i])<=0) & int(mx*dy-my*dx>=-16) &
                int(room-rest[i]>=0) & int(dx*dx+dy*dy<=(room-rest[i])*(room-rest[i]));
        }
        int some=0;
        for (int i=0;i<count;i+=4) {
            std::uint64_t any[2];
            std::memcpy(any,keep.data()+i,sizeof any);
            if (!(any[0]|any[1])) continue;
            for (int j=i;j<i+4;++j) { sift[some]=active[j]; some+=keep[j]; }
        }
        for (int i=0;i<some;++i) {
            const int v=sift[i];
            if (best[v]<=g || row[v]<0) continue;
            double d=g+length(corners[u],corners[v]);
            if (d>=best[v] || d+ahead[v]>limit) continue;
            if (row[v]==0) {
                if (!links[v].empty() && links[v][u]) row[v]=links[v][u];
                else row[v]=glimpse(corners[u],corners[v]) && map.clear(corners[u],corners[v],margin)?1:-1;
            }
            if (row[v]>0) relax(u,v,d);
        }
    }
    fallback.expanded=out.expanded;
    return fallback;
}
}
