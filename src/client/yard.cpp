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
#include <optional>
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
        clock.half=int((w.ticks-a.yard.ready+double(subTick))*4.8+2e-6)%2;
        clock.lift=clock.work>=150 && clock.work<270;
    } else if (a.n && a.work<duration(a.queue[0])*100) {
        const int kind=a.queue[0],full=duration(kind)*100,step=w.constructionPace(a.side);
        const int next=int(std::int64_t(cost(kind))*std::min(full,a.work+step)/full)-a.paid;
        clock.stalled=!a.enabled || !step || w.team[a.side].credits<next;
        const double paid=(a.work+(clock.stalled?0.:double(subTick)*step))/100.;
        clock.work=YardCycle::working(frames(paid-a.yard.delay));
        clock.half=int(std::max(0.,paid-a.yard.delay)*4.8+2e-6)%2;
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
// A pixel rectangle, empty when x0>=x1.
struct Box {
    int x0=0,y0=0,x1=0,y1=0;
    bool empty() const { return x0>=x1 || y0>=y1; }
    Box operator|(const Box& o) const {
        if (empty()) return o;
        if (o.empty()) return *this;
        return {std::min(x0,o.x0),std::min(y0,o.y0),std::max(x1,o.x1),std::max(y1,o.y1)};
    }
    Box grown(int by,int size) const {
        if (empty()) return *this;
        return {std::max(0,x0-by),std::max(0,y0-by),std::min(size,x1+by),std::min(size,y1+by)};
    }
};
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
    // The material planes: colour and alpha, power light, team mask,
    // beacon, weld arc and its correction, door light, then the cool mask.
    static constexpr std::array<std::pair<int,int>,8> planes{{{0,4},{4,3},{7,1},{8,3},{11,3},{14,3},{17,3},{20,1}}};
    // The pixels that differ from the base pose now, from the touched runs.
    Box deviation(int size) const {
        Box box;
        auto pixels=[&](Uint32 first,Uint32 last) {
            const int y0=int(first)/size,y1=int(last)/size;
            box=box|(y0==y1?Box{int(first)%size,y0,int(last)%size+1,y0+1}:Box{0,y0,size,y1+1});
        };
        const Uint32 n=Uint32(count);
        for (const auto& run:changed) {
            if (run.end<=run.first) continue;
            for (const auto& [start,stride]:planes) {
                const Uint32 lo=Uint32(start)*n,hi=lo+Uint32(stride)*n;
                const Uint32 a=std::max(run.first,lo),b=std::min(run.end,hi);
                if (a<b) pixels((a-lo)/stride,(b-1-lo)/stride);
            }
        }
        return box;
    }
    // Where a plane of the base pose is lit at all.
    Box lit(int plane,int size) const {
        const auto stride=std::find_if(planes.begin(),planes.end(),[&](auto& p){return p.first==plane;})->second;
        Box box;
        for (int i=0;i<count;++i) for (int k=0;k<stride;++k)
            if (base[plane*count+stride*i+k]) { box=box|Box{i%size,i/size,i%size+1,i/size+1}; break; }
        return box;
    }
    std::optional<Box> beaconBox,doorBox,dayDoorBox;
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
    // Where this pose differs from the base pose, in source pixels.
    Box pose;
    // All three source sizes cover the same 144 world pixels. Keep the
    // physical reflection radius constant with a 64 by 64 light field.
    template<int sizePx,int block>
    void shade(const Bytes& day,const Bytes& night,Reflections<sizePx,block>& reflected,
               const std::vector<float>& gateDay,const std::vector<float>& gateNight,Box area,bool dayOnly) {
        constexpr int N=sizePx*sizePx;
        pixels.resize(N);
        const float n=key.night/255.f,lamp=lampLevel(n);
        const bool litSurface=key.power && key.night>0;
        auto incident=[&](int i) {
            const int p=4*N+3*i;
            return Pixel{night[p],night[p+1],night[p+2],night[4*i+3]};
        };
        if (litSurface) reflected.build(incident);
        auto shadePixel=[&]<bool sunlight>(int i) {
            const int a=4*i,b=3*i;
            if (!day[a+3]) { pixels[i]={}; return; }
            auto mix=[&](int j,float f) {
                if constexpr (sunlight) return float(day[j]);
                return day[j]+(night[j]-day[j])*f;
            };
            const auto light=!sunlight && litSurface?illuminate(n,lamp,incident(i),reflected.sample(i)):SurfaceLight{n,{}};
            const auto& [shade,bounce]=light;
            auto color=[&](int j) {
                if constexpr (sunlight) return day[j];
                return channel(mix(j,shade));
            };
            Pixel p{color(a),color(a+1),color(a+2),day[a+3]};
            if (const auto mask=color(7*N+i)) p=paint(p,mask,key.side);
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
                        const float glow=sunlight?gateDay[at]:gateDay[at]+(gateNight[at]-gateDay[at])*n;
                        halo=key.cold*entranceGain(lamp)*response*glow;
                    }
                }
                auto lit=[&](int j,Uint8 v,float reflectedLight,float tint) {
                    // Welding and its negative correction are authored into
                    // the work pose. Keep both independent of the gate pulse.
                    const float main=key.power?(1-cover)*mix(4*N+j,lamp):0;
                    const float arc=key.suppressArc?0.f:mix(11*N+j,n)-mix(14*N+j,n);
                    const float door=key.cold>0?key.cold*mix(17*N+j,n):0;
                    if constexpr (sunlight) return channel(v+main+arc+door+halo*tint);
                    return channel(v+response*reflectedLight+main+key.pulse*night[8*N+j]+arc+door+halo*tint);
                };
                p.r=lit(b,p.r,bounce.r,entranceTint.r);
                p.g=lit(b+1,p.g,bounce.g,entranceTint.g);
                p.b=lit(b+2,p.b,bounce.b,entranceTint.b);
            }
            pixels[i]=p;
        };
        auto row=[&](int y) {
            if (dayOnly) {
                for (int x=area.x0;x<area.x1;++x) shadePixel.template operator()<true>(y*sizePx+x);
            } else {
                for (int x=area.x0;x<area.x1;++x) shadePixel.template operator()<false>(y*sizePx+x);
            }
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
            const int rows=area.y1-area.y0;
            std::for_each(std::execution::par,bands.begin(),bands.end(),[&](int band) {
                for (int y=area.y0+band*rows/64;y<area.y0+(band+1)*rows/64;++y) row(y);
            });
            return;
        }
