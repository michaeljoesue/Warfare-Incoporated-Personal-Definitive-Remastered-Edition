#include "daylight.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <list>
#include <stdexcept>
#include <string_view>

namespace wi::basin::ui {
namespace {
namespace fs=std::filesystem;
using Pixel=SDL_Color;
using Image=std::vector<Pixel>;
using Texture=std::shared_ptr<SDL_Texture>;
static_assert(sizeof(Pixel)==4);
constexpr int sizePx=256;
std::string readFile(const fs::path& file) {
    const auto n=fs::file_size(file);
    if (!n || n>16*1024*1024) throw std::runtime_error("generator file size");
    std::string raw(std::size_t(n),'\0');
    if (!std::ifstream(file,std::ios::binary).read(raw.data(),std::streamsize(n))) throw std::runtime_error("generator read");
    return raw;
}
// Fixed R10 v4 geometry is checked by the importer. Only the small playback
// section is configurable. Never interpret scripts or paths in a pack.
std::string_view value(std::string_view s,std::string_view key) {
    const auto pos=s.find("\""+std::string(key)+"\"");
    if (pos!=s.npos) {
        const auto colon=s.find(':',pos+key.size()+2);
        if (colon!=s.npos) return s.substr(s.find_first_not_of(" \r\n\t",colon+1));
    }
    throw std::runtime_error("generator key");
}
double rate(std::string_view field,double maxRate) {
    double result=0;
    auto [end,err]=std::from_chars(field.data(),field.data()+field.size(),result);
    if (err!=std::errc{} || !std::isfinite(result) || result<0 || result>maxRate ||
        end==field.data()+field.size() || std::string_view(" \r\n\t,}").find(*end)==field.npos)
        throw std::runtime_error("generator speed");
    return result;
}
bool enabled(std::string_view s) {
    s=value(s,"enabled");
    if (s.starts_with("true")) return true;
    if (s.starts_with("false")) return false;
    throw std::runtime_error("generator switch");
}
// Pre-filter in alpha-weighted colour so transparent pixels do not leave
// black seams on the 64px footprint. All atlas cells have even dimensions.
Image picture(const fs::path& file,int w,int h,int step=2) {
    const auto raw=readFile(file);
    auto dim=[&](int n){return raw[n] || raw[n+1]?0:int(Uint8(raw[n+2]))*256+Uint8(raw[n+3]);};
    if (raw.size()<33 || !raw.starts_with("\x89PNG\r\n\x1a\n") || raw.compare(12,4,"IHDR") ||
        dim(16)!=w || dim(20)!=h) throw std::runtime_error("generator PNG");
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
    auto* io=SDL_IOFromConstMem(raw.data(),raw.size());
    Surface src(io?SDL_LoadPNG_IO(io,true):nullptr,SDL_DestroySurface);
    if (!src || src->w!=w || src->h!=h) throw std::runtime_error("generator geometry");
    src.reset(SDL_ConvertSurface(src.get(),SDL_PIXELFORMAT_RGBA32));
    if (!src) throw std::runtime_error("generator pixels");
    Image out;
    out.reserve(w*h/(step*step));
    for (int y=0;y<h;y+=step) for (int x=0;x<w;x+=step) {
        int a=0,r=0,g=0,b=0;
        for (int dy=0;dy<step;++dy) {
            auto* p=static_cast<const Uint8*>(src->pixels)+(y+dy)*src->pitch+x*4;
            for (int dx=0;dx<step;++dx,p+=4) {
                a+=p[3]; r+=p[0]*p[3]; g+=p[1]*p[3]; b+=p[2]*p[3];
            }
        }
        out.push_back(a?Pixel{Uint8(r/a),Uint8(g/a),Uint8(b/a),Uint8((a+step-1)/(step*step))}:Pixel{});
    }
    return out;
}
Texture texture(SDL_Renderer* r,const Image& pixels,int size) {
    Texture t(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,size,size),SDL_DestroyTexture);
    if (!t || !SDL_UpdateTexture(t.get(),nullptr,pixels.data(),4*size) ||
        !SDL_SetTextureBlendMode(t.get(),SDL_BLENDMODE_BLEND) || !SDL_SetTextureScaleMode(t.get(),SDL_SCALEMODE_LINEAR))
        throw std::runtime_error("generator texture");
    return t;
}
void paint(Pixel& p,int side) {
    // Restrict team paint to blue enamel, leaving cyan windows and warm lamps intact.
    if (side==1 && p.b>p.g+9 && p.b>p.r+22 && p.b*100>p.g*119) {
        const auto b=p.b;
        p.b=p.r; p.g=Uint8((p.r*2+p.g)/3); p.r=Uint8(std::min(255,int(b)*6/5));
    }
    if (side==2) p.r=p.g=p.b=Uint8((p.r+2*p.g+p.b+200)/6);
}
Pixel over(Pixel bottom,Pixel top) {
    if (top.a==255 || !bottom.a) return top;
    if (!top.a) return bottom;
    const int a=bottom.a*(255-top.a)/255,b=top.a;
    auto mix=[&](int x,int y){return Uint8((x*a+y*b)/(a+b));};
    return {mix(bottom.r,top.r),mix(bottom.g,top.g),mix(bottom.b,top.b),Uint8(a+b)};
}
// The rotor at (163,67) straddles the 2x filter grid. Composite its
// native-size patch against the matching body before reducing it. Include
// one pixel of the body on every edge so neither offset gets rounded.
Image rotorPatches(const fs::path& file,const fs::path& bodyFile) {
    const auto sheet=picture(file,1920,1728,1),body=picture(bodyFile,512,512,1);
    Image patches(120*97*73);
    for (int frame=0;frame<120;++frame) {
        const int u=frame%10*192,v=frame/10*144;
        for (int j=0;j<73;++j) for (int i=0;i<97;++i) {
            int a=0,r=0,g=0,b=0;
            for (int dy=0;dy<2;++dy) for (int dx=0;dx<2;++dx) {
                const int x=i*2+dx-1,y=j*2+dy-1;
                auto p=body[(y+67)*512+x+163];
                if (x>=0 && x<192 && y>=0 && y<144) p=over(p,sheet[(v+y)*1920+u+x]);
                a+=p.a; r+=p.r*p.a; g+=p.g*p.a; b+=p.b*p.a;
            }
            if (a) patches[(frame*73+j)*97+i]={Uint8(r/a),Uint8(g/a),Uint8(b/a),Uint8((a+1)/4)};
        }
    }
    return patches;
}
void patch(Image& target,const Image& atlas,int pitch,int x,int y,int u,int v,int w,int h) {
    for (int j=0;j<h;++j) for (int i=0;i<w;++i) {
        auto& p=target[(y+j)*sizePx+x+i];
        p=over(p,atlas[(v+j)*pitch+u+i]);
    }
}
struct Key {
    int state,side,rotor,beacon,night,power;
    bool operator==(const Key&) const=default;
};
struct Layers {
    Image body[2],rotor[2],beacon,unlit;
    Texture shadow;
    Image compose(const Key& k,int night) const {
        if (k.state==2) return body[night];
        Image out=night && k.beacon<0?unlit:body[night];
        if (night && k.beacon>=0) {
            const int u=k.beacon%6*72,v=k.beacon/6*36;
            patch(out,beacon,432,39,65,u,v,36,36);
            patch(out,beacon,432,181,65,u+36,v,36,36);
        }
        for (int j=0;j<73;++j)
            std::copy_n(rotor[night].data()+(k.rotor*73+j)*97,97,out.data()+(33+j)*sizePx+81);
        return out;
    }
};
}
struct GeneratorArt::Pack {
    double rpm=30,hz=1;
    Layers layers[3];
    Texture icons[2];
    std::list<std::pair<Key,Texture>> recent;
    Texture get(SDL_Renderer* r,const Key& k) {
        for (auto it=recent.begin();it!=recent.end();++it) if (it->first==k) {
            recent.splice(recent.begin(),recent,it);
            return recent.front().second;
        }
        auto& set=layers[k.state%3];
        auto pixels=set.compose(k,k.night==255);
        if (k.night && k.night<255) {
            const auto night=set.compose(k,1);
            for (std::size_t i=0;i<pixels.size();++i) {
                auto& d=pixels[i]; const auto n=night[i];
                const int a=d.a*(255-k.night),b=n.a*k.night;
                if (!a && !b) continue;
                auto mix=[&](int x,int y){return Uint8((x*a+y*b)/(a+b));};
                d={mix(d.r,n.r),mix(d.g,n.g),mix(d.b,n.b),Uint8((a+b+127)/255)};
            }
        }
        for (auto& p:pixels) if (p.a) {
            paint(p,k.state==3?2:k.side);
            if (k.power<255 && k.night) {
                // The unlit body only removes the red beacon. Reduce the
                // embedded cyan and amber emission separately during a dip.
                const int emissive=std::clamp(std::max(int(p.g)-p.r,p.r-int(p.b))-16,0,96);
                const int gain=255-(255-k.power)*k.night*emissive/(255*96);
                p.r=Uint8(p.r*gain/255); p.g=Uint8(p.g*gain/255); p.b=Uint8(p.b*gain/255);
            }
        }
        recent.emplace_front(k,texture(r,pixels,sizePx));
        if (recent.size()>32) recent.pop_back();
        return recent.front().second;
    }
};
void GeneratorArt::load(SDL_Renderer* r,const fs::path& dir) {
    pack.reset();
    try {
        auto next=std::make_shared<Pack>();
        const auto json=readFile(dir/"Animation.json");
        if (!value(json,"artVersion").starts_with("\"R10 v4\"") || !value(json,"asset").starts_with("\"Generator\"")) return;
        const auto config=value(json,"playback");
        next->rpm=rate(value(value(config,"rotor"),"rpm"),90);
        const auto beacon=value(config,"beacon");
        next->hz=enabled(beacon)?rate(value(beacon,"frequencyHz"),3):0;
        const bool shadow=enabled(value(config,"groundShadow"));
        auto icon=picture(dir/"icon.png",128,128,1);
        next->icons[0]=texture(r,icon,128);
        for (auto& p:icon) paint(p,1);
        next->icons[1]=texture(r,icon,128);
        for (int i=0;i<3;++i) {
            const std::string state=i==2?"Ruin":i?"Damaged":"Normal";
            auto& l=next->layers[i];
            if (shadow) l.shadow=texture(r,picture(dir/"Shadow"/(state+".png"),512,512),sizePx);
            for (int n:{0,1}) {
                const auto phase=n?"Night":"Day";
                const auto path=dir/"Base"/phase/state/"Body.png";
                l.body[n]=picture(path,512,512);
                if (i<2) l.rotor[n]=rotorPatches(dir/"Sheets"/phase/state/"Rotor.png",path);
            }
            if (i<2) {
                l.unlit=picture(dir/"Base"/"Night"/state/"BodyUnlit.png",512,512);
                l.beacon=picture(dir/"Sheets"/"Night"/state/"Beacon.png",864,720);
            }
        }
        pack=std::move(next);
    } catch (const std::exception&) { /* A missing or incomplete pack leaves Reactor intact. */ }
}
bool GeneratorArt::icon(SDL_Renderer* r,float x,float y,int side) const {
    const SDL_FRect area{x-15,y-15,30,30};
    return pack && SDL_RenderTexture(r,pack->icons[side==1].get(),nullptr,&area);
}
float GeneratorArt::coverage(int state,float x,float y) const {
    if (!pack || x<-37 || y<-37 || x>=37 || y>=37) return 0;
    const int u=int((x+37)*sizePx/74),v=int((y+37)*sizePx/74);
    return pack->layers[state].body[0][v*sizePx+u].a/255.f;
}
float GeneratorArt::beacon(double age,float power) const {
    if (!pack || !pack->hz || power<=.3f) return 0;
    const float pulse=std::max(0.f,float(std::cos(std::max(0.,age)*.08*pack->hz*6.28318530718)));
    return pulse*pulse;
}
bool GeneratorArt::draw(SDL_Renderer* r,float x,float y,int side,int state,double age,float darkness,
                        float power,bool flash,bool ghost) const {
    if (!pack) return false;
    const double seconds=state<2?std::max(age,0.)*.08:0.;
    const int rotor=int(std::fmod(seconds*pack->rpm*2,120.));
    const int night=state==3?0:int(std::round(darkness*255));
    const int beacon=night && pack->hz && power>.3f && state<2?int(std::fmod(seconds*pack->hz*60,60.)):-1;
    const Key key{state,side,rotor,beacon,night,night && state<2?int(power*32)*255/32:255};
    // Canvas centre (256,256) sits at the centre of four 32px tiles.
    const SDL_FRect dst{x-5,y-5,74,74};
    try {
        const auto t=pack->get(r,key);
        const auto& shadow=pack->layers[state%3].shadow;
        if (!flash && !ghost && shadow) SDL_RenderTexture(r,shadow.get(),nullptr,&dst);
        SDL_SetTextureAlphaMod(t.get(),ghost?136:flash?160:255);
        SDL_SetTextureBlendMode(t.get(),flash?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND);
        return SDL_RenderTexture(r,t.get(),nullptr,&dst);
    } catch (const std::exception&) { return false; }
}
}
