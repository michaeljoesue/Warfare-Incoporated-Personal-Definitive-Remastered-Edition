#include "yard.hpp"
#include "structure_art.hpp"
#include <algorithm>
#include <cmath>
#ifdef _MSC_VER
#include <execution>
#endif
#include <fstream>
#include <list>
#include <locale>
#include <stdexcept>
#include <string_view>

namespace wi::basin::ui {
YardClock::YardClock(double age,double progress) {
    // Raw CY02 atlas sampler for material inspection. Live playback uses
    // at() below, with independent age and production clocks.
    const GeneratorClock shared(age);
    blink=shared.blink;
    cool=shared.cool;
    fan=int(std::fmod(std::max(0.,age),12.5)*30/12.5+1e-6)%30;
    work=int(std::fmod(std::max(0.,progress),150.)*30/12.5+1e-6)%360;
}
YardClock YardClock::at(const World& w,const Actor& a,float subTick) {
    YardClock clock(double(w.ticks-a.born)+subTick);
    const auto frames=[](double ticks) { return int(ticks*30/12.5+1e-6); };
    if (a.yard.ready>=0) {
        clock.work=a.yard.returning(frames(w.ticks-a.yard.ready+double(subTick)));
        clock.lift=clock.work>=150 && clock.work<270;
    } else if (a.n && a.work<duration(a.queue[0])*100) {
        const int kind=a.queue[0],full=duration(kind)*100,step=w.constructionPace(a.side);
        const int next=int(std::int64_t(cost(kind))*std::min(full,a.work+step)/full)-a.paid;
        clock.stalled=!a.enabled || !step || w.team[a.side].credits<next;
        const double paid=(a.work+(clock.stalled?0.:double(subTick)*step))/100.;
        clock.work=YardCycle::working(frames(paid-a.yard.delay));
    }
    return clock;
}
namespace {
namespace fs=std::filesystem;
using namespace material;
constexpr int sizes[]={1024,512,256};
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
    // CY02's CoolMask is independent of the moving work and fan planes.
    std::vector<float> gate;
    const std::vector<float>& gateGlow(int size) {
        if (gate.empty()) gate=entranceGlow(size,256,extent,[&](int p){return base[20*count+p];});
        return gate;
    }
    struct Range { Uint32 first,end; };
    std::vector<Range> changed;
    // Restore only the touched runs before seeking to another pose. A full
    // T24 day/night reset otherwise copies 42 MiB every animation sample.
    void touch(Uint32 first,Uint32 len) {
        if (!len) return;
        if (!changed.empty() && first>=changed.back().first && first<=changed.back().end+256)
            changed.back().end=std::max(changed.back().end,first+len);
        else changed.push_back({first,first+len});
    }
    int count=0;
    void open(const fs::path& path,int size) {
        count=size*size;
        const int bytes=21*count;
        file.open(path,std::ios::binary);
        std::array<Uint8,4+392*4> header{};
        verify(bool(file.read(reinterpret_cast<char*>(header.data()),header.size())) &&
               std::string_view(reinterpret_cast<char*>(header.data()),4)=="CY02");
        for (int i=0;i<392;++i) offsets[i]=word(header.data()+4+i*4);
        verify(offsets.front()==header.size() && offsets[1]==header.size()+bytes &&
               std::is_sorted(offsets.begin(),offsets.end()) && offsets.back()==fs::file_size(path));
        for (int i=1;i<=390;++i) verify(offsets[i+1]-offsets[i]<=Uint32(2*bytes));
        // Defer the large day and night planes until that tier is visible.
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
            const Uint32 capacityBytes=fan?Uint32(14*count):Uint32(base.size());
            verify(start<capacityBytes && len<=capacityBytes-start && len<=n-p);
            if (!fan) {
                touch(start,len);
                std::copy_n(patch.data()+p,len,scratch.data()+start);
            } else {
                // A run may straddle the two signed planes. Split it once,
                // rather than dividing for every channel of every fan.
                const Uint32 plane=7*count;
                const Uint32 positive=start<plane?std::min(plane-start,len):0;
                touch(start,positive);
                for (Uint32 j=0;j<positive;++j)
                    scratch[start+j]=Uint8(std::min(255,scratch[start+j]+patch[p+j]));
                if (positive<len) {
                    const Uint32 offset=start+positive-plane;
                    touch(offset,len-positive);
                    for (Uint32 j=0;j<len-positive;++j)
                        scratch[offset+j]=Uint8(std::max(0,scratch[offset+j]-patch[p+positive+j]));
                }
            }
            p+=len;
        }
    }
    const Bytes& seek(YardClock clock) {
        if (base.empty()) {
            Bytes pixels(offsets[1]-offsets[0]);
            file.seekg(offsets[0]);
            verify(bool(file.read(reinterpret_cast<char*>(pixels.data()),std::streamsize(pixels.size()))));
            base.swap(pixels);
        }
        if (!clock.work && !clock.fan) return base;
        if (scratch.empty()) scratch=base;
        for (const auto& span:changed)
            std::copy_n(base.data()+span.first,span.end-span.first,scratch.data()+span.first);
        changed.clear();
        if (clock.work) apply(clock.work+1,false);
        if (clock.fan) apply(clock.fan+361,true);
        return scratch;
    }

