#include "surface_light.hpp"
#include "software_field.hpp"
#include "structure_art.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cstring>
#include <sstream>
#include <locale>
#include <string_view>
#include <stdexcept>
#ifdef _MSC_VER
#include <execution>
#endif
#ifdef WI_LIGHT_DXIL
#include "wi_light_dxil.h"
#endif

namespace wi::basin::ui {
namespace fs=std::filesystem;
SDL_Renderer* fieldRenderer(SDL_Window* w,bool software) {
    if (software) return SDL_CreateRenderer(w,"software");
#ifdef WI_LIGHT_DXIL
    if (!SDL_getenv("SDL_RENDER_DRIVER")) {
        SDL_PropertiesID props=SDL_CreateProperties();
        SDL_SetStringProperty(props,SDL_PROP_RENDERER_CREATE_NAME_STRING,"gpu");
        SDL_SetPointerProperty(props,SDL_PROP_RENDERER_CREATE_WINDOW_POINTER,w);
        SDL_SetStringProperty(props,SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING,"direct3d12");
#ifdef SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN
        if (SDL_getenv("WI_R3_LOW_POWER"))
            SDL_SetBooleanProperty(props,SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN,true);
#endif
        SDL_Renderer* r=SDL_CreateRendererWithProperties(props);
        SDL_DestroyProperties(props);
        if (r) return r;
        SDL_ClearError();
    }
#endif
    return SDL_CreateRenderer(w,nullptr);
}
#ifdef WI_LIGHT_DXIL
// D3D can accept a shader object yet fail when the full graphics pipeline
// links it to SDL's vertex stage. Verify both texture and uniform reads on
// a private target once, before opting into the wet-mask terrain atlas.
static bool checkPass(SDL_Renderer* r,const Pipeline& p) {
    Tex7 dst(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_TARGET,4,4),SDL_DestroyTexture);
    Tex7 src(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,2,2),SDL_DestroyTexture);
    const SDL_Color value{43,151,204,255};
    const SDL_Color pixels[]{value,value,value,value};
    auto* prior=SDL_GetRenderTarget(r);
    SDL_Color color{};
    SDL_GetRenderDrawColor(r,&color.r,&color.g,&color.b,&color.a);
    if (!dst || !src || !SDL_UpdateTexture(src.get(),nullptr,pixels,8) || !SDL_SetRenderTarget(r,dst.get())) return false;
    LightArgs args{};
    args.layout[3]=1;args.sun.z=1;
    bool ok=SDL_SetRenderDrawColor(r,0,0,0,255) && SDL_RenderClear(r) && p.bind(r,args) &&
        SDL_RenderTexture(r,src.get(),nullptr,nullptr);
    SDL_SetGPURenderState(r,nullptr);
    auto* read=ok?SDL_RenderReadPixels(r,nullptr):nullptr;
    SDL_Color sample{};
    ok=read && SDL_ReadSurfacePixel(read,1,1,&sample.r,&sample.g,&sample.b,&sample.a) &&
        std::abs(int(sample.r)-value.r)<3 && std::abs(int(sample.g)-value.g)<3 && std::abs(int(sample.b)-value.b)<3;
    SDL_DestroySurface(read);
    SDL_SetRenderTarget(r,prior);
    SDL_SetRenderDrawColor(r,color.r,color.g,color.b,color.a);
    return ok;
}
#endif
std::shared_ptr<Pipeline> Pipeline::acquire(SDL_Renderer* renderer) {
    // Render state belongs to this renderer, not to one world or replay.
    // Only weak references survive teardown; the renderer outlives the pass.
    static thread_local SDL_Renderer* owner=nullptr;
    static thread_local std::weak_ptr<Pipeline> cached;
    if (owner==renderer) if (auto active=cached.lock()) return active;
    auto pass=std::make_shared<Pipeline>(renderer);
    owner=renderer;
    cached=pass;
    return pass;
}
Pipeline::Pipeline(SDL_Renderer* r) {
#ifdef WI_LIGHT_DXIL
    if (std::string_view(SDL_GetRendererName(r))!="gpu") return;
    device=SDL_GetGPURendererDevice(r);
    if (!device || !(SDL_GetGPUShaderFormats(device)&SDL_GPU_SHADERFORMAT_DXIL)) return;
#if defined(SDL_PROP_GPU_DEVICE_NAME_STRING) && SDL_VERSION_ATLEAST(3,4,0)
    if (SDL_getenv("WI_R3_ADAPTER") || SDL_getenv("WI_R3_LOW_POWER"))
        SDL_Log("R3 adapter=%s",SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device),
                SDL_PROP_GPU_DEVICE_NAME_STRING,"unreported"));
#endif
    SDL_GPUShaderCreateInfo info{};
    info.code=wi_light_dxil;
    info.code_size=sizeof(wi_light_dxil);
    info.entrypoint="main"; info.stage=SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.format=SDL_GPU_SHADERFORMAT_DXIL;
    info.num_samplers=1;
    info.num_uniform_buffers=1;
    shader=SDL_CreateGPUShader(device,&info);
    if (shader) {
        SDL_GPURenderStateCreateInfo state{};
        state.fragment_shader=shader;
        pass=SDL_CreateGPURenderState(r,&state);
    }
    if (pass && !checkPass(r,*this)) {
        SDL_DestroyGPURenderState(pass);
        pass=nullptr;
    }
    if (!pass) SDL_Log("Material fallback: %s",SDL_GetError());
