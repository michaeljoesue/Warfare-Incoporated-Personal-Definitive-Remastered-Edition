#include "terrain.hpp"
#include <algorithm>
#include <cmath>

namespace wi::basin::ui {
namespace {
using Color=Uint32;
constexpr int edge=32,swatch=512;
struct Palette {
    Color low,high,worn,road,track,bank,shallow,deep,rock,cap,face;
};
constexpr Palette palettes[]{
    {0x466540,0x94a95a,0x98865a,0xb89a70,0x775d43,0xbcac76,0x64b4aa,0x176078,0x6a6458,0xb5ad8b,0x423d3b},
    {0x94b3c9,0xf0f5f6,0x8097b2,0xa2a9ad,0x626e7c,0xd2edf4,0x7fcadf,0x24588b,0x62788e,0xe5f2fb,0x35455b},
    {0xb16d3b,0xeac17c,0x99572f,0xad7444,0x744327,0xeac68a,0x57bdbb,0x1c697b,0x97502e,0xe79651,0x5f352d}
};
int clamp(int n) { return std::clamp(n,0,255); }
Color rgb(int r,int g,int b) { return 0xff000000u|(clamp(r)<<16)|(clamp(g)<<8)|clamp(b); }
Color blend(Color a,Color b,int amount) {
    const int n=clamp(amount);
    auto channel=[&](int shift) { return (int((a>>shift)&255)*(255-n)+int((b>>shift)&255)*n)/255; };
    return rgb(channel(16),channel(8),channel(0));
}
Color shade(Color c,int d) { return rgb(int(c>>16&255)+d,int(c>>8&255)+d,int(c&255)+d); }
Uint32 seed(int x,int y) {
    Uint32 a=Uint32(x)*0x9e3779b1u+Uint32(y)*0xa511e9b3u+0x875c18c5u;
    a^=a>>16; a*=0x7feb352du; a^=a>>15; a*=0x846ca68bu; return a^(a>>16);
}
// A periodic noise lattice gives a continuous surface across tile and
// viewport boundaries. Different scales break up the repeated fine detail.
float noise(int x,int y,int pitch) {
    const int n=swatch/pitch;
    auto at=[&](int i,int j){return float(seed((x/pitch+i)%n,(y/pitch+j)%n)>>24);};
    auto curve=[&](int t){const float a=float(t%pitch)/pitch; return a*a*(3-2*a);};
    const float u=curve(x),v=curve(y);
    return (at(0,0)*(1-u)+at(1,0)*u)*(1-v)+(at(0,1)*(1-u)+at(1,1)*u)*v;
}
// Temporary locally generated surfaces. New artwork can replace this
// sampler and the material passes below without changing .map semantics.
std::vector<Color> material(Biome biome) {
    const auto& p=palettes[int(biome)];
    std::vector<Color> pattern(swatch*swatch);
    for (int y=0;y<swatch;++y) for (int x=0;x<swatch;++x) {
        const Uint32 r=seed(x,y);
        const int grain=int(r%29)-14;
        const float broad=noise(x,y,128),mid=noise(x,y,32),fine=noise(x,y,8);
        const int f=int(broad*.53f+mid*.31f+fine*.16f);
        const float drift=std::sin((x*2+y*5)*.012271846f+mid*.009f);
        Color c;
        if (biome==Biome::grass) {
            const int blades=int(seed((x+y/3)%swatch,y/3)%23)-11;
            c=blend(p.low,p.high,f+int(fine-128)/4);
            c=blend(c,p.worn,(int(mid)-166)*2+grain);
            c=shade(c,grain/2+blades+(r%61==3?20:0));
        } else if (biome==Biome::snow) {
            const float sweep=std::sin((x+3*y)*.012271846f+broad*.013f);
            c=blend(p.low,p.high,65+f*2/3+int(sweep*28));
            c=blend(c,p.worn,(83-int(fine))*int(mid<94));
            c=shade(c,grain/4+int(4*drift)+(r%173==0?26:0));
        } else {
            const float ripple=std::sin((x*9+y*39)*.012271846f+drift*3+broad*.014f);
            c=blend(p.low,p.high,33+f*3/4+int(drift*36));
            c=shade(c,grain/3+int(ripple*(3+fine*.028f)));
        }
        pattern[y*swatch+x]=c;
    }
    // Sparse, small flecks of exposed gravel. They do not occupy cells.
    for (int n=0;n<120;++n) {
        const int x=2+int(seed(n,7)%(swatch-5)),y=2+int(seed(n,41)%(swatch-5));
        const int i=y*swatch+x;
        pattern[i]=shade(pattern[i],22);
        pattern[i+swatch]=shade(pattern[i+swatch],-20);
        if (n%3==1) pattern[i+1]=shade(pattern[i+1],-12);
    }
    return pattern;
}
const std::vector<Color>& grainFor(Biome b) {
    static std::array<std::vector<Color>,biomes.size()> patterns;
    auto& pattern=patterns[int(b)];
    if (pattern.empty()) pattern=material(b);
    return pattern;
}
bool wet(char c) { return c=='~' || c=='='; }
bool paved(char c) { return c=='+' || c=='='; }
struct Neighbours {
    char n,e,s,w;
    Neighbours(const World& world,int p):n(world.surface(offset(p,0,-1))),e(world.surface(offset(p,1,0))),
        s(world.surface(offset(p,0,1))),w(world.surface(offset(p,-1,0))) {}
};
struct Contour {
    bool cells[3][3]{};
    bool any=false;
    Contour(const World& w,int p,bool stream) {
        for (int j=0;j<3;++j) for (int i=0;i<3;++i) {
            const int q=cell(std::clamp(col(p)+i-1,0,width-1),std::clamp(row(p)+j-1,0,height-1));
            const char c=w.surface(q);
            cells[j][i]=stream?wet(c):c=='#';
            any|=cells[j][i];
        }
    }
    float depth(float x,float y) const {
        const int u=x<0?0:2,v=y<0?0:2;
        x=std::abs(x)/edge; y=std::abs(y)/edge;
        const float top=cells[1][1]*(1-x)+cells[1][u]*x;
        const float bottom=cells[v][1]*(1-x)+cells[v][u]*x;
        return (top*(1-y)+bottom*y-.5f)*edge;
    }
};
// A diagonal stroke crosses four tiles. Its two shoulders fall in the
// adjoining ground cells. Never cut across an existing right-angle bend.
struct DiagonalRoad {
    struct Corner { int x,y; };
    Corner corners[4]{};
    int count=0;
    DiagonalRoad(const World& world,int index,char surface,const Neighbours& near) {
        if (surface!='+' && surface!='.') return;
        for (int dy:{-1,1}) for (int dx:{-1,1}) {
            const char a=dx<0?near.w:near.e,b=dy<0?near.n:near.s;
            if (surface=='+'?(paved(a) || paved(b)):(a!='+' || b!='+')) continue;
            const char far=world.surface(offset(index,dx,dy));
            if (surface=='+'?far=='+':!paved(far)) corners[count++]={dx,dy};
        }
    }
    float nearest(float x,float y,bool center,float dist) const {
        for (int i=0;i<count;++i) {
            const float u=corners[i].x*x,v=corners[i].y*y;
            if (center && u+v<0) continue;
            const float lateral=center?std::abs(u-v):edge-u-v;
            dist=std::min(dist,lateral*.70710678f);
        }
        return dist;
    }
};
Color road(Color c,const Palette& p,const Neighbours& near,const DiagonalRoad& diagonal,
           bool center,float x,float y,int noiseValue) {
    const bool l=paved(near.w),r=paved(near.e),u=paved(near.n),d=paved(near.s);
    // A circular turn joins perpendicular arms. Straight runs and forks
    // use the distance to the nearest connected half-axis.
    float dist;
    if (!center) dist=edge;
    else if ((l!=r) && (u!=d))
        dist=std::abs(std::hypot(x+(l?16:-16),y+(u?16:-16))-16);
    else {
        dist=std::hypot(x,y);
        if (x<0?l:r) dist=std::min(dist,std::abs(y));
        if (y<0?u:d) dist=std::min(dist,std::abs(x));
    }
    dist=diagonal.nearest(x,y,center,dist);
    const int rim=int((13-dist)*54)+noiseValue*2;
    const int rut=int(115-std::abs(dist-5)*70);
    auto dirt=blend(p.road,p.track,std::max(rut,dist>9?70:0));
    return blend(c,shade(dirt,noiseValue),rim);
}
Color bridge(Color c,int x,int y,Neighbours near,bool horizontal,int grit) {
    const int along=horizontal?x:y,across=(horizontal?y:x)%edge;
    const bool low=(horizontal?near.n:near.w)!='=',high=(horizontal?near.s:near.e)!='=';
    const int rail=std::min(low?across:edge,high?edge-1-across:edge);
    if (rail<2) return blend(c,0x07151d,120);
    if (rail<5) return along%16<3?0xff392f2a:rail==2?0xfff3d293:rail==3?0xffad794b:0xff4c3832;
    auto board=shade(0xba8858,grit/2+int(seed(along/5,0)%32)-16);
    if (along%5==0 || rail==5) board=blend(board,0x322619,152);
    if (rail==7 && along%5==2) board=0xff433a36;
    return board;
}
Color cliff(Color ground,const Palette& p,const Contour& mass,float x,float y,int a,int b,int grit) {
    // Jagged strata, a sunlit northwest lip and a shadowed south face.
    const float distance=mass.depth(x,y);
    if (distance< -7) return ground;
    const float warp=std::sin(a*.19f+b*.12f)+.75f*std::cos(a*.13f-b*.27f);
    const float inward=distance+warp+grit*.065f;
    // The curved toe extends into adjacent tiles. Fade down to the actual
    // ground rather than leaving the square corners of the obstacle mask.
    const int opacity=int((inward+2.4f)*113);
    if (opacity<=0) return ground;
    const float south=mass.depth(x,y+7)+warp;
    const int shard=int(seed(int(a+warp*2+6)/7,int(b+warp+4)/6)%17)-8;
    const float ridge=noise(a,b,16);
    auto c=blend(p.rock,p.cap,int(inward*12+ridge*.45f)+shard);
    if (south<1.5f) {
        const int vein=int(seed(int((a+4+warp)/4),0)%27)-13;
        c=blend(p.face,p.rock,int((south+7)*27));
        c=shade(c,vein+(int(south+24)%4==0?-12:0));
    } else if (south<3 || inward<2) c=blend(p.cap,0xffffff,38);
    if (inward<.3f) c=blend(c,p.face,136);
    return blend(ground,shade(c,shard+grit/2),opacity);
}
Color channel(Color c,const Palette& p,float depth,int a,int b,int grit,int& wet) {
    const float bend=std::sin(a*.15f+b*.18f)+.65f*std::cos(a*.31f-b*.27f);
    depth+=bend+grit*.09f;
    if (depth< -4) return c;
    const float flow=std::sin(a*.036f+b*.067f)+std::sin(b*.087f-a*.055f);
    const float crest=std::sin(.88f*b+.56f*bend+flow*2+.12f*a);
    auto pool=blend(p.shallow,p.deep,int(depth*23)+18);
    pool=shade(pool,int(flow*6+crest*4)+grit/3);
    if (crest>.83f && flow>.62f) pool=blend(pool,0xd2f3eb,68);
    auto bank=shade(p.bank,grit);
    if (depth>-.5f && depth<.9f) bank=blend(bank,0xf2fcff,134);
    wet=clamp(int((depth+.7f)*108));
    return blend(c,blend(bank,pool,wet),int((depth+4)*94));
}
Color paintTile(Color* out,int stride,const World& world,int index,Biome b,const std::vector<Color>& grain,bool wetMask) {
    const auto& p=palettes[int(b)];
    const char surface=world.surface(index);
    const Neighbours near(world,index);
    const Contour water(world,index,true),stone(world,index,false);
    const DiagonalRoad diagonal(world,index,surface,near);
    const bool horizontal=surface=='=' && world.horizontalBridge(index);
    const int wx=col(index)*edge,wy=row(index)*edge;
    auto field=[](int x,int y) {
        const auto ix=x/128,iy=y/128;
        auto sample=[](int a,int b){return float(seed(a,b)&255);};
        const float dx=(x%128)/128.f,dy=(y%128)/128.f;
        return std::lerp(std::lerp(sample(ix,iy),sample(ix+1,iy),dx),
                         std::lerp(sample(ix,iy+1),sample(ix+1,iy+1),dx),dy)*.74f+float(seed(x/32,y/32)>>24)*.26f;
    };
    const float p00=field(wx,wy),p10=field(wx+edge,wy),p01=field(wx,wy+edge),p11=field(wx+edge,wy+edge);
    for (int j=0;j<edge;++j) for (int i=0;i<edge;++i) {
        const int a=col(index)*edge+i,t=row(index)*edge+j;
        const float x=i-15.5f,y=j-15.5f;
        auto c=grain[(t%swatch)*swatch+a%swatch];
        // Break the swatch repetition at field scale. Interpolate a
        // world-locked, low-frequency patch through this tile.
        const float u=i/32.f,v=j/32.f;
        const float patch=std::lerp(std::lerp(p00,p10,u),std::lerp(p01,p11,u),v);
        const int fleck=int(seed(a/2,t/2)%13)-6;
        if (b==Biome::grass) {
            const int bare=std::clamp(int((patch-158)*1.7f)+fleck*4,0,106);
            c=blend(c,p.worn,bare);
            c=shade(c,int((patch-130)*.063f)+fleck/2);
        } else if (b==Biome::snow) {
            c=shade(c,int((patch-128)*.064f)+fleck/3);
        } else {
            c=shade(c,int((patch-128)*.088f)+fleck/2);
        }
        const int grit=int(seed(a,t)%25)-12;
        int wet=0;
        if (water.any) c=channel(c,p,water.depth(x,y),a,t,grit,wet);
        if (stone.any) c=cliff(c,p,stone,x,y,a,t,grit);
        if (surface=='+' || diagonal.count) c=road(c,p,near,diagonal,surface=='+',x,y,grit);
        if (surface=='=') c=bridge(c,a,t,near,horizontal,grit);
        out[j*stride+i]=wetMask && surface!='=' && wet?(c&0xffffffu)|(Uint32(255-wet)<<24):c;
    }
    // Flat, darker minimap colours keep the subpixel markers legible,
    // particularly against snow. No fine grain under moving markers.
    if (surface=='~') return p.deep;
    if (surface=='=') return 0xe1be78;
    if (surface=='#') return b==Biome::grass?0x887263:b==Biome::snow?0x384456:0x562f25;
    if (surface=='+') return b==Biome::snow?0x554f4e:0xc39d6b;
    return b==Biome::grass?0x385332:b==Biome::snow?0x75869c:0x875635;
}
}
struct Terrain::Layer {
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> texture{nullptr,SDL_DestroyTexture};
    std::array<Uint32,tiles> mini{};
    std::array<char,tiles> last{};
    std::vector<Color> scratch;
    bool masked=false;
    bool refresh(SDL_Renderer* r,const World& world,Biome biome,bool wetMask) {
        std::array<char,tiles> next{};
        int x0=width,x1=-1,y0=height,y1=-1;
        for (int i=0;i<tiles;++i) {
            next[i]=world.surface(i);
            if (next[i]=='=' && world.horizontalBridge(i)) next[i]='H';
            if (masked==wetMask && next[i]==last[i]) continue;
            x0=std::min(x0,col(i)); x1=std::max(x1,col(i));
            y0=std::min(y0,row(i)); y1=std::max(y1,row(i));
        }
        if (x1<0) return true;
        // Repaint the edited cells and the shared banks, bends and cliff rims.
        x0=std::max(0,x0-1); y0=std::max(0,y0-1);
        x1=std::min(width-1,x1+1); y1=std::min(height-1,y1+1);
        const SDL_Rect region{x0*edge,y0*edge,(x1-x0+1)*edge,(y1-y0+1)*edge};
        if (!texture) {
            // This surface is edited and reused after clipped, scaled draws.
            // A static software texture can have no writable pixel storage at
            // that point. A streaming texture owns the writable update path.
            texture.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,width*edge,height*edge));
            if (!texture || !SDL_SetTextureScaleMode(texture.get(),SDL_SCALEMODE_LINEAR)) return false;
        }
        const auto& grain=grainFor(biome);
        scratch.resize(region.w*region.h);
        for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;++x) {
            auto* start=scratch.data()+((y-y0)*region.w+x-x0)*edge;
            mini[cell(x,y)]=paintTile(start,region.w,world,cell(x,y),biome,grain,wetMask);
        }
        // Lock only the dirty rectangle. The returned pitch belongs to SDL,
        // which may keep the entire atlas behind a small updated rectangle.
        void* target=nullptr;
        int pitch=0;
        if (!SDL_LockTexture(texture.get(),&region,&target,&pitch)) return false;
        const int bytes=region.w*int(sizeof(Color));
        const bool writable=target && pitch>=bytes;
        if (writable) for (int j=0;j<region.h;++j)
            SDL_memcpy(static_cast<Uint8*>(target)+j*pitch,scratch.data()+j*region.w,bytes);
        SDL_UnlockTexture(texture.get());
        if (!writable) return false;
        if (scratch.size()>256*1024) std::vector<Color>().swap(scratch);
        masked=wetMask;
        last=next;
        return true;
    }
};
bool Terrain::draw(SDL_Renderer* r,const World& world,const SDL_FRect& bounds,Biome biome,SDL_FRect visible,bool wetMask) {
    auto& layer=layers.at(int(biome));
    if (!layer) layer=std::make_shared<Layer>();
    if (!layer->refresh(r,world,biome,wetMask)) return false;
    // Software renderers can scale the entire map before clipping it. At
    // 300% that would be 6144 x 6144 even in a small window. Snap to whole
    // tiles so camera motion and rounding retain the same sample grid.
    if (visible.w<=0 || visible.h<=0)
        return SDL_RenderTexture(r,layer->texture.get(),nullptr,&bounds);
    const float dx=bounds.w/width,dy=bounds.h/height;
    auto first=[](float v){return std::max(0,int(std::floor(v))-1);};
    auto last=[](float v,int n){return std::min(n,int(std::ceil(v))+1);};
    const int x=first((visible.x-bounds.x)/dx),y=first((visible.y-bounds.y)/dy);
    const int w=last((visible.x+visible.w-bounds.x)/dx,width)-x;
    const int h=last((visible.y+visible.h-bounds.y)/dy,height)-y;
    if (w<=0 || h<=0) return true;
    const SDL_FRect source{float(x*edge),float(y*edge),float(w*edge),float(h*edge)};
    const SDL_FRect dest{bounds.x+x*dx,bounds.y+y*dy,w*dx,h*dy};
    return SDL_RenderTexture(r,layer->texture.get(),&source,&dest);
}
Uint32 Terrain::color(Biome biome,int p) const {
    const auto& layer=layers.at(int(biome));
    return layer && valid(p)?layer->mini[p]:0;
}
}
