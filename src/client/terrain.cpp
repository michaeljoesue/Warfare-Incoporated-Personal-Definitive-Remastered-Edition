#include "terrain.hpp"
#include <algorithm>
#include <stdexcept>
#include <cmath>
#ifdef _MSC_VER
#include <execution>
#endif

namespace wi::basin::ui {
namespace {
using Color=Uint32;
constexpr int edge=32,swatch=Terrain::detailSide;
struct Palette {
    Color low,high,worn,road,track,bank,shallow,deep,rock,cap,face;
};
constexpr Palette palettes[]{
    {0x304e35,0x91a959,0x967955,0xb89a70,0x775d43,0xbcac76,0x64b4aa,0x176078,0x6a6458,0xb5ad8b,0x423d3b},
    {0x85a6c5,0xe3edf3,0x6f8fae,0xa2a9ad,0x626e7c,0xd2edf4,0x7fcadf,0x24588b,0x62788e,0xe5f2fb,0x35455b},
    {0xa86740,0xe4be83,0x99572f,0xad7444,0x744327,0xeac68a,0x57bdbb,0x1c697b,0x97502e,0xe79651,0x5f352d}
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

// The procedural source is independent of exposure. Height is measured in
// map pixels and differentiated only after banks, tracks and decks are joined.
// mask: 0 water, 128 constructed surface, 255 natural fine detail.
struct Soil {
    Color base;
    float z;
    Uint8 rough,ao,mask;
};
Soil mixBed(Soil a,Soil b,int weight) {
    const int k=clamp(weight);
    auto lerp=[k](int u,int v){return Uint8((u*(255-k)+v*k+127)/255);};
    return {blend(a.base,b.base,k),std::lerp(a.z,b.z,k/255.f),
            lerp(a.rough,b.rough),lerp(a.ao,b.ao),lerp(a.mask,b.mask)};
}
constexpr int wrap(int v) { return v&(swatch-1); }
// No SDL calls or shared accumulators in the tile/normal kernels.
template<class Fn> static void parallel(int count,Fn fn) {
#ifdef _MSC_VER
    if (count>=64) {
        std::array<int,64> bands{};
        for (int i=0;i<64;++i) bands[i]=i;
        std::for_each(std::execution::par,bands.begin(),bands.end(),[&](int b) {
            for (int i=count*b/64;i<count*(b+1)/64;++i) fn(i);
        });
        return;
    }
#endif
    for (int i=0;i<count;++i) fn(i);
}
std::vector<Soil> material(Biome biome,unsigned config) {
    const bool rich=!(config&1),brush=!(config&2);
    const auto& p=palettes[int(biome)];
    std::vector<Soil> field(swatch*swatch);
    auto at=[&](int x,int y)->Soil& {return field[wrap(y)*swatch+wrap(x)];};
    parallel(swatch,[&](int y) {
      for (int x=0;x<swatch;++x) {
        const auto r=seed(x,y);
        const int grain=int(r%31)-15;
        const float broad=noise(x,y,128),mid=noise(x,y,32),fine=noise(x,y,8);
        const float cloud=.43f*broad+.34f*mid+.23f*fine;
        const float grit=noise(x,y,4)-128;
        const float drift=std::sin((x*2+y*5)*.012271846f+mid*.009f);
        Soil& t=at(x,y);
        if (biome==Biome::grass) {
            const int dirt=clamp(int((mid*.57f+fine*.43f-150)*3+grit*.43f));
            const Color grass=blend(p.low,p.high,int(cloud+(fine-128)*.42f));
            t={shade(blend(grass,p.worn,dirt),grain/2+int(grit*.07f)),
               .0036f*mid+.0028f*fine+.0016f*grit+.0075f*grain-.0015f*dirt,
               Uint8(229-dirt/5+grain/2),Uint8(227+grain/2+dirt/16),Uint8(255-dirt/3)};
        } else if (biome==Biome::snow) {
            // Banks of powder with a firmer windward crust.
            const float sweep=std::sin((x+3*y)*.012271846f+broad*.017f+drift*.42f);
            const float lip=std::max(0.f,sweep*.86f+.004f*(mid-122));
            const float driftZ=1.45f*lip*lip+.006f*mid+.0026f*fine;
            const int ice=clamp(int((132-cloud)*3-grit*.28f-65*lip));
            t={shade(blend(blend(p.low,p.high,103+int(cloud*.65f)),p.worn,ice/2),
                     grain/3+int(lip*8)),driftZ+.0007f*grit+grain*.003f,
               Uint8(199-ice/2+grain),Uint8(249-ice/18),255};
        } else {
            // Wind ripples change pitch and break up around gravel beds.
            const float wave=std::sin((x*9+y*32)*.012271846f+drift*2.6f+broad*.023f+mid*.009f);
            const float crest=(.5f+.5f*wave)*(.5f+.5f*wave);
            const float ridge=(.19f+.0033f*fine)*crest;
            t={shade(blend(p.low,p.high,26+int(cloud*.8f+drift*28)),grain/2+int(crest*11)-4),
               ridge+.008f*broad+.002f*mid+grit*.0009f+grain*.004f,
               Uint8(188+int(fine*.13f)+grain/2),Uint8(238+int(crest*12)),255};
        }
        if (!rich) continue;
        // Mineral and plant cover share the same moisture field. No painted
        // directional shadow: the derivatives and cavity mask follow the bed.
        const float vein=noise(x,y,16)-128;
        const int fines=int(grit*.12f)+grain/2;
        if (biome==Biome::grass) {
            const int loam=clamp(int(112+(mid-117)*1.37f+vein*.56f+(fine-128)*.42f+fines*2));
            const auto meadow=blend(0x4a532b,0x99944c,int(cloud+vein*.27f));
            const auto soil=blend(0x705a3e,0xac8d66,int(fine+grit*.24f));
            t.base=shade(blend(meadow,soil,loam),fines+grain/2);
            t.z+=vein*.003f+fines*.006f-loam*.0008f;
            t.rough=Uint8(235-loam/4+grain);
            t.mask=Uint8(255-loam/4);
        } else if (biome==Biome::snow) {
            const int crust=clamp(int((vein-40)*1.17f+(fine-116)*.74f+grit*.29f));
            t.base=shade(blend(t.base,0x6c8392,crust/2),int(drift*5)+fines/3);
            t.z+=drift*.26f+vein*.0026f-crust*.0021f;
            t.rough=Uint8(std::max(52,int(t.rough)-crust/2));
        } else {
            const int gravel=clamp(int((mid-130)*1.32f+vein*.65f+grit*.32f));
            t.base=shade(blend(t.base,0x764631,gravel/2),fines/2+int(drift*6));
            t.z+=gravel*.002f+drift*.31f;
            t.rough=Uint8(std::min(249,int(t.rough)+gravel/6));
        }
      }
    });
    if (!brush) return field;
    if (biome==Biome::grass) {
        // Small clumps share a root but vary in lean, length and pigmentation.
        for (int n=0;n<(rich?6800:4500);++n) {
            const int x=int(seed(n,81)%swatch),y=int(seed(n,194)%swatch);
            if (at(x,y).mask<218 || noise(x,y,16)<56) continue;
            const bool dry=noise(x,y,32)>(rich?118:148);
            for (int k=0;k<5;++k) {
                const auto r=seed(n,k);
                const int len=2+int(r%4),lean=int((r>>8)%9)-5;
                const auto leaf=rich?(dry?0xac8a55u:0x838c3cu):(dry?0xbba367u:0x96ac56u);
                for (int i=0;i<len;++i) {
                    auto& t=at(x+lean*i/len,y-i);
                    t.base=blend(t.base,shade(leaf,int(r%41)-20),56+16*i);
                    t.z+=.042f*i;
                    if (!i) t.ao=std::min(t.ao,Uint8(196));
                }
            }
        }
    }
    // Broken rims of outcrops and hummocks vary in size and profile.
    if (rich) for (int n=0;n<350;++n) {
        const int x=int(seed(n,83)%swatch),y=int(seed(n,63)%swatch);
        if (noise(x,y,32)<125) continue;
        const auto stone=blend(p.rock,p.cap,int(seed(n,43)%176));
        const float radius=1.9f+.036f*(seed(n,31)%100);
        for (int j=-4;j<=4;++j) for (int i=-6;i<=6;++i) {
            auto& t=at(x+i,y+j);
            const float k=1-(i*i+1.8f*j*j)/(radius*radius)+(int(seed(x+i,y+j)%61)-30)*.008f;
            if (k<=0) continue;
            t.base=blend(t.base,stone,int(k*(biome==Biome::snow?119:208)));
            t.ao=Uint8(std::min(int(t.ao),185+int(k*42)));
            t.z+=std::min(.72f,k)*radius*.42f;
            t.rough=179;
        }
    }
    // Rounded pebbles and isolated hard grains, with no painted light direction.
    for (int n=0;n<(biome==Biome::snow?360:1250);++n) {
        const int x=int(seed(n,7)%swatch),y=int(seed(n,41)%swatch);
        const float a=.65f+float(seed(n,337)%177)*.01f;
        if (noise(x,y,16)<103 && a>1) continue;
        const Color chip=blend(p.rock,p.cap,int(seed(n,3)%194)+30);
        for (int j=-2;j<=2;++j) for (int i=-2;i<=2;++i) {
            const float k=1-(i*i+1.6f*j*j)/(a*a);
            if (k<=0) continue;
            auto& t=at(x+i,y+j);
            t.base=blend(t.base,chip,int(k*(biome==Biome::snow?60:154)));
            t.z+=k*a*.32f;
            t.rough=Uint8(165+seed(n,72)%43);
        }
    }
    return field;
}
const std::vector<Soil>& grainFor(Biome b,unsigned config) {
    static std::array<std::vector<Soil>,biomes.size()*4> patterns;
    auto& pattern=patterns[int(b)+biomes.size()*(config&3)];
    if (pattern.empty()) pattern=material(b,config);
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
    bool filled[2][2]{};
    int count=0;
    DiagonalRoad(const World& world,int index,char surface,const Neighbours& near) {
        if (surface!='+' && surface!='.') return;
        for (int dy:{-1,1}) for (int dx:{-1,1}) {
            const char a=dx<0?near.w:near.e,b=dy<0?near.n:near.s;
            const char far=world.surface(offset(index,dx,dy));
            // Four paved quadrants share a continuous bed. Do not leave a
            // square of untouched ground at each junction of a wide road.
            filled[dx>0][dy>0]=surface=='+' && paved(a) && paved(b) && paved(far);
            if (surface=='+'?(paved(a) || paved(b)):(a!='+' || b!='+')) continue;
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
Soil road(Soil c,const Palette& p,const Neighbours& near,const DiagonalRoad& diagonal,
           bool center,float x,float y,int noiseValue,int wear) {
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
    const bool apron=diagonal.filled[x>0][y>0];
    if (apron) dist=(l && r)?std::abs(y):(u && d)?std::abs(x):std::min(std::abs(x),std::abs(y));
    if (wear) {
        // Eroded verges, intermittent twin wheel paths and a broken median.
        const float wornDistance=dist+.018f*wear;
        const int path=clamp(int(215-std::abs(wornDistance-5.6f)*70)+noiseValue*3);
        const int cover=apron?246:clamp(int((14.2f-wornDistance)*39)+noiseValue*4+wear);
        const int exposure=clamp(185+path/2+wear/3+noiseValue*2);
        const Color base=blend(c.base,blend(p.road,p.track,path*2/3),exposure);
        return mixBed(c,{shade(base,noiseValue+wear/7+7),.62f-.0023f*path+.009f*noiseValue+.003f*wear,
                         Uint8(217-path/4),Uint8(242-path/6),128},cover);
    }
    const int rim=apron?255:int((13-dist)*54)+noiseValue*2;
    const int rut=clamp(int(185-std::abs(dist-5)*92));
    const int shoulder=dist>9?70:0;
    const auto dirt=blend(p.road,p.track,std::max(rut*2/3,shoulder));
    const float z=.63f-.0021f*rut-.003f*shoulder+.008f*noiseValue;
    return mixBed(c,{shade(dirt,noiseValue),z,Uint8(193-rut/4),Uint8(245-rut/7),128},rim);
}
Soil bridge(Soil c,int x,int y,Neighbours near,bool horizontal,int grit) {
    const int along=horizontal?x:y,across=(horizontal?y:x)%edge;
    const bool low=(horizontal?near.n:near.w)!='=',high=(horizontal?near.s:near.e)!='=';
    const int rail=std::min(low?across:edge,high?edge-1-across:edge);
    if (rail<2) return {blend(c.base,0x47555a,108),.17f,135,178,128};
    if (rail<5) return along%16<3?Soil{0x544633,2.4f,149,218,128}:Soil{0xc28f59,1.8f,172,242,128};
    Color board=shade(0xba8858,grit/2+int(seed(along/5,0)%32)-16);
    if (along%5==0 || rail==5) return {blend(board,0x564734,120),.82f,191,182,128};
    if (rail==7 && along%5==2) return {0x635347,1.42f,110,223,128};
    return {board,1.22f+grit*.004f,181,245,128};
}
Soil cliff(Soil ground,const Palette& p,const Contour& mass,float x,float y,int a,int b,int grit) {
    const float distance=mass.depth(x,y);
    if (distance< -7) return ground;
    const float warp=std::sin(a*.19f+b*.12f)+.75f*std::cos(a*.13f-b*.27f);
    const float inward=distance+warp+grit*.065f;
    const int opacity=int((inward+2.4f)*113);
    if (opacity<=0) return ground;
    const float south=mass.depth(x,y+7)+warp;
    const int shard=int(seed(int(a+warp*2+6)/7,int(b+warp+4)/6)%31)-15;
    const float ridge=noise(a,b,16),flake=noise(a,b,4);
    const float ledge=std::clamp((std::min(inward,south)+5.f)*.125f,0.f,1.f);
    const int split=clamp(int(190-std::abs(flake-106)*6));
    const int face=clamp(int(145+ridge*.48f+(ledge-1)*90));
    const auto rock=blend(blend(p.face,p.rock,face),p.cap,int(ledge*(76+.55f*ridge)));
    const float z=ledge*5.8f+1.f+shard*.026f+.004f*ridge+.003f*flake-split*.003f;
    return mixBed(ground,{shade(rock,shard+grit/2-split/14),z,Uint8(187+shard),
                          Uint8(212+int(ledge*30)-split/4),128},opacity);
}
Soil channel(Soil c,const Palette& p,float depth,int a,int b,int grit) {
    depth+=std::sin(a*.15f+b*.18f)+.65f*std::cos(a*.31f-b*.27f)+grit*.09f;
    if (depth< -5) return c;
    const float flow=std::sin(a*.036f+b*.067f)+std::sin(b*.087f-a*.055f);
    const int wet=clamp(int((depth+.7f)*108));
    auto pool=shade(blend(p.shallow,p.deep,int(depth*23)+18),int(flow*6)+grit/4);
    auto bank=shade(p.bank,grit);
    if (depth>-.5f && depth<.9f) bank=blend(bank,0xf2fcff,115);
    Soil coast=mixBed({bank,.17f-depth*.09f+grit*.01f,126,221,128},
                      {pool,.05f,94,255,0},wet);
    return mixBed(c,coast,int((depth+5)*76));
}
// RG holds signed surface gradients, B roughness, A ambient visibility.
// Normal reconstruction in the shader keeps the interpolated vector unit length.
Color relief(const Soil& t,float w,float e,float n,float s) {
    const int cavity=std::clamp(int((w+e+n+s-4*t.z)*19),0,57);
    return (Uint32(std::max(0,int(t.ao)-cavity))<<24) | (Uint32(clamp(128+int((w-e)*58)))<<16)
           | (Uint32(clamp(128+int((n-s)*46)))<<8) | t.rough;
}
Color colorAt(const Soil& t,Color info,bool packed) {
    if (packed) return (Uint32(t.mask)<<24)|(t.base&0xffffffu);
    // Neutral ambient relief on machines without the material shader.
    return shade(t.base,((int(info>>24)-233)*3+int(info>>16&255)-int(info>>8&255))/8);
}
Color paintTile(Soil* out,int stride,const World& world,int index,Biome b,const std::vector<Soil>& grain,unsigned config) {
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
        auto bed=grain[(t%swatch)*swatch+a%swatch];
        auto& c=bed.base;
        // Break the swatch repetition at field scale. Interpolate a
        // world-locked, low-frequency patch through this tile.
        const float u=i/32.f,v=j/32.f;
        const float patch=std::lerp(std::lerp(p00,p10,u),std::lerp(p01,p11,u),v);
        const int fleck=int(seed(a/2,t/2)%13)-6;
        if (b==Biome::grass) {
            const int bare=std::clamp(int((patch-158)*1.7f)+fleck*4,0,106);
            c=blend(c,p.worn,bare);
            bed.mask=Uint8(std::max(128,int(bed.mask)-bare));
            c=shade(c,int((patch-130)*.063f)+fleck/2);
        } else if (b==Biome::snow) {
            c=shade(c,int((patch-128)*.064f)+fleck/3);
        } else {
            c=shade(c,int((patch-128)*.088f)+fleck/2);
        }
        const int grit=int(seed(a,t)%25)-12;
        bed.z+=(patch-128)*.0028f;
        if (water.any) {
            const float depth=water.depth(x,y);
            const int bank=(config&9)?0:int(noise(a,t,8)-127);
            bed=channel(bed,p,depth+.006f*bank,a,t,grit);
            if (bank && std::abs(depth)<4) {
                bed.base=shade(bed.base,bank/10);
                bed.z+=bank*.002f;
            }
        }
        if (stone.any) bed=cliff(bed,p,stone,x,y,a,t,grit);
        if (surface=='+' || diagonal.count) {
            const int wear=(config&5)?0:int(noise(a,t,8)-128);
            bed=road(bed,p,near,diagonal,surface=='+',x,y,grit,wear?wear:((config&5)?0:1));
        }
        if (surface=='=') bed=bridge(bed,a,t,near,horizontal,grit);
        out[j*stride+i]=bed;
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
    // One opaque, scaled software viewport per biome. Only reuse the same
    // tile-aligned source at the exact same raster size. Light, decals, fog
    // and units are never captured. Keep panning and fractional zoom direct.
    decltype(texture) scaled{nullptr,SDL_DestroyTexture};
    SDL_Rect raster{},candidate{};
    int lastWidth=0,lastHeight=0;
    bool prepared(SDL_Renderer* r,SDL_FRect source,SDL_FRect dest) {
        float sx=0,sy=0;
        int pw=0,ph=0,lw=0,lh=0;
        SDL_RendererLogicalPresentation mode{};
        if (SDL_getenv("WI_R3_REFERENCE_CPU") || SDL_GetRenderTarget(r) ||
            SDL_strcmp(SDL_GetRendererName(r),"software") ||
            !SDL_GetRenderScale(r,&sx,&sy) || !SDL_GetRenderOutputSize(r,&pw,&ph) ||
            !SDL_GetRenderLogicalPresentation(r,&lw,&lh,&mode)) return false;
        if (mode!=SDL_LOGICAL_PRESENTATION_DISABLED && (pw!=lw || ph!=lh)) return false;
        const int a=int(sx*dest.w),b=int(sy*dest.h);
        if (a<=0 || b<=0 || a>2304 || b>1536 || a!=sx*dest.w || b!=sy*dest.h ||
            (a==source.w && b==source.h)) return false;
        const SDL_Rect key{int(source.x),int(source.y),int(source.w),int(source.h)};
        auto same=[&](SDL_Rect v){return v.x==key.x && v.y==key.y && v.w==key.w && v.h==key.h;};
        if (scaled && same(raster) && scaled->w==a && scaled->h==b) return true;
        if (!same(candidate) || a!=lastWidth || b!=lastHeight) {
            candidate=key;lastWidth=a;lastHeight=b;
            return false;
        }
        if (!scaled || scaled->w!=a || scaled->h!=b) {
            scaled.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,a,b));
            if (!scaled || !SDL_SetTextureBlendMode(scaled.get(),SDL_BLENDMODE_NONE) ||
                !SDL_SetTextureScaleMode(scaled.get(),SDL_SCALEMODE_NEAREST)) {
                scaled.reset();return false;
            }
        }
        raster={};
        if (!SDL_SetRenderTarget(r,scaled.get())) return false;
        const bool ok=SDL_RenderTexture(r,texture.get(),&source,nullptr);
        if (!SDL_SetRenderTarget(r,nullptr)) throw std::runtime_error("software terrain target");
        if (ok) raster=key;
        return ok;
    }
    std::array<Uint32,tiles> mini{};
    std::array<char,tiles> last{};
    std::vector<Soil> scratch;
    std::vector<Color> upload;
    // One normal, roughness and occlusion sample per 2x2 pool texels.
    std::vector<Color> receivers;
    unsigned active=0;
    bool masked=false;
    static constexpr int span=width*edge,rows=height*edge;
    bool write(const SDL_Rect& rect,const Color* pixels) {
        void* data=nullptr;
        int pitch=0;
        if (!SDL_LockTexture(texture.get(),&rect,&data,&pitch)) return false;
        const int bytes=int(sizeof(Color))*rect.w;
        const bool ok=data && pitch>=bytes;
        if (ok) for (int y=0;y<rect.h;++y)
            SDL_memcpy(static_cast<Uint8*>(data)+y*pitch,pixels+y*rect.w,bytes);
        SDL_UnlockTexture(texture.get());
        return ok;
    }
    bool refresh(SDL_Renderer* r,const World& world,Biome biome,bool packed,unsigned config) {
        std::array<char,tiles> next{};
        int x0=width,x1=-1,y0=height,y1=-1;
        for (int i=0;i<tiles;++i) {
            next[i]=world.surface(i);
            if (next[i]=='=' && world.horizontalBridge(i)) next[i]='H';
            if (texture && masked==packed && active==config && next[i]==last[i]) continue;
            x0=std::min(x0,col(i)); x1=std::max(x1,col(i));
            y0=std::min(y0,row(i)); y1=std::max(y1,row(i));
        }
        if (x1<0) return true;
        raster={};candidate={};
        const auto& grain=grainFor(biome,config);
        if (!texture || masked!=packed || active!=config) {
            const int h=packed?rows*2+swatch+2:rows;
            texture.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,span,h));
            last.fill(0);
            if (!texture || !SDL_SetTextureScaleMode(texture.get(),SDL_SCALEMODE_LINEAR) ||
                !SDL_SetTextureBlendMode(texture.get(),SDL_BLENDMODE_NONE)) {
                texture.reset();return false;
            }
            masked=packed;active=config;
            receivers.resize(span/4*(rows/4));
            if (packed) {
                // Fine detail repeats in world space. Wrap the extra texel all
                // around so bilinear samples at the seam stay in this plane.
                SDL_Rect rect{0,2*rows,swatch+2,swatch+2};
                upload.resize(rect.w*rect.h);
                auto at=[&](int x,int y)->const Soil& {return grain[wrap(y)*swatch+wrap(x)];};
                parallel(rect.h,[&](int j) {
                  for (int i=0;i<rect.w;++i) {
                    const int x=i-1,y=j-1;
                    const auto& a=at(x,y);
                    auto info=relief(a,at(x-1,y).z,at(x+1,y).z,at(x,y-1).z,at(x,y+1).z);
                    const int contrast=int(a.base>>8&255)-int(at(x-2,y+2).base>>8&255);
                    const int value=clamp(128+int(seed(wrap(x),wrap(y))%37)-18+contrast);
                    upload[j*rect.w+i]=(info&0xffffff00u)|Uint32(value);
                  }
                });
                if (!write(rect,upload.data())) {
                    texture.reset();return false;
                }
                // A second periodic bank supplies independent water flow
                // directions. Its scales share no prescribed bright crests.
                rect.x=rect.w;
                parallel(rect.h,[&](int j) {
                  for (int i=0;i<rect.w;++i) {
                    const int x=wrap(i-1),y=wrap(j-1);
                    auto wave=[&](int u,int v) {
                        return int(.44f*noise(u,v,16)+.33f*noise(u,v,8)+.23f*noise(u,v,4));
                    };
                    upload[j*rect.w+i]=rgb(wave(x,y),wave(wrap(x+171),wrap(y+79)),int(noise(x,y,32)));
                  }
                });
                if (!write(rect,upload.data())) {
                    texture.reset();return false;
                }
            }
        }
        // One tile of topology and one more for the central differences.
        x0=std::max(0,x0-1); y0=std::max(0,y0-1);
        x1=std::min(width-1,x1+1); y1=std::min(height-1,y1+1);
        const SDL_Rect region{x0*edge,y0*edge,(x1-x0+1)*edge,(y1-y0+1)*edge};
        const int left=std::max(0,x0-1),right=std::min(width-1,x1+1);
        const int stride=(right-left+1)*edge;
        // Stream horizontal strips. Even a complete biome switch needs
        // only a few rows of transient height samples, not a second map.
        // Repaint fewer halo rows and submit fewer full-width transfers.
        // Small edits still use only the affected rectangle.
        constexpr int chunk=16;
        for (int top=y0;top<=y1;top+=chunk) {
            const int end=std::min(y1,top+chunk-1);
            const int from=std::max(0,top-1),to=std::min(height-1,end+1);
            const int lines=(to-from+1)*edge;
            scratch.resize(stride*lines);
            parallel((to-from+1)*(right-left+1),[&](int index) {
                const int x=left+index%(right-left+1),y=from+index/(right-left+1);
                auto* start=scratch.data()+((y-from)*stride+x-left)*edge;
                mini[cell(x,y)]=paintTile(start,stride,world,cell(x,y),biome,grain,config);
            });
            SDL_Rect rect{region.x,top*edge,region.w,(end-top+1)*edge};
            const int count=rect.w*rect.h;
            upload.resize(count*(packed?2:1));
            parallel(rect.h,[&](int j) {
                const int y=(top-from)*edge+j;
                for (int i=0;i<rect.w;++i) {
                    const int x=(x0-left)*edge+i,pos=y*stride+x;
                    const auto& t=scratch[pos];
                    const auto info=relief(t,scratch[pos-(x>0)].z,scratch[pos+(x+1<stride)].z,
                                           scratch[pos-(y?stride:0)].z,scratch[pos+(y+1<lines?stride:0)].z);
                    const int k=j*rect.w+i;
                    if (!(i%4) && !(j%4))
                        receivers[(rect.y+j)/4*(span/4)+(rect.x+i)/4]=info;
                    upload[k]=colorAt(t,info,packed);
                    if (packed) upload[k+count]=info;
                }
            });
            if (!write(rect,upload.data())) {
                texture.reset();return false;
            }
            if (packed) {
                rect.y+=rows;
                if (!write(rect,upload.data()+count)) {
                    texture.reset();return false;
                }
            }
        }
        if (scratch.size()>65536) std::vector<Soil>().swap(scratch);
        if (upload.size()>65536) std::vector<Color>().swap(upload);
        last=next;
        return true;
    }
};
void Terrain::prime(SDL_Renderer* r,bool packed) {
    // Reuse the material, texture allocation and neutral base. refresh()
    // still compares every tile of the actual map, including bridges.
    auto layer=std::make_shared<Layer>();
    if (layer->refresh(r,*std::make_unique<World>(),Biome::grass,packed,0))
        layers[int(Biome::grass)]=std::move(layer);
}
bool Terrain::draw(SDL_Renderer* r,const World& world,const SDL_FRect& bounds,Biome biome,SDL_FRect visible,bool packed,unsigned config) {
    auto& layer=layers.at(int(biome));
    if (!layer) layer=std::make_shared<Layer>();
    if (!layer->refresh(r,world,biome,packed,config)) return false;
    // Software renderers can scale the entire map before clipping it. At
    // 300% that would be 6144 x 6144 even in a small window. Snap to whole
    // tiles so camera motion and rounding retain the same sample grid.
    if (visible.w<=0 || visible.h<=0) {
        const SDL_FRect full{0,0,float(width*edge),float(height*edge)};
        return SDL_RenderTexture(r,layer->texture.get(),&full,&bounds);
    }
    const float dx=bounds.w/width,dy=bounds.h/height;
    auto first=[](float v){return std::max(0,int(std::floor(v))-1);};
    auto last=[](float v,int n){return std::min(n,int(std::ceil(v))+1);};
    const int x=first((visible.x-bounds.x)/dx),y=first((visible.y-bounds.y)/dy);
    const int w=last((visible.x+visible.w-bounds.x)/dx,width)-x;
    const int h=last((visible.y+visible.h-bounds.y)/dy,height)-y;
    if (w<=0 || h<=0) return true;
    const SDL_FRect source{float(x*edge),float(y*edge),float(w*edge),float(h*edge)};
    const SDL_FRect dest{bounds.x+x*dx,bounds.y+y*dy,w*dx,h*dy};
    if (!packed && layer->prepared(r,source,dest))
        return SDL_RenderTexture(r,layer->scaled.get(),nullptr,&dest);
    return SDL_RenderTexture(r,layer->texture.get(),&source,&dest);
}
Uint32 Terrain::receiver(Biome biome,int x,int y) const {
    const auto& layer=layers[int(biome)];
    if (!layer || layer->receivers.empty() || x<0 || y<0 || x>=width*edge || y>=height*edge)
        return 0xff8080c0u;
    return layer->receivers[(y/4)*(width*edge/4)+x/4];
}
Uint32 Terrain::color(Biome biome,int p) const {
    const auto& layer=layers.at(int(biome));
    return layer && valid(p)?layer->mini[p]:0;
}
}
