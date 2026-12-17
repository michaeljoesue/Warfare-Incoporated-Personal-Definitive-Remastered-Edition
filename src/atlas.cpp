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
    const int dx=b.x-a.x,dy=b.y-a.y;
    const int extent=(16+r)*(std::abs(dx)+std::abs(dy));
    // Every crossed tile lies within one neighbour of a sample (8+1+15 < 32).
    // Samples only cull candidates. Test the entire segment against each
    // inflated obstacle using both box axes and the normal of the segment.
    const int n=std::max(std::abs(dx),std::abs(dy))/16+1;
    int lastX=-3,lastY=-3;
    for (int i=0;i<=n;++i) {
        const int x=(a.x+dx*i/n)/32,y=(a.y+dy*i/n)/32;
        if (x==lastX && y==lastY) continue;
        for (int j=std::max(0,y-1);j<=std::min(y+1,h-1);++j)
            for (int k=std::max(0,x-1);k<=std::min(x+1,w-1);++k) {
                if ((std::abs(k-lastX)<=1 && std::abs(j-lastY)<=1) || open(k,j)) continue;
                const auto p=centre(k,j);
                if (std::max(a.x,b.x)<=p.x-16-r || std::min(a.x,b.x)>=p.x+16+r ||
                    std::max(a.y,b.y)<=p.y-16-r || std::min(a.y,b.y)>=p.y+16+r) continue;
                if (!extent || std::abs((p.x-a.x)*dy-(p.y-a.y)*dx)<extent) return false;
            }
        lastX=x; lastY=y;
    }
    return true;
}

Navigator::Navigator(Terrain field,int r):map(std::move(field)),margin(r) {
    if (r<1 || r>15) throw std::invalid_argument("Invalid radius");
    for (int y=1;y<map.height();++y) for (int x=1;x<map.width();++x) {
        int count=0;
        Point p;
        for (int i:{-1,1}) for (int j:{-1,1})
            if (!map.open(x-(i<0),y-(j<0))) {
                ++count;
                p={32*x-i*(r+1),32*y-j*(r+1)};
            }
        if (count==1) corners.push_back(p);
    }
    links.resize(corners.size());
    ready.resize(corners.size());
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
    std::vector<double> best(n+1,std::numeric_limits<double>::infinity());
    std::vector<int> parent(n+1,-1);
    Frontier queue;
    auto relax=[&](int u,int v,double d) {
        if (d>=best[v]) return;
        parent[v]=u; best[v]=d;
        queue.emplace(d+(v==n?0:length(corners[v],to)),d,v);
    };
    for (int i=0;i<n;++i)
        if (map.clear(from,corners[i],margin)) relax(-1,i,length(from,corners[i]));
    Route out;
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
        if (map.clear(corners[u],to,margin)) {
            relax(u,n,g+length(corners[u],to));
            continue;
        }
        if (!ready[u]) {
            for (int v=0;v<n;++v)
                if (u!=v && map.clear(corners[u],corners[v],margin)) links[u].push_back(v);
            ready[u]=true;
        }
        for (int v:links[u]) relax(u,v,g+length(corners[u],corners[v]));
    }
    return out;
}
}
