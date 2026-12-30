#include "hd_library.hpp"
#include "canvas.hpp"
#include "software_field.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>

namespace wi::basin::ui {
namespace {
namespace fs=std::filesystem;
std::string slurp(const fs::path& path,std::uintmax_t max) {
    std::error_code error;
    const auto size=fs::file_size(path,error);
    if (error || !size || size>max) return {};
    std::ifstream in(path,std::ios::binary);
    std::string data(std::size_t(size),'\0');
    return in.read(data.data(),std::streamsize(size))?data:std::string{};
}
bool qoiSize(std::string_view q,int& w,int& h) {
    if (q.size()<22 || q.substr(0,4)!="qoif") return false;
    auto big=[&](int i){ return unsigned(Uint8(q[i]))<<24|unsigned(Uint8(q[i+1]))<<16|unsigned(Uint8(q[i+2]))<<8|unsigned(Uint8(q[i+3])); };
    const auto a=big(4),b=big(8);
    if (!a || !b || a>2048 || b>2048) return false;
    w=int(a); h=int(b); return true;
}
// The Quite OK Image format, https://qoiformat.org
std::vector<Uint8> qoi(std::string_view q,int& w,int& h) {
    if (!qoiSize(q,w,h)) return {};
    std::vector<Uint8> out(std::size_t(w)*h*4);
    Uint8 seen[64][4]{},px[4]{0,0,0,255};
    std::size_t at=14;
    int run=0;
    auto next=[&]{ return at<q.size()?Uint8(q[at++]):Uint8(0); };
    for (std::size_t p=0;p<out.size();p+=4) {
        if (run) --run;
        else if (at<q.size()) {
            const int b=next();
            if (b==254 || b==255) { for (int i=0;i<(b==255?4:3);++i) px[i]=next(); }
            else if (b<64) std::memcpy(px,seen[b],4);
            else if (b<128) { px[0]+=Uint8((b>>4&3)-2); px[1]+=Uint8((b>>2&3)-2); px[2]+=Uint8((b&3)-2); }
            else if (b<192) {
                const int g=(b&63)-32,c=next();
                px[0]+=Uint8(g-8+(c>>4)); px[1]+=Uint8(g); px[2]+=Uint8(g-8+(c&15));
            } else run=b&63;
            std::memcpy(seen[(px[0]*3+px[1]*5+px[2]*7+px[3]*11)%64],px,4);
        }
        std::memcpy(&out[p],px,4);
    }
    return out;
}
float luma(float r,float g,float b) { return .299f*r+.587f*g+.114f*b; }
void paint(std::vector<Uint8>& image,const std::vector<Uint8>& mask,int livery) {
    std::array<float,5> level{};
    for (int i=0;i<5;++i) level[i]=luma(ramps[0][i][0],ramps[0][i][1],ramps[0][i][2]);
    const auto& to=ramps[livery];
    for (std::size_t p=0;p<image.size();p+=4) {
        if (!mask[p]) continue;
        const float l=luma(image[p],image[p+1],image[p+2]);
        int s=0;
        while (s<3 && l<level[s+1]) ++s;
        for (int c=0;c<3;++c) {
            float v;
            if (l>=level[0]) v=to[0][c]*l/level[0];
            else if (l<=level[4]) v=to[4][c]*l/level[4];
            else v=to[s+1][c]+(to[s][c]-to[s+1][c])*(l-level[s+1])/(level[s]-level[s+1]);
            image[p+c]=Uint8(image[p+c]+(std::min(v,255.f)-image[p+c])*mask[p]/255.f+.5f);
        }
    }
}
// Area average of premultiplied pixels, so shrinking never shimmers.
std::vector<Uint8> shrink(const std::vector<Uint8>& in,int w,int h,int tw,int th) {
    std::vector<float> lines(std::size_t(tw)*h*4);
    const float sx=float(w)/tw,sy=float(h)/th;
    auto span=[](float a,float step,int limit,auto visit) {
        for (int i=int(a);i<limit && i<a+step;++i)
            if (const float part=std::min(i+1.f,a+step)-std::max(float(i),a);part>0) visit(i,part/step);
    };
    for (int x=0;x<tw;++x) span(x*sx,sx,w,[&](int i,float part) {
        for (int y=0;y<h;++y) for (int c=0;c<4;++c)
            lines[(std::size_t(y)*tw+x)*4+c]+=in[(std::size_t(y)*w+i)*4+c]*part;
    });
    std::vector<float> sum(std::size_t(tw)*th*4);
    for (int y=0;y<th;++y) span(y*sy,sy,h,[&](int j,float part) {
        for (int i=0;i<tw*4;++i) sum[std::size_t(y)*tw*4+i]+=lines[std::size_t(j)*tw*4+i]*part;
    });
    std::vector<Uint8> out(sum.size());
    std::transform(sum.begin(),sum.end(),out.begin(),[](float v){return Uint8(std::min(255.f,v+.5f));});
    return out;
}
std::vector<int> numbers(std::string_view s) {
    std::vector<int> list;
    while (!s.empty() && list.size()<64) {
        int v=0;
        const auto r=std::from_chars(s.data(),s.data()+s.size(),v);
        if (r.ec!=std::errc()) break;
        list.push_back(v); s.remove_prefix(std::size_t(r.ptr-s.data()));
        if (!s.empty()) s.remove_prefix(1);
    }
    return list;
}
bool plain(const std::string& s) {
    return !s.empty() && s.size()<40 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")==std::string::npos;
}
}
bool HdLibrary::open(const fs::path& dir,const std::string& name) {
    if (auto it=packs.find(name);it!=packs.end()) return !it->second.empty();
    auto& list=packs[name];
    if (!plain(name)) return false;
    auto pack=std::make_shared<Pack>();
    pack->bytes=slurp(dir/(name+".hdp"),32u<<20);
    const std::string_view data=pack->bytes;
    if (data.size()<8 || data.substr(0,4)!="HDP1") return false;
    std::size_t at=4;
    bool good=true;
    auto raw=[&](auto& value) {
        if (data.size()-at<sizeof value) { good=false; return; }
        std::memcpy(&value,data.data()+at,sizeof value); at+=sizeof value;
    };
    auto block=[&](std::size_t n)->std::string_view {
        if (!good || data.size()-at<n) { good=false; return {}; }
        at+=n; return data.substr(at-n,n);
    };
    Uint32 total=0; raw(total);
    if (total>4096) return false;
    for (Uint32 i=0;i<total && good;++i) {
        Uint8 letters=0; raw(letters);
        const std::string key(block(letters));
        auto p=std::make_shared<Picture>();
        raw(p->x); raw(p->y); raw(p->scale);
        Uint32 n=0; raw(n); p->image=block(n);
        raw(n); p->team=block(n);
        int w=0,h=0;
        if (!good || !qoiSize(p->image,w,h) || !(p->scale>.1f && p->scale<64) ||
            !(std::abs(p->x)<2048) || !(std::abs(p->y)<2048)) { good=false; break; }
        p->pack=pack; list[key]=std::move(p);
    }
    if (!good) { list.clear(); ++broken; return false; }
    ++packsRead; pictures+=int(list.size());
    return true;
}
void HdLibrary::load(const fs::path& dir,const Resolver& resolve) {
    clear();
    std::istringstream in(slurp(dir/"manifest.txt",1u<<20));
    std::string line;
    while (std::getline(in,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        std::vector<std::string> field;
        std::istringstream cut(line);
        for (std::string s;std::getline(cut,s,'\t');) field.push_back(s);
        if (field.size()<4 || field[0]!="strip") continue;
        const int code=resolve(field[1],field[2]);
        if (code<0) continue;
        Strip strip;
        std::string pics; int n=1;
        for (std::size_t i=3;i<field.size();++i) {
            const auto eq=field[i].find('=');
            if (eq==std::string::npos) continue;
            const auto key=field[i].substr(0,eq),value=field[i].substr(eq+1);
            const auto list=numbers(value);
            if (key=="pics") pics=value;
            if (key=="map") strip.forward=list;
            if (key=="bmap") strip.back=list;
            if (list.empty()) continue;
            if (key=="n") n=list[0];
            if (key=="none") strip.hidden=list[0]!=0;
            if (key=="cycle") strip.cycle=std::max(0,list[0]);
        }
        if (!strip.hidden) {
            const auto slash=pics.find('/');
            if (slash==std::string::npos || n<1 || n>256 || !open(dir,pics.substr(0,slash))) { ++broken; continue; }
            const auto& pack=packs[pics.substr(0,slash)];
            const auto prefix=pics.substr(slash+1);
            const auto mark=prefix.find("{V}");
            bool complete=true;
            for (int v=0;v<2;++v) for (int i=0;i<n;++i) {
                auto name=prefix;
                if (mark!=std::string::npos) name.replace(mark,3,v?"d":"h");
                char digits[8]; SDL_snprintf(digits,sizeof digits,"%03d",i);
                const auto it=pack.find(name+digits);
                if (it==pack.end()) { complete=false; break; }
                strip.pictures[v].push_back(it->second);
            }
            if (!complete) { ++broken; continue; }
        }
        strips[code]=std::move(strip);
    }
}
int HdLibrary::length(int code) const {
    const auto it=strips.find(code);
    return it==strips.end()?0:int(it->second.pictures[0].size());
}
SDL_Texture* HdLibrary::prepare(SDL_Renderer* r,Picture& p,int livery,bool icon,bool vehicle) {
    // Window pixels per logical pixel. A resize remakes what is on screen.
    SDL_FRect view{};
    int lw=0,lh=0;
    SDL_RendererLogicalPresentation mode{};
    float zoom=1;
    if (SDL_GetRenderLogicalPresentation(r,&lw,&lh,&mode) && lw>0 && SDL_GetRenderLogicalPresentationRect(r,&view) && view.w>0)
        zoom=view.w/float(lw);
    float magnified=1;
    if (SDL_GetRenderScale(r,&magnified,nullptr)) zoom*=magnified;
    zoom=std::max(.25f,zoom);
    // Raster dimensions, not elapsed wall time or the order of nearby
    // buildings, determine which version of a picture can be used. Adjacent
    // zoom values commonly share the same exact reconstruction.
    int w=0,h=0,mw=0,mh=0;
    if (!qoiSize(p.image,w,h)) return nullptr;
    const float target=std::min(1.f,zoom/p.scale);
    const int tw=std::max(1,int(std::ceil(w*target))),th=std::max(1,int(std::ceil(h*target)));
    auto& slot=icon?p.icons[livery]:p.ready[livery];
    if (slot && slot->w==tw && slot->h==th) return slot.get();
    auto image=qoi(p.image,w,h);
    if (image.empty()) return nullptr;
    if (!p.team.empty()) {
        const auto mask=qoi(p.team,mw,mh);
        if (mw==w && mh==h) paint(image,mask,livery);
    }
    for (std::size_t i=0;i<image.size();i+=4) for (int c=0;c<3;++c)
        image[i+c]=Uint8((image[i+c]*image[i+3]+127)/255);
    if (tw<w || th<h) image=shrink(image,w,h,tw,th);
    std::shared_ptr<SDL_Texture> ready(
        SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,tw,th),SDL_DestroyTexture);
    if (!ready || !SDL_UpdateTexture(ready.get(),nullptr,image.data(),tw*4) ||
        !SDL_SetTextureBlendMode(ready.get(),SDL_BLENDMODE_BLEND_PREMULTIPLIED) ||
        !SDL_SetTextureScaleMode(ready.get(),SDL_SCALEMODE_LINEAR)) return nullptr;
    if (vehicle && !icon) {
        auto& cache=p.native[livery];
        cache.clear();
        const int dx=int(w/p.scale),dy=int(h/p.scale);
        if (zoom==1 && dx>0 && dy>0 && dx<=64 && dy<=64 &&
            !SDL_strcmp(SDL_GetRendererName(r),"software")) {
            // SDL truncates the destination bounds after the HD area
            // filter. Cache its final linear sample grid once, before
            // lighting. A shot or moving lamp still changes every pixel.
            if (dx==tw && dy==th) {
                cache.resize(dx*dy);
                std::memcpy(cache.data(),image.data(),cache.size()*sizeof(SDL_Color));
            } else {
                using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
                Surface raw(SDL_CreateSurfaceFrom(tw,th,SDL_PIXELFORMAT_RGBA32,image.data(),4*tw),SDL_DestroySurface);
                Surface fit(raw?SDL_ScaleSurface(raw.get(),dx,dy,SDL_SCALEMODE_LINEAR):nullptr,SDL_DestroySurface);
                if (fit && fit->format==SDL_PIXELFORMAT_RGBA32 && !SDL_MUSTLOCK(fit.get())) {
                    cache.resize(dx*dy);
                    for (int y=0;y<dy;++y)
                        std::memcpy(cache.data()+y*dx,static_cast<const Uint8*>(fit->pixels)+fit->pitch*y,dx*4);
                }
            }
        }
    }
    slot=std::move(ready);
    return slot.get();
}
bool HdLibrary::draw(SDL_Renderer* r,int code,float frame,int count,float clock,float x,float y,
                     int livery,bool damaged,bool closing,float fitW,float fitH,bool glow) {
    const auto it=strips.find(code);
    if (it==strips.end()) return false;
    auto& s=it->second;
    if (s.hidden) return true;
    auto& list=s.pictures[damaged?1:0];
    const int n=int(list.size());
    int i=0;
    if (s.cycle) i=int(std::fmod(std::max(0.f,clock),float(s.cycle))*n/s.cycle);
    else if (closing && !s.back.empty()) i=s.back[std::clamp(int(frame),0,int(s.back.size())-1)];
    else if (!s.forward.empty()) i=s.forward[std::clamp(int(frame),0,int(s.forward.size())-1)];
    else if (n==count || count<1) i=int(frame);
    else i=int(frame*n/count);
    auto& p=*list[std::clamp(i,0,n-1)];
    const bool vehicle=mobileVehicle(code/64);
    auto* texture=prepare(r,p,livery,fitW>0,vehicle);
    if (!texture) return false;
    int w=0,h=0; qoiSize(p.image,w,h);
    SDL_FRect dst{x+p.x,y+p.y,w/p.scale,h/p.scale};
    if (fitW>0) {
        const float k=std::min(fitW/dst.w,fitH/dst.h);
        dst={x-dst.w*k*.5f,y-dst.h*k*.5f,dst.w*k,dst.h*k};
    }
    if (vehicle && !glow && fitW<=0 && buildFade==1 && !p.native[livery].empty() &&
        p.native[livery].size()==std::size_t(int(dst.w)*int(dst.h))) {
        SoftwareField pixels;
        if (pixels.acquire(r) && pixels.scale==1) {
            pixels.vehicle(dst,p.native[livery].data(),actorLight);
            ++nativeDraws;
            return true;
        }
    }
    glowing(r,texture,dst,glow);
    return true;
}
}