#else
    (void)r;
#endif
}
Pipeline::~Pipeline() {
    if (pass) SDL_DestroyGPURenderState(pass);
    if (shader) SDL_ReleaseGPUShader(device,shader);
}
bool Pipeline::bind(SDL_Renderer* r,const LightArgs& args) const {
    return pass && SDL_SetGPURenderStateFragmentUniforms(pass,0,&args,sizeof(args)) &&
           SDL_SetGPURenderState(r,pass);
}
namespace {
const char* slotName(int k) {
    switch (k) {
    case generator:return "generator";
    case hq:return "yard";
    case hrc:return "barracks";
    case vts:return "warfactory";
    case processor:return "processor";
    case warehouse:return "warehouse";
    case gatling:return "gatling";
    case rocket:return "rocket";
    default:return "";
    }
}
float unit(float v) { return std::clamp(v,0.f,1.f); }
float sq(float v) { return v*v; }
Uint8 film(float x) {
    const float d=std::max(0.f,x-.65f);
    return Uint8(255*std::sqrt(unit(std::min(x,.65f)+.35f*d/(d+.35f)))+.5f);
}
// Reduced-cost CPU lighting for software output and drivers without DXIL.
// A lamp's projection of a world-space sphere is at most
// sqrt(1 + lift^2) times its radius. Include the lens' independent radius.
// Keep original light order; each retained sample uses the full equations.
struct LightList {
    int count=0;
    int ids[34]{};
};
SDL_Color shade(const LightArgs& f,const LightList& lights,const SDL_Color* p,int w,int h,float x,float y) {
    if (!p->a) return {};
    const auto ns=p[w],orm=p[2*w*h],em=p[2*w*h+w];
    float nx=ns.r/127.5f-1,ny=ns.g/127.5f-1,nz=ns.b/127.5f-1;
    if (f.omit[0]) {nx=ny=0;nz=1;}
    const float norm=1/std::sqrt(nx*nx+ny*ny+nz*nz);
    nx*=norm;ny*=norm;nz*=norm;
    const float z=ns.a*f.layout[2]/255;
    y+=z*.61566f;
    float base[]{p->r/255.f,p->g/255.f,p->b/255.f};
    const float luma=.2126f*base[0]+.7152f*base[1]+.0722f*base[2];
    const float metal=orm.b/255.f;
    float rough=std::min(1.f,std::sqrt(sq(f.omit[1]?.72f:orm.g/255.f)+
        .045f*f.lod[2]*unit(1.4f-(.61566f*ny+.78801f*nz))));
    rough=std::sqrt(sq(rough)+.036f*metal*sq(1-rough)*f.sun.power);
    const float nv=unit(.61566f*ny+.78801f*nz);
    const float horizon=unit(.5f+(2*nv*nz-.78801f)/(.42f+1.65f*rough));
    const float reflected[]{.74f,.86f,1};
    const float rim=sq(sq(1-nv))*(1-nv)*(1-.7f*rough);
    float rgb[3]{};
    for (int c=0;c<3;++c) {
        base[c]=sq(base[c]+(f.team[c]*(.34f+1.25f*luma)-base[c])*(orm.a/255.f));
        const float env=std::lerp(f.bounce[c],reflected[c],horizon)*
            (1+.18f*(1-rough)*(nx*f.sun.x+ny*f.sun.y)*f.sun.power);
        const float f0=std::lerp(.04f,base[c],metal);
        const float fresnel=f0+(1-f0)*rim;
        const float ambient=base[c]*(.28f+.18f*unit(nz))*(1-.66f*metal)+(1-f.omit[2])*env*fresnel*(.95f-.45f*rough);
        rgb[c]=ambient*(f.omit[3]?1.f:.12f+.88f*orm.r/255)*f.sky[c]+f.sky[3];
    }
    auto light=[&](float u,float v,float w,float gain,const float* tint) {
        const float diffuse=nx*u+ny*v+nz*w;
        if (diffuse<=0 || gain<=0) return;
        v+=.61566f;w+=.78801f;
        const float cosine=unit((nx*u+ny*v+nz*w)/std::sqrt(std::max(.0001f,u*u+v*v+w*w)));
        const float specular=sq(1/(1+(1-cosine)*(9+180*sq(1-rough))))*(2.2f-rough);
        for (int c=0;c<3;++c)
            rgb[c]+=gain*diffuse*tint[c]*(base[c]*(1-metal)+(1-f.omit[2])*specular*(.04f*(1-metal)+base[c]*metal));
    };
    float direct=f.sun.power;
    if (f.team[3]>0) {
        const int cells=f.team[3]>1.5f?32:16;
        const float u=std::clamp(x*cells/f.layout[1]-.5f,0.f,float(cells-1));
        const float v=std::clamp((y-z*.61566f)*cells/f.layout[1]-.5f,0.f,float(cells-1));
        const int l=int(u),r=std::min(l+1,cells-1);
        auto rowAt=[&](int j) {
            return std::lerp(f.attenuation(l,j),f.attenuation(r,j),u-l);
        };
        direct*=1-std::lerp(rowAt(int(v)),rowAt(std::min(int(v)+1,cells-1)),v-int(v));
    }
    light(f.sun.x,f.sun.y,f.sun.z,direct,f.direct);
    if (f.moon.power>0) light(f.moon.x,f.moon.y,f.moon.z,f.moon.power,f.lunar);
    // The first-bounce mask is a reflectance fraction, not a self-lit surface.
    if (em.a==31 && f.gates[31]<0) {
        const float day=unit(f.sun.power);
        const float weight=std::lerp(em.b/255.f,std::lerp(em.r/255.f,em.g/255.f,day),unit(day*4));
        const float gray=.2126f*rgb[0]+.7152f*rgb[1]+.0722f*rgb[2];
        for (int c=0;c<3;++c) rgb[c]=std::lerp(rgb[c],gray*(.24f+1.48f*f.team[c]),weight);
    }
    const float luminance=.2126f*rgb[0]+.7152f*rgb[1]+.0722f*rgb[2];
    for (float& c:rgb) c=std::max(0.f,std::lerp(c,luminance,f.grade[3])*(1+f.grade[2]));
    for (int k=0;k<lights.count;++k) {
        const int i=lights.ids[k];
        auto& q=f.lamps[i];
        const float dx=q[0]-x,dy=q[1]-y,dz=q[2]-z,d2=std::max(.001f,dx*dx+dy*dy+dz*dz);
        const float lens=f.micro[i/4][i%4];
        if (lens>0) {
            const float core=unit(1-(sq(dx)+sq(dy-dz*.61566f))*lens);
            const float glow=f.radiance[i][3]*(1.45f*sq(core)+.09f*sq(unit(1-d2*q[3])));
            for (int c=0;c<3;++c) rgb[c]+=glow*f.radiance[i][c];
        }
        if (d2*q[3]>=1) continue;
        if (lens<0) {
            const float bounce=-lens*f.radiance[i][3]*sq(1-d2*q[3])*(orm.r/255.f)*(1-.60f*metal);
            for (int c=0;c<3;++c) rgb[c]+=bounce*f.radiance[i][c]*base[c];
        }
        const float inv=1/std::sqrt(d2);
        light(dx*inv,dy*inv,dz*inv,sq(1-d2*q[3])*f.radiance[i][3],f.radiance[i]);
    }
    const float gain=em.a==31 && f.gates[31]<0?0.f:2.5f*f.gates[em.a]*(1-f.grade[0]);
    rgb[0]+=gain*sq(em.r/255.f);rgb[1]+=gain*sq(em.g/255.f);rgb[2]+=gain*sq(em.b/255.f);
    return {film(rgb[0]),film(rgb[1]),film(rgb[2]),p->a};
}
}
// History belongs to the receiver, not to the recycled pose texture. Two
// different teams may share that texture even within one frame. The SDL
// streaming texture itself is write-only. Do not reuse across LOD blends.
struct SurfaceFrame::LitRows {
    LightArgs prior{};
    std::vector<SDL_Color> source,pixels;
    std::vector<LightList> lights;
    static LightArgs invariant(LightArgs a) {
        // Lamps and emission switches are tested locally below.
        std::memset(a.gates,0,sizeof(a.gates));
        std::memset(a.lamps,0,sizeof(a.lamps));
        std::memset(a.radiance,0,sizeof(a.radiance));
        std::memset(a.micro,0,sizeof(a.micro));
        std::memset(a.shade,0,sizeof(a.shade));
        return a;
    }
    // shade() bilinearly samples the receiver in normalized canvas space.
    // Compare its entire tap rectangle, including a conservative border for
    // projection rounding. A changing hook need not invalidate the roof.
    bool sameShadow(const LightArgs& now,int x,int y,int side,int n) const {
        const int cells=now.team[3]>1.5f?32:16;
        const int left=std::max(0,x*cells/n-1),top=std::max(0,y*cells/n-1);
        const int end=std::min(cells,(x+side)*cells/n+2),bottom=std::min(cells,(y+side)*cells/n+2);
        for (int j=top;j<bottom;++j) for (int i=left;i<end;++i)
            if (now.attenuation(i,j)!=prior.attenuation(i,j)) return false;
        return true;
    }
    bool sameBin(const LightArgs& now,const LightList& list,int index) const {
        const auto& prev=lights[index];
        if (prev.count!=list.count) return false;
        for (int k=0;k<list.count;++k) {
            const int i=list.ids[k],j=prev.ids[k];
            if (std::memcmp(now.lamps[i],prior.lamps[j],sizeof(now.lamps[i])) ||
                std::memcmp(now.radiance[i],prior.radiance[j],sizeof(now.radiance[i])) ||
                now.micro[i/4][i%4]!=prior.micro[j/4][j%4]) return false;
        }
        return true;
    }
};
bool SurfaceFrame::read(const fs::path& path) {
    std::error_code ec;
    auto length=fs::file_size(path,ec);
    if (ec || length>18*1024*1024) return false;
    std::ifstream in(path,std::ios::binary);
    return parse(in,length,false);
}
bool SurfaceFrame::parse(std::istream& in,std::uintmax_t length,bool bank) {
    in.imbue(std::locale::classic());
    char id[4]{};
    int total;
    if (!in.read(id,4)) return false;
    if ((std::string_view(id,4)=="WI7C")!=bank) return false;
    const bool packed=bank || std::string_view(id,4)=="WI7B";
    if ((!packed && std::string_view(id,4)!="WI7A") ||
        !(in>>n>>cols>>rows>>span>>ax>>ay>>maxZ>>total) ||
        n<2 || n>1024 || cols<1 || rows<1 || cols>8 || rows>8 ||
        !(span>=8 && span<=320 && ax>=0 && ay>=0 && ax<=n && ay<=n && maxZ>0 && maxZ<=256) ||
        total<0 || total>32) return false;
    int controls=0,pieces=0;
    if (packed && (!(in>>controls>>pieces) || controls<0 || controls>24 || pieces<0 || pieces>12)) return false;
    for (int i=0;i<total;++i) {
        Socket s{};
        if (!(in>>s.group>>s.x>>s.y>>s.z>>s.radius>>s.r>>s.g>>s.b>>s.gain) ||
            s.group<0 || s.group>=(packed?64:16) || !(s.x>=-span && s.x<=span && s.y>=-span && s.y<=span &&
            s.z>=0 && s.z<=256 && s.radius>0 && s.radius<=256 &&
            s.r>=0 && s.r<=1 && s.g>=0 && s.g<=1 && s.b>=0 && s.b<=1 && s.gain>=0 && s.gain<=16)) return false;
        const int flag=packed?32:8;
        s.ground=(s.group&flag)!=0; s.group&=flag-1;
        if (s.group>=8+controls) return false;
        sockets.push_back(s);
    }
    for (int i=0;i<controls;++i) {
        Circuit c{};
        int count=0;
        if (!(in>>c.trigger>>c.supply>>c.mask>>c.period>>c.phase>>count) ||
            c.trigger<0 || c.trigger>12 || c.supply<0 || c.supply>2 || c.mask<0 || c.mask>3 ||
            c.period<1 || c.period>36000 || c.phase<0 || c.phase>=c.period || count<1 || count>128) return false;
        c.curve.resize(count);
        for (float& value:c.curve) if (!(in>>value) || !(value>=0 && value<=4)) return false;
        circuits.push_back(std::move(c));
    }
    for (int i=0;i<pieces;++i) {
        Part p{};
        in.width(34);
        if (!(in>>p.name>>p.front>>p.clock>>p.fps>>p.count>>p.phase) || p.name.empty() ||
            p.name.size()>32 || p.name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos ||
            p.front<0 || p.front>1 || p.clock<0 || p.clock>1 || p.fps<1 || p.fps>60 ||
            p.count<1 || p.count>720 || p.phase<0 || p.phase>=p.count) return false;
        parts.push_back(std::move(p));
    }
    if (in.get()!='\n' || in.tellg()<0 || std::uintmax_t(in.tellg())>65536) return false;
    if (packed && in.peek()=='E') {
        std::string marker;
        int lanes=0;
        in.width(6);
        if (!(in>>marker>>lanes) || marker!="EXIT" || lanes<1 || lanes>2) return false;
        thresholds.resize(lanes);
        for (auto& p:thresholds)
            if (!(in>>p.x>>p.y) || !(std::abs(p.x)<=span && std::abs(p.y)<=span)) return false;
        if (in.get()!='\n') return false;
    }
    if (packed && in.peek()=='S') {
        std::string marker;
        int vertices=0,points=0;
        in.width(6);
        if (!(in>>marker>>vertices>>points) || marker!="SITE" ||
            (vertices!=0 && (vertices<3 || vertices>64)) || points<0 || points>16) return false;
        foundation.resize(vertices);
        for (auto& p:foundation)
            if (!(in>>p.x>>p.y) || !(std::abs(p.x)<=span && std::abs(p.y)<=span)) return false;
        emitters.resize(points);
        for (auto& p:emitters) {
            if (!(in>>p.type>>p.x>>p.y>>p.z>>p.dx>>p.dy>>p.dz>>p.gain) ||
                p.type<0 || p.type>6 || !(std::abs(p.x)<=span && std::abs(p.y)<=span &&
                p.z>=0 && p.z<=256 && p.gain>=0 && p.gain<=2 &&
                std::abs(p.dx*p.dx+p.dy*p.dy+p.dz*p.dz-1)<.002f)) return false;
        }
        if (in.get()!='\n' || in.tellg()<0 || std::uintmax_t(in.tellg())>65536) return false;
    }
    if (bank && in.peek()=='C') {
        std::string marker;
        int bytes=0;
        const int extent=int(std::ceil(span));
        in.width(6);
        if (!(in>>marker>>shiftX>>shiftY>>bytes) || marker!="CAST" || in.get()!='\n' ||
            !(std::abs(shiftX)<=cols*8 && std::abs(shiftY)<=rows*8) || bytes!=extent*extent*2) return false;
        static_assert(sizeof(Caster)==2);
        columns.resize(extent*extent);
        if (!in.read(reinterpret_cast<char*>(columns.data()),bytes)) return false;
    }
    if (bank && in.peek()=='M') {
        std::string marker;
        const int extent=int(std::ceil(span));
        int cells=0;
        in.width(6);
        if (!(in>>marker>>cells>>nozzle[0]>>nozzle[1]>>nozzle[2]) || marker!="MOVE" ||
            in.get()!='\n' || cells<1 || cells>extent*extent ||
            !(sq(nozzle[0])+sq(nozzle[1])+sq(nozzle[2])<=1.001f)) return false;
        static_assert(sizeof(Interval)==8);
        moving.resize(cells);
        if (!in.read(reinterpret_cast<char*>(moving.data()),cells*8)) return false;
        int previous=-1;
        for (const auto& c:moving) {
            const int index=c.y*extent+c.x;
            if (c.x>=extent || c.y>=extent || c.high>254 || c.high==0 ||
                c.low>c.high || index<=previous) return false;
            previous=index;
        }
    }
    if (in.tellg()<0 || std::uintmax_t(in.tellg())>length) return false;
    const auto left=length-std::uintmax_t(in.tellg());
    rect={0,0,n,n};
    if (!bank) atlas.resize(4*n*n);
    if (bank) {
        std::string marker;
        int x=0,y=0,w=0,h=0;
        in.width(6);
        if (!(in>>marker>>x>>y>>w>>h) || marker!="RECT" || in.get()!='\n' ||
            w<1 || h<1 || w>n || h>n || x<0 || y<0 || x>n-w || y>n-h ||
            std::uintmax_t(in.tellg())+16*w*h!=length) return false;
        rect={x,y,w,h};
        atlas.resize(4*w*h);
        for (int offset:{0,w,2*w*h,2*w*h+w}) for (int j=0;j<h;++j)
            if (!in.read(reinterpret_cast<char*>(atlas.data()+offset+2*w*j),4*w)) return false;
    } else if (!packed) {
        if (left!=std::uintmax_t(16*n*n) || !in.read(reinterpret_cast<char*>(atlas.data()),16*n*n)) return false;
    } else {
        // Check IHDR before asking SDL to allocate. Preserve all bytes of
        // RGBA including the discrete ID stored in emission alpha.
        if (left<45 || left>std::uintmax_t(17*n*n+65536)) return false;
        std::vector<Uint8> raw(static_cast<std::size_t>(left));
        if (!in.read(reinterpret_cast<char*>(raw.data()),std::streamsize(left)) ||
            std::memcmp(raw.data(),"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16)!=0) return false;
        auto sizeAt=[&](int i) { return !raw[i] && !raw[i+1] && raw[i+2]*256+raw[i+3]==2*n; };
        if (!sizeAt(16) || !sizeAt(20) || raw[24]!=8 || raw[25]!=6) return false;
        auto* io=SDL_IOFromConstMem(raw.data(),raw.size());
        using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
        Surface decoded(io?SDL_LoadPNG_IO(io,true):nullptr,SDL_DestroySurface);
        if (!decoded || decoded->w!=2*n || decoded->h!=2*n) return false;
        if (decoded->format!=SDL_PIXELFORMAT_RGBA32)
            decoded.reset(SDL_ConvertSurface(decoded.get(),SDL_PIXELFORMAT_RGBA32));
        if (!decoded) return false;
        for (int y=0;y<2*n;++y)
            std::memcpy(atlas.data()+2*n*y,static_cast<const Uint8*>(decoded->pixels)+decoded->pitch*y,8*n);
    }
    bool visible=false;
    for (int j=0;j<rect.h;++j) for (int i=0;i<rect.w;++i) {
        const int at=j*2*rect.w+i;
        if (atlas[at+2*rect.w*rect.h+rect.w].a>=8+controls) return false;
        if (atlas[at].a) visible=true;
    }
    return visible;
}
bool SurfaceFrame::prepare(SDL_Renderer* r,bool gpu) {
    const int w=rect.w,h=rect.h;
    auto upload=[&](int colsPx,int rowsPx,const SDL_Color* pixels) {
        Tex7 tex(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,colsPx,rowsPx),SDL_DestroyTexture);
        if (!(tex && SDL_UpdateTexture(tex.get(),nullptr,pixels,4*colsPx) &&
            SDL_SetTextureBlendMode(tex.get(),SDL_BLENDMODE_BLEND) && SDL_SetTextureScaleMode(tex.get(),SDL_SCALEMODE_LINEAR)))
            throw std::runtime_error("material window upload failed");
        return tex;
    };
    if (refreshProjection && image && !SDL_UpdateTexture(image.get(),nullptr,atlas.data(),8*w)) return false;
    if (gpu && !image) image=upload(2*w,2*h,atlas.data());
    if (!silhouette || refreshProjection) {
        material::Image alpha(w*h);
        for (int y=0;y<h;++y) for (int x=0;x<w;++x)
            alpha[y*w+x]={255,255,255,atlas[2*y*w+x].a};
        if (!silhouette) silhouette=upload(w,h,alpha.data());
        else if (!SDL_UpdateTexture(silhouette.get(),nullptr,alpha.data(),4*w)) return false;
        refreshProjection=false;
    }
    return silhouette && (!gpu || image);
}
bool SurfaceFrame::draw(SDL_Renderer* r,const SDL_FRect& dst,const LightArgs& args,bool gpu,float opacity,const SurfaceFrame* lower,
                        std::shared_ptr<LitRows>* history) {
    if (!prepare(r,gpu)) return false;
    const int w=rect.w,h=rect.h;
    const SDL_FRect region=window(dst);
    if (gpu) {
        const SDL_FRect src{0,0,float(w),float(h)};
        // One SDL sampler. Stack the lower atlas underneath, at its native
        // texel pitch. Never alpha-over two partially transparent silhouettes.
        if (lower && (!pair || mate!=lower->name)) {
            Tex7 joined(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,
                                          2*std::max(w,lower->rect.w),2*(h+lower->rect.h)),SDL_DestroyTexture);
            const SDL_Rect top{0,0,2*w,2*h},bottom{0,2*h,2*lower->rect.w,2*lower->rect.h};
            if (!joined || !SDL_SetTextureScaleMode(joined.get(),SDL_SCALEMODE_LINEAR) ||
                !SDL_SetTextureBlendMode(joined.get(),SDL_BLENDMODE_BLEND) ||
                !SDL_UpdateTexture(joined.get(),&top,atlas.data(),8*w) ||
                !SDL_UpdateTexture(joined.get(),&bottom,lower->atlas.data(),8*lower->rect.w)) return false;
            pairBytes=std::size_t(joined->w)*joined->h*sizeof(SDL_Color);
            pair=std::move(joined);
            mate=lower->name;
        }
        auto* target=lower?pair.get():image.get();
        return target && SDL_SetTextureAlphaModFloat(target,opacity) &&
               SDL_RenderTexture(r,target,&src,&region);
    }
    if (!software) {
        software.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,w,h),SDL_DestroyTexture);
        if (!software || !SDL_SetTextureBlendMode(software.get(),SDL_BLENDMODE_BLEND)) return false;
    }
    void* out=nullptr;
    int pitch=0;
    if (!SDL_LockTexture(software.get(),nullptr,&out,&pitch)) return false;
    constexpr int block=32;
    const int nx=(w+block-1)/block,ny=(h+block-1)/block;
    std::vector<LightList> bins(nx*ny);
    const float blockSpan=block*span/n;
    for (int i=0;i<34 && args.radiance[i][3]>0;++i) {
        const auto& lamp=args.lamps[i];
        const float cx=lamp[0]-rect.x*span/n,cy=lamp[1]-.61566f*lamp[2]-rect.y*span/n;
        const float lens=args.micro[i/4][i%4];
        const float radius=lamp[3]>0?1.2f/std::sqrt(lamp[3]):0;
        const float reach=.01f+std::max(radius,lens>0?1.f/std::sqrt(lens):0.f);
        for (int j=0;j<ny;++j) for (int k=0;k<nx;++k) {
            if (radius>0 && (cx+reach<blockSpan*k || cx-reach>blockSpan*(k+1) ||
                             cy+reach<blockSpan*j || cy-reach>blockSpan*(j+1))) continue;
            auto& list=bins[j*nx+k];
            list.ids[list.count++]=i;
        }
    }
    if (history && !*history) *history=std::make_shared<LitRows>();
    auto* saved=history?history->get():nullptr;
    std::vector<Uint8> clean;
    Uint32 changed=0;
    if (saved) {
        const auto previous=LitRows::invariant(saved->prior),current=LitRows::invariant(args);
        if (saved->source.size()==atlas.size() && saved->lights.size()==bins.size() &&
            !std::memcmp(&previous,&current,sizeof(current))) {
            clean.resize(bins.size());
            const bool shadows=args.team[3]>0 &&
                std::memcmp(saved->prior.shade,args.shade,sizeof(args.shade))!=0;
            for (int j=0;j<int(clean.size());++j) {
                clean[j]=saved->sameBin(args,bins[j],j) &&
                    (!shadows || saved->sameShadow(args,rect.x+(j%nx)*block,rect.y+(j/nx)*block,block,n));
            }
            for (int k=0;k<32;++k) if (saved->prior.gates[k]!=args.gates[k]) changed|=1u<<k;
        }
        saved->pixels.resize(w*h);
        saved->source.resize(atlas.size());
    }
    // Lock/present remain on the render thread. Independent scanlines
    // evaluate the full material, lights and alpha at the native tier.
    const auto scan=[&](int y) {
        auto* row=reinterpret_cast<SDL_Color*>(static_cast<Uint8*>(out)+y*pitch);
        for (int x=0;x<w;) {
            const int bin=(y/block)*nx+x/block;
            if (saved && x%block==0) {
                // Each worker owns disjoint rows across all four planes.
                // Refresh changed spans even under a dirty light so the next
                // frame never sees a stale source or needs a full atlas copy.
                const int len=std::min(w-x,block),start=2*y*w+x;
                bool same=!clean.empty() && clean[bin];
                for (const int offset:{0,w,2*w*h,2*w*h+w}) {
                    const int idx=start+offset;
                    if (clean.empty() || std::memcmp(atlas.data()+idx,saved->source.data()+idx,len*sizeof(SDL_Color))) {
                        std::copy_n(atlas.data()+idx,len,saved->source.data()+idx);
                        same=false;
                    }
                }
                if (same && changed) for (int j=0;j<len;++j) {
                    const auto& em=atlas[start+2*w*h+w+j];
                    if ((em.r || em.g || em.b) && (changed & (1u<<em.a))) {same=false;break;}
                }
                if (same) {
                    std::copy_n(saved->pixels.data()+y*w+x,len,row+x);
                    x+=len;continue;
                }
            }
            const float u=(x+rect.x+.5f)/n,v=(y+rect.y+.5f)/n;
            const auto& lights=bins[(y/block)*nx+x/block];
            auto c=shade(args,lights,atlas.data()+2*y*w+x,w,h,u*span,v*span);
            if (lower) {
                const auto& box=lower->rect;
                const int i=int(u*lower->n)-box.x,j=int(v*lower->n)-box.y;
                SDL_Color d{};
                if (i>=0 && i<box.w && j>=0 && j<box.h)
                    d=shade(args,lights,lower->atlas.data()+2*box.w*j+i,box.w,box.h,u*span,v*span);
                const float a=d.a*(1-args.lod[1]),b=c.a*args.lod[1];
                const auto channel=[&](float p,float q){return Uint8((a*p+b*q)/std::max(.001f,a+b)+.5f);};
                c={channel(d.r,c.r),channel(d.g,c.g),channel(d.b,c.b),Uint8(a+b+.5f)};
            }
            row[x]=c;
            if (saved) saved->pixels[y*w+x]=c;
            ++x;
        }
    };
