#include "daylight.hpp"
#include "wi/match.hpp"
#include "structure_art.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <list>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <cstring>

namespace wi::basin::ui {
GeneratorClock::GeneratorClock(double age) {
    // 25 simulation ticks are two seconds. Deriving all indices from age
    // avoids drift at fractional speeds, after a pause or when seeking a replay.
    const double cycle=std::fmod(std::max(0.,age),25.);
    // Rotor.json contains one 60-frame revolution at 30 fps (30 rpm).
    const int sample=int(cycle*30/12.5+1e-6)%60;
    rotor=sample;
    // Entrance lamps play the six artist samples once, then stay dark
    // for four 8-frame gaps. This period must not restart at a fan wrap.
    cool=int(std::fmod(std::max(0.,age)*30/12.5,coolPeriod)+1e-6)%coolPeriod;
    // The red pulse straddles sample zero. Hold the dark midpoint for
    // one extra second so the rise and fall keep their original duration.
    blink=sample<45?std::min(sample,15):sample-30;
}
namespace material {
namespace fs=std::filesystem;
static_assert(sizeof(Pixel)==4);
constexpr int canvas=512, sizePx=canvas/2;
constexpr float extent=74,half=extent/2;
static_assert(spec[generator].w==2 && spec[generator].h==2);
void verify(bool ok) {
    if (!ok) throw std::runtime_error("invalid structure pack or texture");
}
std::string readFile(const fs::path& file) {
    const auto n=fs::file_size(file);
    verify(n && n<=16*1024*1024);
    std::string raw(std::size_t(n),'\0');
    verify(bool(std::ifstream(file,std::ios::binary).read(raw.data(),std::streamsize(n))));
    return raw;
}
// Keep native bytes until after replacement and tinting. In particular RGB8
// lamp indices are data, not colours to average or sample with a texture filter.
Image picture(const fs::path& file,int w=canvas,int h=canvas) {
    const auto raw=readFile(file);
    auto dim=[&](int n){return raw[n] || raw[n+1]?0:int(Uint8(raw[n+2]))*256+Uint8(raw[n+3]);};
    verify(raw.size()>=33 && raw.starts_with("\x89PNG\r\n\x1a\n") && !raw.compare(12,4,"IHDR") &&
           dim(16)==w && dim(20)==h);
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
    auto* io=SDL_IOFromConstMem(raw.data(),raw.size());
    Surface src(io?SDL_LoadPNG_IO(io,true):nullptr,SDL_DestroySurface);
    verify(src && src->w==w && src->h==h);
    src.reset(SDL_ConvertSurface(src.get(),SDL_PIXELFORMAT_RGBA32));
    verify(bool(src));
    Image out(w*h);
    for (int y=0;y<h;++y)
        std::memcpy(out.data()+y*w,static_cast<const Uint8*>(src->pixels)+y*src->pitch,4*w);
    return out;
}
Texture texture(SDL_Renderer* r,const Image& pixels,int size) {
    Texture t(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,size,size),SDL_DestroyTexture);
    verify(t && SDL_UpdateTexture(t.get(),nullptr,pixels.data(),4*size) &&
        SDL_SetTextureBlendMode(t.get(),SDL_BLENDMODE_BLEND) && SDL_SetTextureScaleMode(t.get(),SDL_SCALEMODE_LINEAR));
    return t;
}
Texture silhouette(SDL_Renderer* r,const Image& pixels,int size) {
    Image white(pixels.size());
    for (std::size_t i=0;i<pixels.size();++i) white[i]={255,255,255,pixels[i].a};
    return texture(r,white,size);
}
Uint8 channel(float x) { return Uint8(std::clamp(x+.5f,0.f,255.f)); }
Pixel paint(Pixel p,Uint8 mask,int side) {
    if (side>0 && side<maxSides && mask && p.b>p.r && p.b>p.g) {
        const float t=mask/255.f,c=std::min(float(p.b-p.r),1.85f*(p.b-p.g)),z=p.b-c;
        const float red=side==3?z+.7f*c:p.b;
        const float green=z+c*(side==2?.72f:side==3?.19f:.075f);
        const float blue=side==3?p.b:z+c*.065f;
        p.r=channel(p.r+t*(red-p.r));
        p.g=channel(p.g+t*(green-p.g));
        p.b=channel(p.b+t*(blue-p.b));
    }
    if (side>=paintBase && side<paintEnd && mask && p.b>p.r && p.b>p.g) {
        const auto rgb=palette[side-paintBase];
        const float t=mask/255.f,c=std::min(float(p.b-p.r),1.85f*(p.b-p.g)),base=p.b-c;
        auto mix=[&](int shift,Uint8 old) {
            return channel(old+t*(base+c*((rgb>>shift)&255)/255.f-old));
        };
        p.r=mix(16,p.r); p.g=mix(8,p.g); p.b=mix(0,p.b);
    }
    if (side==paintEnd) p.r=p.g=p.b=Uint8((p.r+2*p.g+p.b+200)/6);
    return p;
}
}
using namespace material;
namespace {
struct Patch {
    Image pixels;
    int stride=0,width=0,x=0,y=0,w=0,h=0;
    std::array<int,60> start{};
    void load(std::istream& in,const fs::path& path,int size) {
        stride=size;
        int rows=0;
        verify(bool(in>>width>>rows>>x>>y>>w>>h));
        verify(width>0 && rows>0 && width<=4096 && rows<=4096 && w>0 && h>0 &&
               w<=size && h<=size && x>=0 && y>=0 && x<=size-w && y<=size-h);
        for (auto& offset:start) {
            int u,v;
            verify(bool(in>>u>>v) && u>=0 && v>=0 && u<=width-w && v<=rows-h);
            offset=v*width+u;
        }
        pixels=picture(path/"0000.png",width,rows);
    }
    int index(int p) const {
        if (!stride) return -1;
        const int i=p%stride-x,j=p/stride-y;
        return i>=0 && j>=0 && i<w && j<h?j*width+i:-1;
    }
    Pixel sample(const Image& base,int p,int frame) const {
        // Replace even transparent and zero pixels. Never blend patches over
        // the previous blade position or reuse the other track's rectangle.
        const int offset=index(p);
        return offset<0?base[p]:pixels[start[frame]+offset];
    }
};
struct Phase {
    Image off,power,emissive,team,cool;
    Patch blades,current,light;
    void load(std::istream& in,const fs::path& path,int size,bool moving,bool entrance) {
        off=picture(path/"Off.png",size,size);
        team=picture(path/"TeamColor.png",size,size);
        power=picture(path/"Power.png",size,size);
        if (entrance) {
            cool=picture(path/"Cool.png",size,size);
            // The 52-degree export splits each indicator across Power and Cool.
            // Preserve their combined peak, but give the pulse exclusive control
            // of these pixels before building the steady reflected-light field.
            for (int p=0;p<size*size;++p) {
                auto& lens=cool[p];
                if (!lens.r && !lens.g && !lens.b) continue;
                auto& main=power[p];
                lens={channel(float(lens.r+main.r)),channel(float(lens.g+main.g)),channel(float(lens.b+main.b)),255};
                main={0,0,0,255};
            }
        }
        if (!moving) return;
        const auto root=path/"Sheets"/"Rotor";
        blades.load(in,root/"Off",size);
        current.load(in,root/"Power",size);
        light.load(in,root/"Emissive",size);
        if (size==canvas) emissive=picture(path/"Emissive.png");
    }
};
struct Key {
    int state,side,night,level;
    bool powered,reflections;
    bool operator==(const Key&) const=default;
};
struct Pose {
    int rotor;
    float pulse,cold;
    bool operator==(const Pose&) const=default;
};
struct Frame {
    Key key;
    Pose pose{};
    Image pixels;
    Texture sprite;
};
struct Sheet {
    Phase day,night;
    Image beacon;
    int size=0;
    std::vector<int> animated;
    Texture cutout;
    int reference(int p) const {
        const int step=canvas/size;
        return ((p/size)*step+step/2)*canvas+(p%size)*step+step/2;
    }
};
struct Layers {
    Sheet sheets[3];
    Reflections<canvas> local;
    std::vector<float> reflected,doorDay,doorNight;
    std::vector<GeneratorLamp> points;
    static int fieldIndex(int p) { return (p/canvas/2)*sizePx+(p%canvas/2); }
    void load(std::istream& in,const fs::path& path,int lamps,const fs::path& weights,int level,bool entrance) {
        auto& sheet=sheets[level];
        const int size=sheet.size=canvas>>level;
        if (lamps) for (int i=0;i<lamps+2;++i) {
            std::string tint;
            float x,y;
            verify(bool(in>>tint>>x>>y) && x>=0 && x<size && y>=0 && y<size);
            verify(i<lamps?(tint=="ice" || tint=="amber"):tint=="signal");
            const auto tone=tint=="signal"?GeneratorLamp::signal:tint=="ice"?GeneratorLamp::ice:GeneratorLamp::amber;
            const bool foot=i==lamps-2 || i==lamps-1;
            verify(!foot || tone==GeneratorLamp::amber);
            // R21 lists the two pulsed indicators immediately before the feet.
            const bool indicator=entrance && (i==lamps-4 || i==lamps-3);
            verify(!indicator || tone==GeneratorLamp::ice);
            if (!level) points.push_back({tone,foot,indicator,x*extent/size-half,y*extent/size-half,0,{}});
            else verify(points[i].tint==tone && std::abs(points[i].x-(x*extent/size-half))<.1f &&
                        std::abs(points[i].y-(y*extent/size-half))<.1f);
        }
        auto& day=sheet.day;
        auto& night=sheet.night;
        day.load(in,path/"Day",size,lamps!=0,entrance);
        night.load(in,path/"Night",size,lamps!=0,entrance);
        sheet.beacon=picture(path/"Night"/"Beacon.png",size,size);
        if (!lamps) return;
        // All scales use one set of world-space fixtures and the same
        // reflected-light field, sampled at the centre of each texel.
        if (!level) {
            if (entrance) {
                doorDay=entranceLight(picture(path/"Day"/"CoolMask.png"));
                doorNight=entranceLight(picture(path/"Night"/"CoolMask.png"));
            }
            mapLights(picture(weights),picture(path/"Night"/"BeaconMask.png"),lamps);
        }
        for (int i=0;i<size*size;++i) {
            const auto b=sheet.beacon[i];
            const auto emits=[](Pixel v){return v.r || v.g || v.b;};
            const int at=fieldIndex(sheet.reference(i));
            if (emits(b) || day.blades.index(i)>=0 || night.blades.index(i)>=0 ||
                day.current.index(i)>=0 || night.current.index(i)>=0 ||
                (entrance && (emits(day.cool[i]) || emits(night.cool[i]) || doorDay[at]>0 || doorNight[at]>0)))
                sheet.animated.push_back(i);
        }
    }
    // A short reflection on the entrance metal. Never put this track in
    // the steady power field or project it onto the ground.
    static std::vector<float> entranceLight(const Image& mask) {
        return entranceGlow(canvas,sizePx,extent,[&](int p){return mask[p].r;});
    }
    // Bake the narrow highlight and the softer reflection around the actual
    // emitting arcs once per damage state, in the 256px sprite's coordinates.
    void scatter(int p,float energy) {
        constexpr int reach=48,core=15;
        const int x=p%canvas/2,y=p/canvas/2;
        for (int j=std::max(0,y-reach);j<=std::min(sizePx-1,y+reach);++j)
            for (int i=std::max(0,x-reach);i<=std::min(sizePx-1,x+reach);++i) {
                const float d2=float((i-x)*(i-x)+(j-y)*(j-y));
                const float soft=1-d2/(reach*reach);
                if (soft<=0) continue;
                const float nearLamp=std::max(0.f,1-d2/(core*core));
                reflected[j*sizePx+i]+=energy*(.011f*soft*soft*soft+.052f*nearLamp*nearLamp*nearLamp);
            }
    }
    // Average only the indirect light over a turn. Direct lamp emission and
    // moving blade occlusion still use the current frame.
    void mapLights(const Image& weights,const Image& mask,int lamps) {
        const auto& day=sheets[0].day;
        const auto& night=sheets[0].night;
        // Cache diffuse bounce over one revolution. The moving direct
        // light still samples the actual Power patch of each rotor frame.
        local.build([&](int p) {
            auto color=night.power[p];
            const int offset=night.current.index(p);
            if (offset>=0) {
                int r=0,g=0,b=0;
                for (int start:night.current.start) {
                    const auto q=night.current.pixels[start+offset];
                    r+=q.r; g+=q.g; b+=q.b;
                }
                color={channel(r/60.f),channel(g/60.f),channel(b/60.f),255};
            }
            color.a=night.off[p].a;
            return color;
        });
        reflected.assign(sizePx*sizePx,0.f);
        for (int p=0;p<canvas*canvas;++p) {
            if (mask[p].r) points[lamps+int(p%canvas>=canvas/2)].emission[0]+=mask[p].r/255.f;
            const int at=night.light.index(p);
            if (at<0 && !night.emissive[p].r) continue;
            if (!night.cool.empty()) {
                const auto lens=night.cool[p];
                if (lens.r || lens.g || lens.b) continue;
            }
            const auto w=weights[p];
            verify(w.r<lamps && w.g<lamps);
            float cool=0;
            for (int frame=0;frame<60;++frame) {
                const float m=night.light.sample(night.emissive,p,frame).r/255.f;
                const float second=m*(w.b/255.f);
                // Proximity weights include neighbouring surfaces, even for the
                // independent door circuit. Do not turn those into steady light.
                auto contribute=[&](GeneratorLamp& lamp,float amount) {
                    if (lamp.indicator) return;
                    lamp.emission[frame]+=amount;
                    if (lamp.tint==GeneratorLamp::ice) cool+=amount;
                };
                contribute(points[w.r],m-second);
                contribute(points[w.g],second);
            }
            if (cool>0) scatter(p,cool/60);
        }
        // Leave two texels of opaque metal around each lit sample. Bilinear
        // filtering then cannot spread the reflection onto the ground or
        // through a hole in a damaged housing.
        for (int i=0;i<sizePx*sizePx;++i) {
            if (reflected[i]<=0 && (doorDay.empty() || (doorDay[i]==0 && doorNight[i]==0))) continue;
            const int x=2*(i%sizePx),y=2*(i/sizePx);
            bool solid=x>=4 && y>=4 && x+5<canvas && y+5<canvas;
            for (int j=y-4;solid && j<=y+5;++j)
                for (int k=x-4;k<=x+5;++k)
                    if (day.off[j*canvas+k].a!=255) { solid=false; break; }
            if (!solid && !doorDay.empty()) doorDay[i]=doorNight[i]=0;
            reflected[i]=solid?1.f-std::exp(-reflected[i]):0.f;
        }
        for (auto& lamp:points) {
            if (lamp.tint==GeneratorLamp::signal) lamp.emission.fill(lamp.emission.front());
            const float peak=*std::max_element(lamp.emission.begin(),lamp.emission.end());
            // New masks include the reflection around the source. Keep the old
            // world-space reach of the foot pools and warning lenses.
            const float reach=lamp.foot?11.15f:lamp.tint==GeneratorLamp::signal?15.1f:54.f;
            lamp.radius=std::clamp(7.f+.85f*std::sqrt(peak),9.f,reach);
            if (peak>0) for (auto& value:lamp.emission) value/=peak;
        }
    }
    Pixel native(int p,const Sheet& sheet,const Key& k,Pose pose) const {
        const auto& day=sheet.day;
        const auto& night=sheet.night;
        const auto a=day.blades.sample(day.off,p,pose.rotor);
        if (!a.a) return {};
        const auto b=night.blades.sample(night.off,p,pose.rotor);
        const float n=k.night/255.f,lamps=lampLevel(n);
        Pixel u{},v{},coldDay{},coldNight{};
        if (k.powered) {
            u=day.current.sample(day.power,p,pose.rotor);
            v=night.current.sample(night.power,p,pose.rotor);
        }
        const int ref=sheet.reference(p),at=fieldIndex(ref);
        float halo=0;
        if (pose.cold>0) {
            coldDay=day.cool[p];
            coldNight=night.cool[p];
            if (a.a==255) halo=pose.cold*(doorDay[at]*(1-n)+doorNight[at]*n)*entranceGain(lamps);
        }
        const auto light=k.powered && k.night?illuminate(n,lamps,v,local.sample(ref)):SurfaceLight{n,{}};
        auto surface=[&](int from,int to){return channel(from+light.shade*(to-from));};
        Pixel base{surface(a.r,b.r),surface(a.g,b.g),surface(a.b,b.b),a.a};
        base=paint(base,surface(day.team[p].r,night.team[p].r),k.state==3?paintEnd:k.side);
        const auto red=sheet.beacon[p];
        const float response=reflectance(base);
        auto lit=[&](int c,int dayPower,int nightPower,float bounce,int signal,int cd,int cn,float tint) {
            const float direct=dayPower+lamps*(nightPower-dayPower);
            const float entrance=pose.cold*(cd+n*(cn-cd))+response*halo*tint;
            return channel(c+response*bounce+direct+pose.pulse*signal+entrance);
        };
        Pixel out{lit(base.r,u.r,v.r,light.bounce.r,red.r,coldDay.r,coldNight.r,entranceTint.r),
                  lit(base.g,u.g,v.g,light.bounce.g,red.g,coldDay.g,coldNight.g,entranceTint.g),
                  lit(base.b,u.b,v.b,light.bounce.b,red.b,coldDay.b,coldNight.b,entranceTint.b),a.a};
        if (k.reflections && a.a==255 && reflected[at]>0) {
            const float metal=.5f+std::min(.55f,(out.r+out.g+out.b)/560.f);
            const float lightGain=reflected[at]*lamps*metal;
            out.r=channel(out.r+lightGain*14);
            out.g=channel(out.g+lightGain*83);
            out.b=channel(out.b+lightGain*105);
        }
        return out;
    }
};
}
struct GeneratorArt::Pack {
    std::array<float,30> blink{};
    std::array<float,GeneratorClock::coolPeriod> cold{};
    Layers layers[3];
    std::list<Frame> recent;
    SDL_Texture* get(SDL_Renderer* r,const Key& key,Pose pose) {
        auto it=std::find_if(recent.begin(),recent.end(),[&](const auto& f){return f.key==key;});
        const auto& set=layers[key.state%3];
        const auto& sheet=set.sheets[key.level];
        if (it==recent.end()) {
            if (recent.size()>=16) recent.pop_back();
            auto& f=recent.emplace_front();
            f.key=key;
            try {
                f.pixels.resize(sheet.size*sheet.size);
                for (int i=0;i<sheet.size*sheet.size;++i) f.pixels[i]=set.native(i,sheet,key,pose);
                f.sprite=texture(r,f.pixels,sheet.size);
            } catch (...) { recent.pop_front(); throw; }
        } else {
            recent.splice(recent.begin(),recent,it);
            auto& f=recent.front();
            if (pose==f.pose) return f.sprite.get();
            for (int i:sheet.animated) f.pixels[i]=set.native(i,sheet,key,pose);
            verify(SDL_UpdateTexture(f.sprite.get(),nullptr,f.pixels.data(),4*sheet.size));
        }
        recent.front().pose=pose;
        return recent.front().sprite.get();
    }
    void loadLevel(const fs::path& dir,int level) {
        std::istringstream in(readFile(dir/"rig.txt"));
        in.imbue(std::locale::classic());
        std::string tag;
        verify(bool(in>>tag) && tag=="Generator-R21");
        auto gain=[&](float& value) {
            float v=0;
            verify(bool(in>>v) && v>=0 && v<=1 && (!level || value==v));
            value=v;
        };
        for (auto& value:blink) gain(value);
        {
            // The source contains one pulse and one gap. The extra three
            // gaps stay zero, leaving all six fade samples untouched.
            for (int i=0;i<GeneratorClock::coolPulse+GeneratorClock::coolGap;++i) {
                gain(cold[i]);
                verify((cold[i]>0)==(i<GeneratorClock::coolPulse));
            }
        }
        for (int i=0;i<3;++i) {
            const std::string state=i==2?"Ruin":i?"Damaged":"Normal";
            layers[i].load(in,dir/state,i==2?0:i?5:9,dir/"LampWeights"/(state+".png"),level,i==0);
        }
        verify(!(in>>tag));
    }
};
void GeneratorArt::load(const fs::path& dir) {
    pack.reset();
    try {
        auto next=std::make_shared<Pack>();
        next->loadLevel(dir,0);
        next->loadLevel(dir/"256x256",1);
        next->loadLevel(dir/"128x128",2);
        pack=std::move(next);
    } catch (const std::exception& e) {
        std::error_code error;
        if (fs::exists(dir/"rig.txt",error)) SDL_Log("Generator load failed: %s (%s)",e.what(),SDL_GetError());
    }
}
float GeneratorArt::entrance(GeneratorClock clock,int state,bool powered) const {
    return pack && !state && powered?pack->cold[clock.cool]:0.f;
}
float GeneratorArt::coverage(int state,float x,float y) const {
    if (!pack || state<0 || state>2 || x<-half || y<-half || x>=half || y>=half) return 0;
    const int u=std::min(canvas-1,int((x+half)*canvas/extent)),v=std::min(canvas-1,int((y+half)*canvas/extent));
    return pack->layers[state].sheets[0].day.off[v*canvas+u].a/255.f;
}
const std::vector<GeneratorLamp>& GeneratorArt::lamps(int state) const {
    static const std::vector<GeneratorLamp> empty;
    return pack && state>=0 && state<2?pack->layers[state].points:empty;
}
float GeneratorArt::beacon(GeneratorClock clock,float darkness) const {
    return pack?pack->blink[clock.blink]*lampLevel(darkness):0.f;
}
bool GeneratorArt::draw(SDL_Renderer* r,float x,float y,int side,int state,double age,float darkness,
                        float power,bool flash,bool ghost,std::vector<NightMask>* masks) const {
    if (!pack || state<0 || state>3) return false;
    const GeneratorClock clock(state<2?age:0);
    const int night=state==3?0:channel(darkness*255);
    const bool powered=state<2 && power>0;
    const int level=material::tier(r,extent,128);
    const Key key{state,side,night,level,powered,powered && night>0 && coolReflections};
    const float pulse=state<2?beacon(clock,darkness):0;
    // Keep every canvas centred on the existing two-by-two footprint.
    const SDL_FRect dst{x+32-half,y+32-half,extent,extent};
    try {
        auto* t=pack->get(r,key,{clock.rotor,pulse,entrance(clock,state,powered)});
        // The grey construction site uses day art only and still needs
        // the world tint. The placement preview is drawn after lighting.
        if (darkness>0 && state!=3 && masks && !ghost && !flash) {
            auto& sheet=pack->layers[state].sheets[level];
            auto& alpha=sheet.cutout;
            if (!alpha) alpha=silhouette(r,pack->recent.front().pixels,sheet.size);
            masks->push_back({alpha,dst,buildFade});
        }
        SDL_SetTextureAlphaMod(t,Uint8((ghost?136:flash?160:255)*buildFade));
        SDL_SetTextureBlendMode(t,flash?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND);
        return SDL_RenderTexture(r,t,nullptr,&dst);
    } catch (const std::exception&) { return false; }
}
}
