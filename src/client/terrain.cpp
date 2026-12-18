#include "terrain.hpp"
#include "wi/basin.hpp"
#include <algorithm>
#include <array>
#include <map>
#include <cmath>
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
        expect(t.image && t.image->w==edge*t.w && t.image->h==edge*t.h);
        t.image.reset(SDL_ConvertSurface(t.image.get(),SDL_PIXELFORMAT_ARGB8888));
        expect(t.image && SDL_SetSurfaceBlendMode(t.image.get(),SDL_BLENDMODE_NONE));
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
// The source images and the composed sheet use the same 32-bit layout.
Uint32& pixel(SDL_Surface* s,int x,int y) {
    return reinterpret_cast<Uint32*>(static_cast<Uint8*>(s->pixels)+s->pitch*y)[x];
}
Uint32 mix(Uint32 a,Uint32 b,int k) {
    const int j=256-k;
    auto ch=[&](int shift){return ((((a>>shift)&255)*j+((b>>shift)&255)*k)>>8)<<shift;};
    return 0xff000000u|ch(16)|ch(8)|ch(0);
}
bool wet(char c) { return c=='~' || c=='='; }
bool paved(char c) { return c=='+' || c=='='; }
struct Neighbours {
    char n,e,s,w;
    Neighbours(const World& world,int p):n(world.surface(offset(p,0,-1))),e(world.surface(offset(p,1,0))),
        s(world.surface(offset(p,0,1))),w(world.surface(offset(p,-1,0))) {}
};

// Follow the centre line around a corner. For branches use the centre of
// the native intersection and extend each connected arm to the tile edge.
void roadTile(SDL_Surface* dst,int x,int y,Neighbours near,const Stamp& road,const Stamp& crossing) {
    const bool l=paved(near.w),r=paved(near.e),u=paved(near.n),d=paved(near.s);
    const int arms=int(l)+r+u+d;
    auto* pattern=road.image.get();
    for (int j=0;j<edge;++j) for (int i=0;i<edge;++i) {
        const int a=x*edge+i,b=y*edge+j;
        auto& color=pixel(dst,a,b);
        const float dx=i-11.5f,dy=j-11.5f;
        const bool across=std::abs(dx)>=std::abs(dy);
        const bool connected=across?(dx<0?l:r):(dy<0?u:d);
        if (arms>=3 && (connected || std::max(std::abs(dx),std::abs(dy))<6)) {
            color=pixel(crossing.image.get(),edge+i,edge+j);
            continue;
        }
        int phase=(u || d)?b:a;
        float v=(u || d)?dx:dy;
        if (arms==2 && (l || r) && (u || d)) {
            const float bx=l?i+.5f:23.5f-i,by=u?j+.5f:23.5f-j;
            v=std::hypot(bx,by)-12;
            phase=int(std::atan2(by,bx)*12);
        } else if (arms<=1) {
            const float along=l?dx:r?-dx:u?dy:d?-dy:12;
            if (along>0) v=std::hypot(dx,dy);
        }
        if (std::abs(v)<12) {
            auto texel=pixel(pattern,phase%pattern->w,int(v+12));
            color=mix(color,texel,std::clamp(int((12-std::abs(v))*90),0,256));
        }
    }
}
void riverTile(SDL_Surface* dst,int x,int y,Neighbours near,const Stamp& source,bool sand,bool bridge,bool horizontal) {
    auto* pattern=source.image.get();
    for (int j=0;j<edge;++j) for (int i=0;i<edge;++i) {
        const int a=x*edge+i,b=y*edge+j;
        const int noise=((a*73+b*151)^(a*b*3))&15;
        auto bank=[](char c,int dist){return wet(c) || c==' '?edge:dist;};
        const int depth=std::min({bank(near.w,i),bank(near.n,j),bank(near.e,23-i),bank(near.s,23-j)});
        const int ripple=int(1.2*std::sin(.24*a+.5*std::sin(.34*b))+.9*std::cos(.37*b));
        const int shore=std::clamp(depth+ripple+noise/8,0,9);
        const auto water=sand?pixel(pattern,17+(a+2*ripple)%15,b%pattern->h):
            pixel(pattern,a%pattern->w,28+(b+ripple+12)%12);
        const auto rim=sand?pixel(pattern,7+shore,(a+b)%pattern->h):
            pixel(pattern,(a+b)%pattern->w,9+shore*2);
        auto& c=pixel(dst,a,b);
        c=mix(rim,water,std::clamp(64*(shore-4),0,256));
        if (shore>5) c=mix(c,0x15546a,45+noise*3);
        if (!bridge) continue;
        // Use a continuous deck across adjacent lanes. Rails are only
        // painted on the exposed edges, never down the middle of a span.
        const int along=horizontal?a:b,across=horizontal?j:i;
        const bool low=(horizontal?near.n:near.w)!='=',high=(horizontal?near.s:near.e)!='=';
        const int rail=std::min(low?across:24,high?23-across:24);
        if (rail<2) { c=mix(c,0x07151d,125); continue; }
        if (rail<5) {
            c=along%12<3?0xff372a21:rail==2?0xfff3d293:rail==3?0xffaa7447:0xff483832;
            continue;
        }
        c=mix(0x86583b,0xd4a875,55+noise*4+((along/4*47)%85));
        if (along%4==0) c=mix(c,0x241914,130);
        if (rail==5 || along%24==0) c=mix(c,0x2b2621,110);
    }
}
}

