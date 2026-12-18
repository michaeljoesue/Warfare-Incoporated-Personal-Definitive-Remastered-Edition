#include "terrain.hpp"
#include "wi/basin.hpp"
#include <algorithm>
#include <array>
#include <map>
#include <string>

namespace wi::basin::ui {
namespace {
constexpr int edge=24;
enum Mask : Uint8 { skip,open,blocked };
using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
struct Stamp {
    Surface image{nullptr,SDL_DestroySurface};
    int w=0,h=0,solids=0;
    std::vector<Mask> mask;
    std::vector<Uint32> colors;
    bool fits(int i,Mask kind) const { return i>=0 && i<w*h && mask[i]==kind; }
};

// Read just the two supplied HTMDOC v1 template collections. No object
// activation, external references, image search or unbounded allocations.
struct Invalid {};
void expect(bool ok) { if (!ok) throw Invalid{}; }
struct Reader {
    std::string_view data;
    std::string_view take(size_t n) {
        expect(n<=data.size());
        auto result=data.substr(0,n);
        data.remove_prefix(n);
        return result;
    }
    Uint8 byte() { return Uint8(take(1)[0]); }
    Uint32 number() {
        const auto s=take(4);
        return Uint32(Uint8(s[0])) | (Uint32(Uint8(s[1]))<<8) |
               (Uint32(Uint8(s[2]))<<16) | (Uint32(Uint8(s[3]))<<24);
    }
    std::string_view name() {
        const int n=byte();
        expect(n>0 && n<128);
        return take(n);
    }
    void field(std::string_view text,int tag) { expect(name()==text && byte()==tag); }
    int dimension() {
        const auto n=number();
        expect(n>0 && n<=8);
        return int(n);
    }
    void bitmap(Stamp& t) {
        const auto png=take(number());
        auto pixels=[&](int n) {
            return png[n] || png[n+1]?0:int(Uint8(png[n+2]))*256+Uint8(png[n+3]);
        };
        expect(png.size()>=33 && png.size()<=262144 && png.starts_with("\x89PNG\r\n\x1a\n") &&
               png.substr(12,4)=="IHDR" && pixels(16)==edge*t.w &&
               pixels(20)==edge*t.h);
        auto* stream=SDL_IOFromConstMem(png.data(),png.size());
        expect(stream!=nullptr);
        t.image.reset(SDL_LoadPNG_IO(stream,true));
        auto* image=t.image.get();
        expect(image && image->w==edge*t.w && image->h==edge*t.h &&
               SDL_SetSurfaceBlendMode(image,SDL_BLENDMODE_NONE));
        for (int i=0;i<t.w*t.h;++i) {
            Uint32 red=0,green=0,blue=0;
            for (int y=3;y<edge;y+=6) for (int x=3;x<edge;x+=6) {
                Uint8 r,g,b,a;
                expect(SDL_ReadSurfacePixel(image,i%t.w*edge+x,i/t.w*edge+y,&r,&g,&b,&a));
                red+=r; green+=g; blue+=b;
            }
            t.colors.push_back((red/16<<16)|(green/16<<8)|blue/16);
        }
    }
    void stamp(Stamp& t) {
        field("OccupancyMap",17);
        expect(name()=="System.Boolean" && number()==2);
        t.h=dimension(); t.w=dimension();
        for (int i=0;i<t.h*t.w;++i) {
            expect(byte()==2);
            const int used=byte();
            expect(used<=1);
            t.mask.push_back(used?open:skip);
        }
        field("TerrainMap",17);
        expect(name()=="m.TerrainTypes" && number()==2 && dimension()==t.h && dimension()==t.w);
        for (auto& kind:t.mask) {
            expect(byte()==16 && name()=="m.TerrainTypes");
            const auto value=number();
            expect(value<=1 && number()==0);
            if (kind!=skip && value) { kind=blocked; ++t.solids; }
        }
        field("Bitmap",22);
        bitmap(t);
        field("TerrainColors",0);
    }
};
}

struct Terrain::Pack {
    std::map<std::string,Stamp> library;
    std::vector<const Stamp*> ridges;
    const Stamp *base=nullptr,*road=nullptr,*diagonal=nullptr,*single=nullptr;
    std::vector<int> walls;
    std::array<Uint32,tiles> mini{};
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> texture{nullptr,SDL_DestroyTexture};
    void read(Reader in) {
        expect(in.take(10)=="HTMDOC\r\n\x1a\x01" && in.number()==1);
        expect(in.byte()==20 && in.name()=="m.TemplateDoc" && in.number()==4);
        in.field("Cookie",8);
        const auto cookie=in.number();
        expect(cookie==5004 || cookie==5005);
        in.field("TileTemplates",18);
        const auto total=in.number();
        expect(total>0 && total<=128);
        for (Uint32 i=0;i<total;++i) {
            expect(in.byte()==20 && in.name()=="m.Template" && in.number()==5);
            in.field("Name",15);
            const std::string key(in.name());
            auto [it,inserted]=library.try_emplace(key);
            expect(inserted);
            auto& stamp=it->second;
            in.stamp(stamp);
            if (stamp.solids>1 && (key.starts_with("cliff") || key.starts_with("Cliff") ||
                key.starts_with("rock") || key.starts_with("pond")))
                ridges.push_back(&stamp);
        }
        in.field("NameBackground",15);
        auto lookup=[&](const std::string& name) -> const Stamp* {
            const auto it=library.find(name);
            return it==library.end()?nullptr:&it->second;
        };
        base=lookup(std::string(in.name()));
        expect(base && std::all_of(base->mask.begin(),base->mask.end(),[](Mask m){return m==open;}));
        in.field("TileSize",24);
        expect(in.number()==edge && in.number()==edge && in.data.empty());
        road=lookup("roadeastwest");
        diagonal=lookup(cookie==5004?"road04":"road12");
        single=lookup(cookie==5004?"cliff14":"pond01");
        expect(single && single->w==1 && single->h==1 && single->fits(0,blocked));
        std::stable_sort(ridges.begin(),ridges.end(),[](auto a,auto b){return a->solids>b->solids;});
    }
    bool compose(SDL_Renderer* renderer,const std::vector<int>& rock) {
        // Lay out complete masks on the existing obstacle grid. Holes in a
        // template leave the previous cell alone. Never paint a blocked tile
        // onto a passable cell (including a mine, building site or road).
        struct Pick { const Stamp* stamp=nullptr; int index=0; };
        std::array<Pick,tiles> plan{};
        for (const auto* t:ridges) {
            for (int y=0;y<=height-t->h;++y) for (int x=0;x<=width-t->w;++x) {
                const int p=y*width+x;
                auto at=[&](int i){return p+(i/t->w)*width+i%t->w;};
                bool fits=true;
                for (int i=0;i<t->h*t->w;++i) if (t->mask[i]!=skip) {
                    const int q=at(i);
                    if (plan[q].stamp || (rock[q]!=0)!=(t->mask[i]==blocked) ||
                        (!rock[q] && onRoad(col(q),row(q)))) { fits=false; break; }
                }
                if (fits) for (int i=0;i<t->h*t->w;++i)
                    if (t->mask[i]!=skip) plan[at(i)]={t,i};
            }
        }
        Surface sheet(SDL_CreateSurface(width*edge,height*edge,SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
        if (!sheet) return false;
        for (int p=0;p<tiles;++p) {
            const int x=col(p),y=row(p);
            auto [t,index]=plan[p];
            if (!t && rock[p]) t=single;
            if (!t && onRoad(x,y)) {
                if (y==11 || y==52) {
                    t=road;
                    if (t) index=x%t->w;
                } else if (diagonal && diagonal->w==diagonal->h && diagonal->w>1) {
                    t=diagonal;
                    const int start=std::min(x,y)%(t->w-1);
                    index=(start+std::max(0,y-x))*t->w+start+std::max(0,x-y);
                }
                if (t && !t->fits(index,open)) t=nullptr;
            }
            if (!t) { t=base; index=(y%t->h)*t->w+x%t->w; }
            if (!t->fits(index,rock[p]?blocked:open)) return false;
            SDL_Rect src{index%t->w*edge,index/t->w*edge,edge,edge};
            SDL_Rect dst{x*edge,y*edge,edge,edge};
            if (!SDL_BlitSurface(t->image.get(),&src,sheet.get(),&dst)) return false;
            mini[p]=t->colors[index];
        }
        texture.reset(SDL_CreateTextureFromSurface(renderer,sheet.get()));
        if (!texture || !SDL_SetTextureScaleMode(texture.get(),SDL_SCALEMODE_LINEAR) ||
            !SDL_SetTextureColorMod(texture.get(),205,205,205)) return false;
        walls=rock;
        return true;
    }
    static bool onRoad(int x,int y) {
        return y==11 || y==52 || (y>11 && y<52 && std::abs(x-y)<=1);
    }
};

bool Terrain::load(std::string_view bytes) {
    pack.reset();
    if (bytes.empty() || bytes.size()>8*1024*1024) return false;
    auto next=std::make_shared<Pack>();
    try { next->read({bytes}); }
    catch (const Invalid&) { return false; }
    pack=std::move(next);
    return true;
}
int Terrain::templates() const { return pack?int(pack->library.size()):0; }
bool Terrain::draw(SDL_Renderer* r,const std::vector<int>& rock,const SDL_FRect& bounds) const {
    if (!pack || rock.size()!=tiles) return false;
    if (!pack->texture || pack->walls!=rock) {
        pack->walls.clear();
        if (!pack->compose(r,rock)) return false;
    }
    return SDL_RenderTexture(r,pack->texture.get(),nullptr,&bounds);
}
Uint32 Terrain::color(int p) const {
    return pack && !pack->walls.empty() && valid(p)?pack->mini[p]:0;
}
}