#endif
        for (int y=area.y0;y<area.y1;++y) row(y);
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
    // Off for the comparison test: recompose every pixel of every frame.
    bool partial=true,optimized=true;
    SDL_Texture* get(SDL_Renderer* r,Key key,YardClock clock) {
        const auto found=std::find_if(cache.begin(),cache.end(),[&](const Frame& f){return f.key==key;});
        if (found!=cache.end()) {
            cache.splice(cache.begin(),cache,found);
            return cache.front().sprite.get();
        }
        // The same yard's last frame differs only where the crane, the fan,
        // the beacon or the door light moved. Recompose just that area.
        auto same=[&](const Frame& f) {
            const auto& k=f.key;
            return f.sprite && k.state==key.state && k.side==key.side && k.night==key.night && k.level==key.level &&
                   k.power==key.power && k.suppressArc==key.suppressArc;
        };
        const auto previous=partial?std::find_if(cache.begin(),cache.end(),same):cache.end();
        const bool reuse=previous!=cache.end();
        if (reuse) cache.splice(cache.begin(),cache,previous);
        else if (cache.size()<8) cache.emplace_front();
        else cache.splice(cache.begin(),cache,std::prev(cache.end()));
        auto& f=cache.front();
        if (f.sprite && f.key.level!=key.level) f.sprite.reset();
        const Key before=f.key;
        f.key=key;
        const int sizePx=sizes[key.level];
        auto& state=bank[key.level][key.state];
        try {
            const auto& day=state[0].sample(clock,sizePx,tracks);
            // At full daylight all blend weights are zero. The beacon uses
            // unquantized darkness, so check its actual amplitude as well.
            const bool dayOnly=optimized && partial && !key.night && key.pulse==0;
            const auto& night=dayOnly?day:state[1].sample(clock,sizePx,tracks);
            const auto& gateDay=state[0].gateGlow(sizePx);
            const auto& gateNight=dayOnly?gateDay:state[1].gateGlow(sizePx);
            Box pose=state[0].deviation(sizePx);
            if (!dayOnly) pose=pose|state[1].deviation(sizePx);
            Box area{0,0,sizePx,sizePx};
            if (reuse) {
                area=pose|f.pose;
                // spread() transposes between passes: the support is eight
                // blocks on each axis, plus one for the changed block and
                // one for bilinear interpolation. Neither the beacon nor
                // the door is an input to the reflected power field.
                const int block=sizePx/64;
                const bool reflect=key.power && key.night>0;
                if (reflect && optimized) area=area.grown(block*10,sizePx);
                if (before.pulse!=key.pulse) {
                    if (!state[1].beaconBox) state[1].beaconBox=state[1].lit(8,sizePx);
                    area=area|*state[1].beaconBox|pose|f.pose;
                }
                if (before.cold!=key.cold) {
                    auto& door=dayOnly?state[0].dayDoorBox:state[0].doorBox;
                    if (!door) {
                        // The gate glow is sampled at 256 across every tier.
                        Box glow;
                        const int stride=sizePx/256;
                        for (int i=0;i<256*256;++i) if (gateDay[i]>0 || gateNight[i]>0)
                            glow=glow|Box{(i%256)*stride,(i/256)*stride,(i%256+1)*stride,(i/256+1)*stride};
                        door=state[0].lit(17,sizePx)|state[0].lit(20,sizePx)|glow;
                        if (!dayOnly) door=*door|state[1].lit(17,sizePx)|state[1].lit(20,sizePx);
                    }
                    area=area|*door;
                }
                if (reflect && !optimized) area=area.grown(block*18,sizePx);
            }
            f.pose=pose;
            if (!area.empty()) {
                if (key.level==0) f.shade(day,night,large,gateDay,gateNight,area,dayOnly);
                else if (key.level==1) f.shade(day,night,medium,gateDay,gateNight,area,dayOnly);
                else f.shade(day,night,small,gateDay,gateNight,area,dayOnly);
            }
            if (!f.sprite) f.sprite=material::texture(r,f.pixels,sizePx);
            else if (!area.empty()) {
                const SDL_Rect rect{area.x0,area.y0,area.x1-area.x0,area.y1-area.y0};
                verify(SDL_UpdateTexture(f.sprite.get(),&rect,f.pixels.data()+area.y0*sizePx+area.x0,4*sizePx));
            }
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
#ifdef WI_FRONT_TEST
void YardArt::referenceUpdates(bool reference) {
    if (pack) { pack->optimized=!reference; pack->cache.clear(); }
}
#endif
void YardArt::recomposeAll(bool all) { if (pack) pack->partial=!all; }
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