    // T45 bakes the blue-white arc into Off, Power and the colour mask.
    // Keep a small, unlit material sample for the current pass. Never replace
    // the complete crane pose, fan phase, silhouette or unrelated lights.
    struct Material { Pixel body,power; Uint8 team; };
    std::vector<Material> clean;
    int source=-1,left=0,top=0,width=0;
    const Bytes& sample(YardClock clock,int size,const std::array<YardLights,360>& track) {
        const int ref=clock.unlitPose();
        if (ref==clock.work) return seek(clock);
        const auto spot=track[clock.work].weld;
        const float scale=size/extent;
        const float cx=(spot.x+half)*scale,cy=(spot.y+half)*scale;
        constexpr float reach=17.f;
        const int x0=std::max(0,int(cx-reach*scale)),x1=std::min(size,int(cx+reach*scale)+1);
        const int y0=std::max(0,int(cy-reach*scale)),y1=std::min(size,int(cy+reach*scale)+1);
        if (source!=ref) {
            YardClock quiet;
            quiet.work=ref;
            const auto& background=seek(quiet);
            // Allow the tip to travel along the seam without another seek.
            const int margin=int(3*scale)+1;
            left=std::max(0,x0-margin);
            top=std::max(0,y0-margin);
            width=std::min(size,x1+margin)-left;
            const int rows=std::min(size,y1+margin)-top;
            clean.resize(width*rows);
            for (int y=0;y<rows;++y) for (int x=0;x<width;++x) {
                const int i=(top+y)*size+left+x,p=4*count+3*i;
                clean[y*width+x]={{background[4*i],background[4*i+1],background[4*i+2],255},
                                  {background[p],background[p+1],background[p+2],255},background[7*count+i]};
            }
            source=ref;
        }
        seek(clock);
        verify(x0>=left && x1<=left+width && y0>=top && (y1-top)*width<=int(clean.size()));
        // A pack with actual signed weld planes already has clean base pixels.
        for (const auto& run:changed)
            if (run.first<17u*count && run.end>11u*count) return scratch;
        for (int y=y0;y<y1;++y) {
            const int start=y*size+x0;
            touch(7*count+start,x1-x0);
            if (clock.suppressArc()) {
                touch(4*start,4*(x1-x0));
                touch(4*count+3*start,3*(x1-x0));
            }
            for (int x=x0;x<x1;++x) {
                const float dx=(x+.5f-cx)/scale,dy=(y+.5f-cy)/scale;
                const float d2=dx*dx+dy*dy;
                if (d2>=reach*reach) continue;
                const int i=y*size+x;
                const auto& dry=clean[(y-top)*width+x-left];
                auto& mask=scratch[7*count+i];
                if (!clock.suppressArc()) {
                    // White-hot metal has no faction dye. In the fringe only
                    // retain paint that was already present before the flash.
                    const float metal=std::clamp((d2-49.f)/72.f,0.f,1.f);
                    mask=channel(metal*std::min(mask,dry.team));
                    continue;
                }
                const float blend=std::min(1.f,(reach*reach-d2)/(reach*reach-100.f));
                auto restore=[&](Uint8& value,Uint8 unlit) {
                    value=channel(value+(unlit-value)*blend);
                };
                restore(mask,dry.team);
                auto rgb=[&](int p,Pixel color) {
                    restore(scratch[p],color.r); restore(scratch[p+1],color.g); restore(scratch[p+2],color.b);
                };
                rgb(4*i,dry.body);
                rgb(4*count+3*i,dry.power);
            }
        }
        return scratch;
    }
};
struct Key {
    int state,side,night,work,fan,level;
    bool power,suppressArc;
    float pulse,cold;
    bool operator==(const Key&) const=default;
};
struct Frame {
    Key key;
    Image pixels;
    Texture sprite;
    // All three source sizes cover the same 144 world pixels. Keep the
    // physical reflection radius constant with a 64 by 64 light field.
    template<int sizePx,int block>
    void shade(const Bytes& day,const Bytes& night,Reflections<sizePx,block>& reflected,
               const std::vector<float>& gateDay,const std::vector<float>& gateNight) {
        constexpr int N=sizePx*sizePx;
        pixels.resize(N);
        const float n=key.night/255.f,lamp=lampLevel(n);
        const bool litSurface=key.power && key.night>0;
        auto incident=[&](int i) {
            const int p=4*N+3*i;
            return Pixel{night[p],night[p+1],night[p+2],night[4*i+3]};
        };
        if (litSurface) reflected.build(incident);
        auto shadePixel=[&](int i) {
            const int a=4*i,b=3*i;
            if (!day[a+3]) { pixels[i]={}; return; }
            auto mix=[&](int j,float f) { return day[j]+(night[j]-day[j])*f; };
            const auto light=litSurface?illuminate(n,lamp,incident(i),reflected.sample(i)):SurfaceLight{n,{}};
            const auto& [shade,bounce]=light;
            Pixel p{channel(mix(a,shade)),channel(mix(a+1,shade)),channel(mix(a+2,shade)),day[a+3]};
            p=paint(p,channel(mix(7*N+i,shade)),key.side);
            if (key.state!=2) {
                const float response=reflectance(p);
                float halo=0,cover=0;
                if (key.cold>0) {
                    // Warm work lights sit behind the two cyan lenses. Suppress
                    // their overlap only on the glass, during the pulse.
                    cover=key.cold*mix(20*N+i,n)*(.85f/255);
                    if (p.a==255) {
                        constexpr int stride=sizePx/256;
                        const int at=(i/sizePx/stride)*256+(i%sizePx)/stride;
                        halo=key.cold*entranceGain(lamp)*response*(gateDay[at]+(gateNight[at]-gateDay[at])*n);
                    }
                }
                auto lit=[&](int j,Uint8 v,float reflectedLight,float tint) {
                    // Welding and its negative correction are authored into
                    // the work pose. Keep both independent of the gate pulse.
                    const float main=key.power?(1-cover)*mix(4*N+j,lamp):0;
                    const float arc=key.suppressArc?0.f:mix(11*N+j,n)-mix(14*N+j,n);
                    const float door=key.cold>0?key.cold*mix(17*N+j,n):0;
                    return channel(v+response*reflectedLight+main+key.pulse*night[8*N+j]+arc+door+halo*tint);
                };
                p.r=lit(b,p.r,bounce.r,entranceTint.r);
                p.g=lit(b+1,p.g,bounce.g,entranceTint.g);
                p.b=lit(b+2,p.b,bounce.b,entranceTint.b);
            }
            pixels[i]=p;
        };
#ifdef _MSC_VER
        // The MSVC parallel algorithms use the Windows thread pool. Workers
        // read immutable material planes and write disjoint rows. SDL upload
        // stays on the renderer thread after the whole frame is ready.
        if constexpr (sizePx>=512) {
            static constexpr auto bands=[] {
                std::array<int,64> result{};
                for (int i=0;i<64;++i) result[i]=i;
                return result;
            }();
            std::for_each(std::execution::par,bands.begin(),bands.end(),[&](int band) {
                for (int i=band*(N/64);i<(band+1)*(N/64);++i) shadePixel(i);
            });
            return;
        }
#endif
        for (int i=0;i<N;++i) shadePixel(i);
    }
};
}
struct YardArt::Pack {
    std::array<float,30> blink{};
    std::array<YardLamp,7> fixed{};
    std::array<YardLights,360> tracks{};
    std::array<float,GeneratorClock::coolPeriod> cold{};
    Reflections<1024,16> large;
    Reflections<512> medium;
    Reflections<256,4> small;
    Bank bank[3][3][2];
    std::list<Frame> cache;
    // Only Work can change the silhouette. Keep references from this draw
    // alive even if the colour texture cache rolls over before lighting.
    struct Cutout { int state,work,level; material::Texture alpha; };
    std::list<Cutout> cutouts;
    material::Texture cutout(SDL_Renderer* r,const Key& key) {
        for (const auto& c:cutouts)
            if (c.state==key.state && c.work==key.work && c.level==key.level) return c.alpha;
        if (cutouts.size()>=8) cutouts.pop_back();
        cutouts.push_front({key.state,key.work,key.level,material::silhouette(r,cache.front().pixels,sizes[key.level])});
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
        if (f.sprite && f.key.level!=key.level) f.sprite.reset();
        f.key=key;
        const int sizePx=sizes[key.level];
        auto& state=bank[key.level][key.state];
        try {
            const auto& day=state[0].sample(clock,sizePx,tracks);
            const auto& night=state[1].sample(clock,sizePx,tracks);
            const auto& gateDay=state[0].gateGlow(sizePx);
            const auto& gateNight=state[1].gateGlow(sizePx);
            if (key.level==0) f.shade(day,night,large,gateDay,gateNight);
            else if (key.level==1) f.shade(day,night,medium,gateDay,gateNight);
            else f.shade(day,night,small,gateDay,gateNight);
            if (!f.sprite) f.sprite=material::texture(r,f.pixels,sizePx);
            else verify(SDL_UpdateTexture(f.sprite.get(),nullptr,f.pixels.data(),4*sizePx));
            return f.sprite.get();
        } catch (...) { cache.pop_front(); throw; }
    }
};
void YardArt::load(const fs::path& dir) {
    pack.reset();
    try {
        std::ifstream in(dir/"rig.txt");
        if (!in) return;
        in.imbue(std::locale::classic());
        std::string tag;
        verify(bool(in>>tag) && tag=="Yard-T24");
        auto next=std::make_shared<Pack>();
        for (auto& v:next->blink) verify(bool(in>>v) && v>=0 && v<=1);
        {
            for (int i=0;i<GeneratorClock::coolPulse+GeneratorClock::coolGap;++i) {
                auto& gain=next->cold[i];
                verify(bool(in>>gain) && gain>=0 && gain<=1 && (gain>0)==(i<GeneratorClock::coolPulse));
            }
        }
        auto point=[&](SDL_FPoint& p) {
            verify(bool(in>>p.x>>p.y) && p.x>=0 && p.x<1024 && p.y>=0 && p.y<1024);
            p.x=p.x*extent/1024-half; p.y=p.y*extent/1024-half;
        };
        auto fixture=[&](YardLamp& lamp) {
            point(lamp.lens);
            point(lamp.ground);
        };
        for (auto& p:next->fixed) fixture(p);
        for (auto& t:next->tracks) {
            point(t.beacon); fixture(t.crane); point(t.weld);
            verify(bool(in>>t.arc) && t.arc>=0 && t.arc<=1);
        }
        verify(!(in>>tag));
        for (int level=0;level<3;++level) {
            const std::string size=std::to_string(sizes[level]);
            const auto root=dir/(size+"x"+size);
            for (int i=0;i<3;++i) {
                const std::string name=i==2?"Ruin":i?"Damaged":"Normal";
                auto& state=next->bank[level][i];
                state[0].open(root/(name+"Day.bin"),sizes[level]);
                state[1].open(root/(name+"Night.bin"),sizes[level]);
            }
        }
        pack=std::move(next);
    } catch (const std::exception& e) { SDL_Log("Yard load failed: %s",e.what()); }
}
float YardArt::entrance(YardClock clock,int state,bool powered) const {
    return pack && powered && (state==0 || state==1)?pack->cold.at(clock.cool):0.f;
}
bool YardArt::draw(SDL_Renderer* r,float x,float y,int side,int state,YardClock clock,float darkness,
                   bool powered,bool flash,bool ghost,std::vector<NightMask>* masks) const {
    if (!pack || state<0 || state>2 || clock.work<0 || clock.work>=360 ||
        clock.fan<0 || clock.fan>=30 || clock.blink<0 || clock.blink>=30 ||
        clock.cool<0 || clock.cool>=GeneratorClock::coolPeriod) return false;
    if (state==2) clock={};
    const int level=material::tier(r,extent,256);
    const Key key{state,side,material::channel(darkness*255),clock.work,clock.fan,level,
                  powered && state!=2,clock.suppressArc(),state==2?0.f:beacon(clock,darkness),entrance(clock,state,powered)};
    const SDL_FRect dst{x+64-half,y+64-half,extent,extent};
    try {
        auto* t=pack->get(r,key,clock);
        if (darkness>0 && masks && !ghost && !flash) masks->push_back({pack->cutout(r,key),dst,buildFade});
        SDL_SetTextureAlphaMod(t,Uint8((ghost?136:flash?160:255)*buildFade));
        SDL_SetTextureBlendMode(t,flash?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND);
        return SDL_RenderTexture(r,t,nullptr,&dst);
    } catch (const std::exception& e) { SDL_Log("Yard frame failed: %s",e.what()); return false; }
}
const std::array<YardLamp,7>& YardArt::lamps() const { return pack->fixed; }
YardLights YardArt::lights(YardClock clock) const {
    auto result=pack->tracks.at(clock.work);
    if (clock.suppressArc()) result.arc=0;
    return result;
}
float YardArt::beacon(YardClock clock,float darkness) const {
    return pack?pack->blink.at(clock.blink)*lampLevel(darkness):0;
}
}
