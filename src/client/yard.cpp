#include "yard.hpp"
#include "structure_art.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <list>
#include <locale>
#include <stdexcept>
#include <string_view>

namespace wi::basin::ui {
YardClock::YardClock(double age,double progress) {
    // 12.5 ticks/s. Each fan has 30 poses per revolution. The independent
    // 360-pose crane loop takes 100 ticks at 1.5x; idle is always pose zero.
    const GeneratorClock shared(age);
    blink=shared.blink;
    fan=shared.rotor/2;
    work=int(std::fmod(std::max(0.,progress),100.)*3.6+1e-6)%360;
}
YardClock YardClock::at(const World& w,const Actor& a,float subTick) {
    double progress=0;
    if (a.site && a.n) {
        const int kind=a.queue[0];
        const int next=cost(kind)*(a.work+1)/duration(kind)-a.paid;
        progress=a.work+(w.team[a.side].credits>=next?double(subTick):0.);
    }
    return {double(w.ticks-a.born)+subTick,progress};
}
namespace {
namespace fs=std::filesystem;
using namespace material;
constexpr int sizePx=512,N=sizePx*sizePx;
constexpr float extent=144,half=extent/2;
static_assert(spec[hq].w==4 && spec[hq].h==4);
using Bytes=std::vector<Uint8>;
void verify(bool ok) {
    if (!ok) throw std::runtime_error("invalid Construction Yard material");
}
Uint32 word(const Uint8* p) {
    return Uint32(p[0]) | Uint32(p[1])<<8 | Uint32(p[2])<<16 | Uint32(p[3])<<24;
}
// Per time of day: one base plus seekable work and fan deltas. The index
// keeps the 360-frame cycle off the heap. Never accumulate a previous pose.
struct Bank {
    std::ifstream file;
    std::array<Uint32,392> offsets{};
    Bytes base,scratch,patch;
    void open(const fs::path& path) {
        file.open(path,std::ios::binary);
        std::array<Uint8,4+392*4> header{};
        verify(bool(file.read(reinterpret_cast<char*>(header.data()),header.size())) &&
               std::string_view(reinterpret_cast<char*>(header.data()),4)=="CY01");
        for (int i=0;i<392;++i) offsets[i]=word(header.data()+4+i*4);
        verify(offsets.front()==header.size() && offsets[1]==header.size()+17*N &&
               std::is_sorted(offsets.begin(),offsets.end()) && offsets.back()==fs::file_size(path));
        for (int i=1;i<=390;++i) verify(offsets[i+1]-offsets[i]<=34*N);
        base.resize(17*N);
        verify(bool(file.read(reinterpret_cast<char*>(base.data()),std::streamsize(base.size()))));
    }
    void apply(int index,bool fan) {
        const auto n=offsets[index+1]-offsets[index];
        if (!n) return;
        patch.resize(n);
        file.seekg(offsets[index]);
        verify(bool(file.read(reinterpret_cast<char*>(patch.data()),n)));
        for (Uint32 p=0;p<n;) {
            verify(n-p>=8);
            const Uint32 start=word(patch.data()+p),len=word(patch.data()+p+4);
            p+=8;
            const Uint32 capacityBytes=(fan?14:17)*N;
            verify(start<capacityBytes && len<=capacityBytes-start && len<=n-p);
            if (!fan) std::copy_n(patch.data()+p,len,scratch.data()+start);
            else for (Uint32 j=0;j<len;++j) {
                // All three rotors were accumulated as signed integers at
                // import. Only one of the two halves can be nonzero per byte.
                const int at=int(start+j);
                Uint8& value=scratch[at%(7*N)];
                const int d=patch[p+j];
                value=Uint8(std::clamp(value+(at<7*N?d:-d),0,255));
            }
            p+=len;
        }
    }
    const Bytes& sample(YardClock clock) {
        if (!clock.work && !clock.fan) return base;
        scratch=base;
        if (clock.work) apply(clock.work+1,false);
        if (clock.fan) apply(clock.fan+361,true);
        return scratch;
    }
};
struct Key {
    int state,side,night,work,fan;
    bool power;
    float pulse;
    bool operator==(const Key&) const=default;
};
struct Radiance {
    float r=0,g=0,b=0;
    float level() const { return (r+2*g+b)*.25f; }
    Radiance operator+(Radiance v) const { return {r+v.r,g+v.g,b+v.b}; }
    Radiance operator*(float v) const { return {r*v,g*v,b*v}; }
};
// The artist's Power plane includes beam direction, shadows and moving
// occluders. Use it at full resolution for direct light. A short filtered
// copy supplies only the softer coloured light reflected by nearby surfaces.
struct Reflections {
    static constexpr int block=8,side=sizePx/block;
    using Grid=std::array<Radiance,side*side>;
    Grid field{},temp{};
    static void spread(const Grid& input,Grid& output) {
        // Separable triangular kernel. Transpose each pass so both are
        // contiguous reads. The light falls to zero within about 20 world px.
        for (int y=0;y<side;++y) for (int x=0;x<side;++x) {
            Radiance total;
            for (int k=std::max(-8,-x);k<=std::min(8,side-1-x);++k)
                total=total+input[side*y+x+k]*float(9-std::abs(k));
            output[side*x+y]=total*(1.f/81);
        }
    }
    void build(const Bytes& night) {
        for (int y=0;y<side;++y) for (int x=0;x<side;++x) {
            int r=0,g=0,b=0;
            for (int j=0;j<block;++j) for (int k=0;k<block;++k) {
                const int i=(block*y+j)*sizePx+block*x+k;
                const int a=night[4*i+3],p=4*N+3*i;
                r+=a*night[p]; g+=a*night[p+1]; b+=a*night[p+2];
            }
            constexpr float scale=1.f/(255*block*block);
            field[side*y+x]={r*scale,g*scale,b*scale};
        }
        spread(field,temp);
        spread(temp,field);
    }
    Radiance sample(int i) const {
        const float u=std::clamp((float(i%sizePx)+.5f)/block-.5f,0.f,float(side-1));
        const float v=std::clamp((float(i/sizePx)+.5f)/block-.5f,0.f,float(side-1));
        const int x=std::min(int(u),side-2),y=std::min(int(v),side-2);
        auto row=[&](int j) {
            const int k=j*side+x;
            return field[k]*(1-(u-x))+field[k+1]*(u-x);
        };
        return row(y)*(1-(v-y))+row(y+1)*(v-y);
    }
};
struct Frame {
    Key key;
    Image pixels=Image(N);
    Texture sprite;
    void shade(const Bytes& day,const Bytes& night,Reflections& reflected) {
        const float n=key.night/255.f,lamp=lampLevel(n);
        const bool litSurface=key.power && key.night>0;
        if (litSurface) reflected.build(night);
        for (int i=0;i<N;++i) {
            const int a=4*i,b=3*i;
            if (!day[a+3]) { pixels[i]={}; continue; }
            auto mix=[&](int j,float f) { return day[j]+(night[j]-day[j])*f; };
            float shade=n;
            Radiance bounce;
            if (litSurface) {
                const int j=4*N+b;
                const float direct=(night[j]+2*night[j+1]+night[j+2])*.25f;
                const Radiance local=reflected.sample(i);
                const float indirect=local.level();
                // No incident light means no daytime fill. Saturate gently
                // near a lens to keep the metal and weld detail visible.
                shade-=lamp*(.34f*direct/(direct+9)+.32f*indirect/(indirect+7));
                bounce=local*(lamp*9/(20+indirect));
            }
            Pixel p{channel(mix(a,shade)),channel(mix(a+1,shade)),channel(mix(a+2,shade)),day[a+3]};
            p=paint(p,channel(mix(7*N+i,shade)),key.side);
            if (key.state!=2) {
                const float response=std::min(1.f,(p.r+2*p.g+p.b)/184.f);
                auto lit=[&](int j,Uint8 v,float reflectedLight) {
                    // Welding and its negative correction are authored into
                    // the work pose. A blackout cuts only the Power plane.
                    const float main=key.power?mix(4*N+j,lamp):0;
                    const float arc=mix(11*N+j,n)-mix(14*N+j,n);
                    return channel(v+response*reflectedLight+main+key.pulse*night[8*N+j]+arc);
                };
                p.r=lit(b,p.r,bounce.r); p.g=lit(b+1,p.g,bounce.g); p.b=lit(b+2,p.b,bounce.b);
            }
            pixels[i]=p;
        }
    }
};
}
struct YardArt::Pack {
    material::Texture icons[2];
    std::array<float,30> blink{};
    std::array<YardLamp,7> fixed{};
    std::array<YardLights,360> tracks{};
    Reflections reflected;
    Bank bank[3][2];
    std::list<Frame> cache;
    // Only Work can change the silhouette. Keep references from this draw
    // alive even if the colour texture cache rolls over before lighting.
    struct Cutout { int state,work; material::Texture alpha; };
    std::list<Cutout> cutouts;
    material::Image white;
    material::Texture cutout(SDL_Renderer* r,const Key& key) {
        for (const auto& c:cutouts)
            if (c.state==key.state && c.work==key.work) return c.alpha;
        if (cutouts.size()>=8) cutouts.pop_back();
        white.resize(N);
        const auto& pixels=cache.front().pixels;
        for (int i=0;i<N;++i) white[i]={255,255,255,pixels[i].a};
        cutouts.push_front({key.state,key.work,material::texture(r,white,sizePx)});
        return cutouts.front().alpha;
    }
    SDL_Texture* get(SDL_Renderer* r,Key key,YardClock clock) {
        const auto found=std::find_if(cache.begin(),cache.end(),[&](const Frame& f){return f.key==key;});
        if (found!=cache.end()) {
            cache.splice(cache.begin(),cache,found);
            return cache.front().sprite.get();
        }
        if (cache.size()<8) cache.emplace_front();
        else cache.splice(cache.begin(),cache,std::prev(cache.end()));
        auto& f=cache.front();
        f.key=key;
        auto& state=bank[key.state];
        try {
            f.shade(state[0].sample(clock),state[1].sample(clock),reflected);
            if (!f.sprite) f.sprite=material::texture(r,f.pixels,sizePx);
            else verify(SDL_UpdateTexture(f.sprite.get(),nullptr,f.pixels.data(),4*sizePx));
            return f.sprite.get();
        } catch (...) { cache.pop_front(); throw; }
    }
};
void YardArt::load(SDL_Renderer* r,const fs::path& dir) {
    pack.reset();
    try {
        std::ifstream in(dir/"rig.txt");
        if (!in) return;
        in.imbue(std::locale::classic());
        std::string tag;
        verify(bool(in>>tag) && (tag=="Yard-1" || tag=="Yard-2"));
        auto next=std::make_shared<Pack>();
        for (auto& v:next->blink) verify(bool(in>>v) && v>=0 && v<=1);
        auto point=[&](SDL_FPoint& p) {
            verify(bool(in>>p.x>>p.y) && p.x>=0 && p.x<1024 && p.y>=0 && p.y<1024);
            p.x=p.x*extent/1024-half; p.y=p.y*extent/1024-half;
        };
        auto fixture=[&](YardLamp& lamp) {
            point(lamp.lens);
            if (tag=="Yard-2") point(lamp.ground);
            else lamp.ground=lamp.lens;
        };
        for (auto& p:next->fixed) fixture(p);
        for (auto& t:next->tracks) {
            point(t.beacon); fixture(t.crane); point(t.weld);
            verify(bool(in>>t.arc) && t.arc>=0 && t.arc<=1);
        }
        verify(!(in>>tag));
        material::icons(r,dir,next->icons);
        for (int i=0;i<3;++i) {
            const std::string name=i==2?"Ruin":i?"Damaged":"Normal";
            next->bank[i][0].open(dir/(name+"Day.bin"));
            next->bank[i][1].open(dir/(name+"Night.bin"));
        }
        pack=std::move(next);
    } catch (const std::exception& e) { SDL_Log("Yard load failed: %s",e.what()); }
}
bool YardArt::icon(SDL_Renderer* r,float x,float y,int side) const {
    const SDL_FRect dst{x-15,y-15,30,30};
    return pack && SDL_RenderTexture(r,pack->icons[side==1].get(),nullptr,&dst);
}
bool YardArt::draw(SDL_Renderer* r,float x,float y,int side,int state,YardClock clock,float darkness,
                   bool powered,bool flash,bool ghost,std::vector<YardMask>* masks) const {
    if (!pack || state<0 || state>2 || clock.work<0 || clock.work>=360 ||
        clock.fan<0 || clock.fan>=30 || clock.blink<0 || clock.blink>=30) return false;
    if (state==2) clock={};
    const Key key{state,side,material::channel(darkness*255),clock.work,clock.fan,
                  powered && state!=2,state==2?0.f:beacon(clock,darkness)};
    const SDL_FRect dst{x+64-half,y+64-half,extent,extent};
    try {
        auto* t=pack->get(r,key,clock);
        if (darkness>0 && masks && !ghost && !flash) masks->push_back({pack->cutout(r,key),dst});
        SDL_SetTextureAlphaMod(t,ghost?136:flash?160:255);
        SDL_SetTextureBlendMode(t,flash?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND);
        return SDL_RenderTexture(r,t,nullptr,&dst);
    } catch (const std::exception& e) { SDL_Log("Yard frame failed: %s",e.what()); return false; }
}
const std::array<YardLamp,7>& YardArt::lamps() const { return pack->fixed; }
const YardLights& YardArt::lights(YardClock clock) const { return pack->tracks.at(clock.work); }
float YardArt::beacon(YardClock clock,float darkness) const {
    return pack?pack->blink.at(clock.blink)*lampLevel(darkness):0;
}
}