#ifdef _MSC_VER
    if (w*h>=32768) {
        std::array<int,64> bands{};
        for (int i=0;i<64;++i) bands[i]=i;
        std::for_each(std::execution::par,bands.begin(),bands.end(),[&](int b) {
            for (int y=b*h/64;y<(b+1)*h/64;++y) scan(y);
        });
    } else
#endif
    for (int y=0;y<h;++y) scan(y);
    if (saved) {
        saved->prior=args;
        saved->lights=std::move(bins);
    }
    SoftwareField field;
    const bool drawn=w*h>=32768 && field.acquire(r) && field.blit(region,w,h,out,pitch,opacity);
    SDL_UnlockTexture(software.get());
    return drawn || (SDL_SetTextureAlphaModFloat(software.get(),opacity) &&
                     SDL_RenderTexture(r,software.get(),nullptr,&region));
}
bool Materials::Bank::load(const fs::path& dir,const std::string& prefix,std::map<std::string,std::string>& aliases) {
    std::ifstream index(dir/"frames.idx");
    file.open(dir/"frames.wi7c",std::ios::binary|std::ios::ate);
    std::string label;
    int total=0;
    const auto size=std::int64_t(file.tellg());
    index.width(6);
    if (size<1 || !(index>>label>>total) || label!="WI7C" || total<1 || total>150000) return false;
    std::map<std::string,std::string> refs;
    for (int j=0;j<total;++j) {
        std::string key,target;
        Range r{};
        index.width(161);index>>key;index.width(161);
        if (!(index>>target>>r.offset>>r.length) || r.length<32 || r.length>18*1024*1024 ||
            r.offset<0 || r.offset>size-r.length) return false;
        for (const auto* p:{&key,&target})
            if (!p->ends_with(".wi7") || p->find("..")!=std::string::npos ||
                p->find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_/." )!=std::string::npos)
                return false;
        if (key.substr(0,key.rfind('/'))!=target.substr(0,target.rfind('/'))) return false;
        if (!refs.emplace(prefix+key,prefix+target).second) return false;
        const auto [it,added]=ranges.emplace(prefix+target,r);
        if (!added && (it->second.offset!=r.offset || it->second.length!=r.length)) return false;
    }
    for (const auto& [key,target]:refs) {
        auto original=refs.find(target);
        if (original==refs.end() || original->second!=target) return false;
        if (key!=target) aliases[key]=target;
    }
    return true;
}
bool Materials::Bank::read(const std::string& name,SurfaceFrame& out) {
    const auto& r=ranges.at(name);
    file.clear();
    std::string record(std::size_t(r.length),'\0');
    if (!file.seekg(r.offset).read(record.data(),r.length)) return false;
    std::istringstream stream(std::move(record),std::ios::binary|std::ios::in);
    return out.parse(stream,r.length,true);
}
void Materials::scan(const fs::path& base) {
    root=base/"relight";
    std::error_code ec;
    for (int k:{generator,hq,hrc,vts,processor,warehouse,gatling,rocket}) {
        const auto dir=root/slotName(k);
        mounted[k]=fs::is_directory(dir,ec);
        if (mounted[k] && fs::is_regular_file(dir/"frames.idx",ec) &&
            !banks[k].load(dir,std::string(slotName(k))+"/",aliases)) {
            ++errors;banks.erase(k);
        }
    }
}
Materials::Frame Materials::assembly(int kind,int facing,int tier,bool sale,float builtFraction) {
    if (kind<hrc || kind>=count || !mounted[kind] || (kind==vts && facing<0)) return {};
    // Assembly poses only exist in the normal set, even for a damaged sale.
    const std::string dir=std::string(slotName(kind))+"/"+
        (facing>0?"angle-"+std::to_string(90*facing)+"/":"")+"normal/";
    auto [it,fresh]=clips.try_emplace(dir);
    auto& clip=it->second;
    if (fresh) {
        const auto path=root/dir/"assembly.txt";
        std::error_code ec;
        if (!fs::is_regular_file(path,ec)) return {};
        std::ifstream in(path);
        std::string magic,extra;
        int up=0,down=0;
        auto validCount=[](int n) {return n==0 || (n>=2 && n<=240);};
        if (fs::file_size(path,ec)>80 || !(in>>magic>>up>>down) || magic!="WI-R5" ||
            !validCount(up) || !validCount(down) || (!up && !down) || (in>>extra)) {
            ++errors; return {};
        }
        // A truncated export must not alternate between a pose and the
        // finished building. Check presence once, decode lazily into the LRU.
        const auto bank=banks.find(kind);
        auto complete=[&](const char* prefix,int samples) {
            for (int i=0;i<samples;++i) {
                bool found=false;
                for (int q=0;q<3 && !found;++q) {
                    const auto key=dir+prefix+std::to_string(i)+"-"+std::to_string(q)+".wi7";
                    found=bank!=banks.end()?bank->second.ranges.contains(key) || aliases.contains(key):
                                            fs::is_regular_file(root/key,ec);
                }
                if (!found) { ++errors; return 0; }
            }
            return samples;
        };
        clip={complete("build-",up),complete("sell-",down)};
    }
    const bool separate=sale && clip.sale;
    int& samples=separate?clip.sale:clip.frames;
    if (!samples) return {};
    const float t=unit(separate?1.f-builtFraction:builtFraction);
    const int sample=std::min(samples-1,int(t*samples));
    auto layer=get(kind,0,(separate?"sell-":"build-")+std::to_string(sample),tier,facing);
    if (!layer || !layer->parts.empty()) {
        if (layer) ++errors;
        samples=0;
        return {};
    }
    return layer;
}
void Materials::accountPair(const Frame& frame,std::size_t oldSize) {
    // Pending scene layers can outlive their entry in the LRU.
    if (oldSize==frame->pairBytes || std::find(cache.begin(),cache.end(),frame)==cache.end()) return;
    bytes=bytes-oldSize+frame->pairBytes;
    while (!cache.empty() && bytes>budget) {
        bytes-=cost(cache.back());
        cache.pop_back();
    }
}
Materials::Frame Materials::get(int kind,int state,const std::string& pose,int tier,int facing,const std::string& part) {
    if (kind<0 || kind>=count || !mounted[kind]) return nullptr;
    const char* condition=state==0?"normal":state==1?"damaged":"ruin";
    const std::string folder=std::string(slotName(kind))+"/"+
        (facing>0?"angle-"+std::to_string(90*facing)+"/":"")+condition+"/"+
        (part.empty()?"":"parts/"+part+"/");
    const std::string file=folder+pose;
    for (int quality:{tier,1,0,2}) {
        const std::string request=file+"-"+std::to_string(quality)+".wi7";
        if (unavailable.contains(request)) continue;
        auto name=request;
        // WI7R is one local hop, never a path or a recursive reference.
        const auto cached=aliases.find(request);
        if (cached!=aliases.end()) name=cached->second;
        for (int hop=int(cached!=aliases.end());hop<2;++hop) {
            for (auto it=cache.begin();it!=cache.end();++it) if ((*it)->name==name) {
                cache.splice(cache.begin(),cache,it);return cache.front();
            }
            const auto path=root/name;
            std::error_code ec;
            const auto bank=banks.find(kind);
            if (bank!=banks.end()) {
                if (!bank->second.ranges.contains(name)) break;
            } else if (!fs::is_regular_file(path,ec)) { if (hop) ++errors; break; }
            else if (!hop && fs::file_size(path,ec)<80) {
                std::ifstream ref(path,std::ios::binary);
                std::string label,target;
                if ((ref>>label>>target) && label=="WI7R" && target.size()<=40 &&
                    target.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==std::string::npos &&
                    target.ends_with("-"+std::to_string(quality)) && ref.get()=='\n' && ref.peek()==EOF) {
                    name=folder+target+".wi7"; aliases[request]=name; continue;
                }
            }
            const auto started=SDL_GetTicksNS();
            auto item=std::make_shared<SurfaceFrame>();
            const auto& d=footprint(kind,facing);
            if ((bank==banks.end()?item->read(path):bank->second.read(name,*item)) && item->cols==d.w && item->rows==d.h &&
                (item->thresholds.empty() || (part.empty() && factory(kind) &&
                    item->thresholds.size()==std::size_t(kind==hrc?2:1)))) {
                decodeNS+=SDL_GetTicksNS()-started;
                ++decodes;
                while (!cache.empty() && bytes+cost(item)>budget) {
                    bytes-=cost(cache.back());cache.pop_back();
                }
                bytes+=cost(item);
                item->name=name;
                cache.push_front(item);return item;
            }
            ++errors;
            break;
        }
        unavailable.insert(request);
    }
    return nullptr;
}
}