struct Terrain::Pack {
    std::map<std::string,Stamp> library;
    std::vector<const Stamp*> ridges;
    const Stamp *base=nullptr,*road=nullptr,*crossing=nullptr,*river=nullptr,*stone=nullptr,*single=nullptr;
    bool sand=false;
    std::vector<int> walls;
    std::string lastLand;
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
                key.starts_with("rock")))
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
        sand=cookie==5005;
        crossing=lookup("roadintersection");
        river=lookup(sand?"river04":"river09");
        stone=lookup(sand?"cliff06":"cliff24");
        if (crossing) expect(crossing->w==3 && crossing->h==3 && crossing->fits(4,open));
        if (river) expect(river->w>=2 && river->h>=(sand?2:3));
        single=lookup(cookie==5004?"cliff14":"pond01");
        expect(single && single->w==1 && single->h==1 && single->fits(0,blocked));
        std::stable_sort(ridges.begin(),ridges.end(),[](auto a,auto b){return a->solids>b->solids;});
    }
    bool compose(SDL_Renderer* renderer,const World& world) {
        const auto& rock=world.rock;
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
                    if (plan[q].stamp || world.surface(q)!=(t->mask[i]==blocked?'#':'.')) { fits=false; break; }
                }
                if (fits) for (int i=0;i<t->h*t->w;++i)
                    if (t->mask[i]!=skip) plan[at(i)]={t,i};
            }
        }
        Surface sheet(SDL_CreateSurface(width*edge,height*edge,SDL_PIXELFORMAT_ARGB8888),SDL_DestroySurface);
        if (!sheet) return false;
        for (int p=0;p<tiles;++p) {
            const int x=col(p),y=row(p);
            auto [t,index]=plan[p];
            const auto material=world.surface(p);
            if (!t && material=='#') t=single;
            if (!t) { t=base; index=(y%t->h)*t->w+x%t->w; }
            if (!t->fits(index,material=='#'?blocked:open)) return false;
            SDL_Rect src{index%t->w*edge,index/t->w*edge,edge,edge};
            SDL_Rect dst{x*edge,y*edge,edge,edge};
            if (!SDL_BlitSurface(t->image.get(),&src,sheet.get(),&dst)) return false;
            const Neighbours near(world,p);
            if (material=='+' && road && crossing) roadTile(sheet.get(),x,y,near,*road,*crossing);
            if (wet(material)) {
                if (!river) return false;
                riverTile(sheet.get(),x,y,near,*river,sand,material=='=',world.horizontalBridge(p));
            }
            if (material=='#' && stone) {
                // A common stone texture connects the cut edges of different
                // cliff stamps, without bleeding a single pixel onto a route.
                auto* cliff=stone->image.get();
                for (int j=0;j<edge;++j) for (int i=0;i<edge;++i) {
                    const int a=x*edge+i,b=y*edge+j;
                    auto& color=pixel(sheet.get(),a,b);
                    const int boundary=std::min({near.w=='#'?24:i,near.e=='#'?24:23-i,
                                                 near.n=='#'?24:j,near.s=='#'?24:23-j});
                    if (boundary<2) continue;
                    const int noise=(a*161+b*83+(a^b)*41)%23;
                    const int joint=std::min({i,j,23-i,23-j});
                    auto fill=pixel(cliff,cliff->w/4+a%(cliff->w/2),cliff->h/4+b%(cliff->h/2));
                    if (near.s!='#' && j>14) fill=mix(fill,0x271b1c,100);
                    color=mix(color,fill,std::min(230,(boundary-1)*36+noise)*
                        (t==single?100:joint<4?85-10*joint:40)/100);
                }
            }
            Uint32 red=0,green=0,blue=0;
            for (int j=3;j<edge;j+=6) for (int i=3;i<edge;i+=6) {
                const auto c=pixel(sheet.get(),x*edge+i,y*edge+j);
                red+=(c>>16)&255; green+=(c>>8)&255; blue+=c&255;
            }
            mini[p]=material=='~'?0x287b99:material=='='?0xe1be78:(red/16<<16)|(green/16<<8)|blue/16;
        }
        texture.reset(SDL_CreateTextureFromSurface(renderer,sheet.get()));
        if (!texture || !SDL_SetTextureScaleMode(texture.get(),SDL_SCALEMODE_LINEAR) ||
            !SDL_SetTextureColorMod(texture.get(),205,205,205)) return false;
        lastLand=world.land;
        walls=rock;
        return true;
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
bool Terrain::draw(SDL_Renderer* r,const World& world,const SDL_FRect& bounds) const {
    const auto& rock=world.rock;
    if (!pack || rock.size()!=tiles) return false;
    if (!pack->texture || pack->walls!=rock || pack->lastLand!=world.land) {
        pack->walls.clear();
        if (!pack->compose(r,world)) return false;
    }
    return SDL_RenderTexture(r,pack->texture.get(),nullptr,&bounds);
}
Uint32 Terrain::color(int p) const {
    return pack && !pack->walls.empty() && valid(p)?pack->mini[p]:0;
}
}
