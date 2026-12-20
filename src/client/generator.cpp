#include "daylight.hpp"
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
    // 25 simulation ticks are two seconds. Deriving both indices from age
    // avoids drift at fractional speeds, after a pause or when seeking a replay.
    const double cycle=std::fmod(std::max(0.,age),25.);
    rotor=int(cycle*60/12.5+1e-6)%60;
    // The R11 pulse straddles sample zero. Hold the dark midpoint for
    // one extra second so the rise and fall keep their original duration.
    const int sample=int(cycle*30/12.5+1e-6)%60;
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
    if (side==1 && mask && p.b>p.r && p.b>p.g) {
        const float t=mask/255.f,c=std::min(float(p.b-p.r),1.85f*(p.b-p.g)),z=p.b-c;
        p.r=channel(p.r+t*(p.b-p.r));
        p.g=channel(p.g+t*(z+c*.075f-p.g));
        p.b=channel(p.b+t*(z+c*.065f-p.b));
    }
    if (side==2) p.r=p.g=p.b=Uint8((p.r+2*p.g+p.b+200)/6);
    return p;
}
void icons(SDL_Renderer* r,const fs::path& path,Texture (&out)[2]) {
    auto icon=picture(path/"icon.png",128,128);
    const auto tint=picture(path/"TeamColor.png",128,128);
    out[0]=texture(r,icon,128);
    for (std::size_t i=0;i<icon.size();++i) icon[i]=paint(icon[i],tint[i].r,1);
    out[1]=texture(r,icon,128);
}
}
using namespace material;
namespace {
struct Patch {
    Image pixels;
    int width=0,x=0,y=0,w=0,h=0;
    std::array<int,60> start{};
    void load(std::istream& in,const fs::path& path) {
        int rows=0;
        verify(bool(in>>width>>rows>>x>>y>>w>>h));
        verify(width>0 && rows>0 && width<=4096 && rows<=4096 && w>0 && h>0 &&
               w<=canvas && h<=canvas && x>=0 && y>=0 && x<=canvas-w && y<=canvas-h);
        for (auto& offset:start) {
            int u,v;
            verify(bool(in>>u>>v) && u>=0 && v>=0 && u<=width-w && v<=rows-h);
            offset=v*width+u;
        }
        pixels=picture(path/"0000.png",width,rows);
    }
    int index(int p) const {
        const int i=p%canvas-x,j=p/canvas-y;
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
    Image off,power,emissive,team;
    Patch blades,current,light;
    void load(std::istream& in,const fs::path& path,bool moving) {
        off=picture(path/"Off.png");
        team=picture(path/"TeamColor.png");
        power=picture(path/"Power.png");
        emissive=picture(path/"Emissive.png");
        if (!moving) return;
        const auto root=path/"Sheets"/"Rotor";
        blades.load(in,root/"Off");
        current.load(in,root/"Power");
        light.load(in,root/"Emissive");
    }
};
struct Key {
    int state,side,night;
    bool powered,reflections;
    bool operator==(const Key&) const=default;
};
struct Frame {
    Key key;
    int rotor=-1;
    float pulse=-1;
    Image pixels=Image(sizePx*sizePx);
    Texture sprite;
};
struct Layers {
    Phase day,night;
    Image beacon;
    Reflections<canvas> local;
    std::vector<float> reflected;
    std::vector<GeneratorLamp> points;
    std::vector<int> animated;
    void load(std::istream& in,const fs::path& path,int lamps,const fs::path& weights) {
        if (lamps) for (int i=0;i<lamps+2;++i) {
            std::string tint;
            float x,y;
            verify(bool(in>>tint>>x>>y) && x>=0 && x<canvas && y>=0 && y<canvas);
            verify(i<lamps?(tint=="ice" || tint=="amber"):tint=="signal");
            const auto tone=tint=="signal"?GeneratorLamp::signal:tint=="ice"?GeneratorLamp::ice:GeneratorLamp::amber;
            // R11's last two power entries are foot-L and foot-R in both
            // states. The importer checks these slots against the lamp IDs.
            const bool foot=i==lamps-2 || i==lamps-1;
            verify(!foot || tone==GeneratorLamp::amber);
            points.push_back({tone,foot,x*extent/canvas-half,y*extent/canvas-half,0,{}});
        }
        day.load(in,path/"Day",lamps!=0);
        night.load(in,path/"Night",lamps!=0);
        beacon=picture(path/"Night"/"Beacon.png");
        if (lamps) {
            mapLights(picture(weights),picture(path/"Night"/"BeaconMask.png"),lamps);
            for (int i=0;i<canvas*canvas;++i) {
                const auto b=beacon[i];
                if (b.r || b.g || b.b || day.blades.index(i)>=0 || night.blades.index(i)>=0 ||
                    day.current.index(i)>=0 || night.current.index(i)>=0)
                    animated.push_back((i/canvas/2)*sizePx+(i%canvas/2));
            }
            std::sort(animated.begin(),animated.end());
            animated.erase(std::unique(animated.begin(),animated.end()),animated.end());
        }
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
            const auto w=weights[p];
            verify(w.r<lamps && w.g<lamps);
            float cool=0;
            for (int frame=0;frame<60;++frame) {
                const float m=night.light.sample(night.emissive,p,frame).r/255.f;
                const float second=m*(w.b/255.f);
                points[w.r].emission[frame]+=m-second;
                points[w.g].emission[frame]+=second;
                if (points[w.r].tint==GeneratorLamp::ice) cool+=m-second;
                if (points[w.g].tint==GeneratorLamp::ice) cool+=second;
            }
            if (cool>0) scatter(p,cool/60);
        }
        // Leave two texels of opaque metal around each lit sample. Bilinear
        // filtering then cannot spread the reflection onto the ground or
        // through a hole in a damaged housing.
        for (int i=0;i<sizePx*sizePx;++i) {
            if (reflected[i]<=0) continue;
            const int x=2*(i%sizePx),y=2*(i/sizePx);
            bool solid=x>=4 && y>=4 && x+5<canvas && y+5<canvas;
            for (int j=y-4;solid && j<=y+5;++j)
                for (int k=x-4;k<=x+5;++k)
                    if (day.off[j*canvas+k].a!=255) { solid=false; break; }
            reflected[i]=solid?1.f-std::exp(-reflected[i]):0.f;
        }
        for (auto& lamp:points) {
            if (lamp.tint==GeneratorLamp::signal) lamp.emission.fill(lamp.emission.front());
            const float peak=*std::max_element(lamp.emission.begin(),lamp.emission.end());
            lamp.radius=std::clamp(7.f+.85f*std::sqrt(peak),9.f,54.f);
            if (peak>0) for (auto& value:lamp.emission) value/=peak;
        }
    }
    Pixel native(int p,const Key& k,int frame,float pulse) const {
        const auto a=day.blades.sample(day.off,p,frame);
        if (!a.a) return {};
        const auto b=night.blades.sample(night.off,p,frame);
        const float n=k.night/255.f;
        const float lamps=lampLevel(n);
        Pixel u{},v{};
        if (k.powered) {
            u=day.current.sample(day.power,p,frame);
            v=night.current.sample(night.power,p,frame);
        }
        const auto light=k.powered && k.night?illuminate(n,lamps,v,local.sample(p)):SurfaceLight{n,{}};
        auto surface=[&](int from,int to){return channel(from+light.shade*(to-from));};
        Pixel base{surface(a.r,b.r),surface(a.g,b.g),surface(a.b,b.b),a.a};
        base=paint(base,surface(day.team[p].r,night.team[p].r),k.state==3?2:k.side);
        const auto red=beacon[p];
        const float response=reflectance(base);
        auto lit=[&](int c,int dayPower,int nightPower,float bounce,int signal) {
            const float direct=dayPower+lamps*(nightPower-dayPower);
            return channel(c+response*bounce+direct+pulse*signal);
        };
        return {lit(base.r,u.r,v.r,light.bounce.r,red.r),lit(base.g,u.g,v.g,light.bounce.g,red.g),
                lit(base.b,u.b,v.b,light.bounce.b,red.b),a.a};
    }
    Pixel filtered(int i,const Key& k,int frame,float pulse) const {
        const int p=i/sizePx*2*canvas+i%sizePx*2;
        int a=0,r=0,g=0,b=0;
        for (int offset:{0,1,canvas,canvas+1}) {
            const auto pixel=native(p+offset,k,frame,pulse);
            a+=pixel.a; r+=pixel.a*pixel.r; g+=pixel.a*pixel.g; b+=pixel.a*pixel.b;
        }
        if (!a) return {};
        Pixel out{Uint8(r/a),Uint8(g/a),Uint8(b/a),Uint8((a+2)/4)};
        if (k.reflections && a==4*255 && reflected[i]>0) {
            // Bright metal catches more light than the dark vents.
            const float response=.5f+std::min(.55f,(out.r+out.g+out.b)/560.f);
            const float light=reflected[i]*lampLevel(k.night/255.f)*response;
            out.r=channel(out.r+light*14);
            out.g=channel(out.g+light*83);
            out.b=channel(out.b+light*105);
        }
        return out;
    }
};
}
struct GeneratorArt::Pack {
    std::array<float,30> blink{};
    Layers layers[3];
    Texture icons[2];
    // R11 blades rotate inside the housing without changing its alpha.
    Texture cutouts[3];
    std::list<Frame> recent;
    SDL_Texture* get(SDL_Renderer* r,const Key& key,int rotor,float pulse) {
        auto it=std::find_if(recent.begin(),recent.end(),[&](const auto& f){return f.key==key;});
        const auto& set=layers[key.state%3];
        if (it==recent.end()) {
            // Cache the stationary pixels at this light level. Only the
            // rotor, moving power layer and beacons change between poses.
            if (recent.size()>=16) recent.pop_back();
            auto& f=recent.emplace_front();
            f.key=key;
            for (int i=0;i<sizePx*sizePx;++i) f.pixels[i]=set.filtered(i,key,rotor,pulse);
            f.sprite=texture(r,f.pixels,sizePx);
        } else {
            recent.splice(recent.begin(),recent,it);
            auto& f=recent.front();
            if (rotor==f.rotor && pulse==f.pulse) return f.sprite.get();
            for (int i:set.animated) f.pixels[i]=set.filtered(i,key,rotor,pulse);
            verify(SDL_UpdateTexture(f.sprite.get(),nullptr,f.pixels.data(),4*sizePx));
        }
        recent.front().rotor=rotor;
        recent.front().pulse=pulse;
        return recent.front().sprite.get();
    }
};
void GeneratorArt::load(SDL_Renderer* r,const fs::path& dir) {
    pack.reset();
    try {
        auto next=std::make_shared<Pack>();
        std::istringstream in(readFile(dir/"rig.txt"));
        in.imbue(std::locale::classic());
        std::string tag;
        verify(bool(in>>tag) && tag=="Generator-R11");
        for (auto& value:next->blink) verify(bool(in>>value) && value>=0 && value<=1);
        material::icons(r,dir/"Icons"/"128",next->icons);
        for (int i=0;i<3;++i) {
            const std::string state=i==2?"Ruin":i?"Damaged":"Normal";
            next->layers[i].load(in,dir/state,i==2?0:i?5:9,dir/"LampWeights"/(state+".png"));
        }
        verify(!(in>>tag));
        pack=std::move(next);
    } catch (const std::exception& e) {
        std::error_code error;
        if (fs::exists(dir/"rig.txt",error)) SDL_Log("Generator R11 load failed: %s (%s)",e.what(),SDL_GetError());
    }
}
bool GeneratorArt::icon(SDL_Renderer* r,float x,float y,int side) const {
    const SDL_FRect area{x-15,y-15,30,30};
    return pack && SDL_RenderTexture(r,pack->icons[side==1].get(),nullptr,&area);
}
float GeneratorArt::coverage(int state,float x,float y) const {
    if (!pack || x<-half || y<-half || x>=half || y>=half) return 0;
    const int u=std::min(canvas-1,int((x+half)*canvas/extent)),v=std::min(canvas-1,int((y+half)*canvas/extent));
    return pack->layers[state].day.off[v*canvas+u].a/255.f;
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
    const Key key{state,side,night,powered,powered && night>0 && coolReflections};
    const float pulse=state<2?beacon(clock,darkness):0;
    // Keep the 512px canvas centred on the existing two-by-two footprint.
    const SDL_FRect dst{x+32-half,y+32-half,extent,extent};
    try {
        auto* t=pack->get(r,key,clock.rotor,pulse);
        // The grey construction site uses day art only and still needs
        // the world tint. The placement preview is drawn after lighting.
        if (darkness>0 && state!=3 && masks && !ghost && !flash) {
            auto& alpha=pack->cutouts[state];
            if (!alpha) alpha=silhouette(r,pack->recent.front().pixels,sizePx);
            masks->push_back({alpha,dst});
        }
        SDL_SetTextureAlphaMod(t,ghost?136:flash?160:255);
        SDL_SetTextureBlendMode(t,flash?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND);
        return SDL_RenderTexture(r,t,nullptr,&dst);
    } catch (const std::exception&) { return false; }
}
}
