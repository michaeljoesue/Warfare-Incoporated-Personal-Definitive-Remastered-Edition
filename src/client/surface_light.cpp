#include "surface_light.hpp"
#include "structure_art.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <locale>
#include <string_view>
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
Pipeline::Pipeline(SDL_Renderer* r) {
#ifdef WI_LIGHT_DXIL
    if (std::string_view(SDL_GetRendererName(r))!="gpu") return;
    device=SDL_GetGPURendererDevice(r);
    if (!device || !(SDL_GetGPUShaderFormats(device)&SDL_GPU_SHADERFORMAT_DXIL)) return;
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
constexpr std::size_t budget=96*1024*1024;
const char* slotName(int k) {
    switch (k) {
    case generator:return "generator";
    case hq:return "yard";
    case hrc:return "barracks";
    case vts:return "warfactory";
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
SDL_Color shade(const LightArgs& f,const SDL_Color* p,int n,float x,float y) {
    if (!p->a) return {};
    const auto ns=p[n],orm=p[2*n*n],em=p[2*n*n+n];
    float nx=ns.r/127.5f-1,ny=ns.g/127.5f-1,nz=ns.b/127.5f-1;
    const float norm=1/std::sqrt(nx*nx+ny*ny+nz*nz);
    nx*=norm;ny*=norm;nz*=norm;
    const float z=ns.a*f.layout[2]/255;
    y+=z*.61566f;
    float base[]{p->r/255.f,p->g/255.f,p->b/255.f};
    const float luma=.2126f*base[0]+.7152f*base[1]+.0722f*base[2];
    const float rough=orm.g/255.f,metal=orm.b/255.f;
    float rgb[3]{};
    for (int c=0;c<3;++c) {
        base[c]=sq(base[c]+(f.team[c]*(.34f+1.25f*luma)-base[c])*(orm.a/255.f));
        rgb[c]=base[c]*(.26f+.14f*unit(nz))*orm.r/255*f.sky[c]+f.sky[3];
    }
    auto light=[&](float u,float v,float w,float gain,const float* tint) {
        const float diffuse=nx*u+ny*v+nz*w;
        if (diffuse<=0 || gain<=0) return;
        v+=.61566f;w+=.78801f;
        const float cosine=unit((nx*u+ny*v+nz*w)/std::sqrt(std::max(.0001f,u*u+v*v+w*w)));
        const float specular=sq(1/(1+(1-cosine)*(9+180*sq(1-rough))))*(2.2f-rough);
        for (int c=0;c<3;++c)
            rgb[c]+=gain*diffuse*tint[c]*(base[c]*(1-metal)+specular*(.04f*(1-metal)+base[c]*metal));
    };
    const float tint[]{1.32f-.28f*f.sun.z,.76f+.24f*f.sun.z,.42f+.52f*f.sun.z};
    light(f.sun.x,f.sun.y,f.sun.z,f.sun.power,tint);
    for (int i=0;i<8 && f.radiance[i][3]>0;++i) {
        auto& q=f.lamps[i];
        const float dx=q[0]-x,dy=q[1]-y,dz=q[2]-z,d2=std::max(.001f,dx*dx+dy*dy+dz*dz);
        if (d2*q[3]>=1) continue;
        const float inv=1/std::sqrt(d2);
        light(dx*inv,dy*inv,dz*inv,sq(1-d2*q[3])*f.radiance[i][3],f.radiance[i]);
    }
    const float gain=2.5f*f.gates[em.a];
    return {film(rgb[0]+gain*sq(em.r/255.f)),film(rgb[1]+gain*sq(em.g/255.f)),
            film(rgb[2]+gain*sq(em.b/255.f)),p->a};
}
}
bool SurfaceFrame::read(const fs::path& path) {
    std::error_code ec;
    auto length=fs::file_size(path,ec);
    if (ec || length>16*1024*1024+4096) return false;
    std::ifstream in(path,std::ios::binary);
    in.imbue(std::locale::classic());
    char id[4]{};
    int total;
    if (!in.read(id,4) || std::string_view(id,4)!="WI7A" ||
        !(in>>n>>cols>>rows>>span>>ax>>ay>>maxZ>>total) ||
        n<2 || n>1024 || cols<1 || rows<1 || cols>8 || rows>8 ||
        !(span>=8 && span<=320 && ax>=0 && ay>=0 && ax<=n && ay<=n && maxZ>0 && maxZ<=256) ||
        total<0 || total>32) return false;
    for (int i=0;i<total;++i) {
        Socket s{};
        if (!(in>>s.group>>s.x>>s.y>>s.z>>s.radius>>s.r>>s.g>>s.b>>s.gain) ||
            s.group<0 || s.group>=16 || !(s.x>=-span && s.x<=span && s.y>=-span && s.y<=span &&
            s.z>=0 && s.z<=256 && s.radius>0 && s.radius<=256 &&
            s.r>=0 && s.r<=1 && s.g>=0 && s.g<=1 && s.b>=0 && s.b<=1 && s.gain>=0 && s.gain<=16)) return false;
        s.ground=(s.group&8)!=0; s.group&=7;
        sockets.push_back(s);
    }
    if (in.get()!='\n' || length!=std::uintmax_t(in.tellg())+16*n*n) return false;
    atlas.resize(4*n*n);
    if (!in.read(reinterpret_cast<char*>(atlas.data()),16*n*n)) return false;
    bool visible=false;
    for (int j=0;j<n;++j) for (int i=0;i<n;++i) {
        const int at=j*2*n+i;
        if (atlas[at+2*n*n+n].a>7) return false;
        if (atlas[at].a) visible=true;
    }
    return visible;
}
bool SurfaceFrame::draw(SDL_Renderer* r,const SDL_FRect& dst,const LightArgs& args,bool gpu,float opacity) {
    if (!silhouette) {
        material::Image alpha(n*n);
        for (int y=0;y<n;++y) std::copy_n(atlas.data()+2*y*n,n,alpha.data()+y*n);
        silhouette=material::silhouette(r,alpha,n);
    }
    if (gpu) {
        if (!image) image=material::texture(r,atlas,2*n);
        const SDL_FRect src{0,0,float(n),float(n)};
        return image && SDL_SetTextureAlphaModFloat(image.get(),opacity) &&
               SDL_RenderTexture(r,image.get(),&src,&dst);
    }
    if (!software) {
        software.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,n,n),SDL_DestroyTexture);
        if (!software || !SDL_SetTextureBlendMode(software.get(),SDL_BLENDMODE_BLEND)) return false;
    }
    void* out=nullptr;
    int pitch=0;
    if (!SDL_LockTexture(software.get(),nullptr,&out,&pitch)) return false;
    for (int y=0;y<n;++y) {
        auto* row=reinterpret_cast<SDL_Color*>(static_cast<Uint8*>(out)+y*pitch);
        for (int x=0;x<n;++x) row[x]=shade(args,atlas.data()+2*y*n+x,n,(x+.5f)*span/n,(y+.5f)*span/n);
    }
    SDL_UnlockTexture(software.get());
    return SDL_SetTextureAlphaModFloat(software.get(),opacity) && SDL_RenderTexture(r,software.get(),nullptr,&dst);
}
void Materials::scan(const fs::path& base) {
    root=base/"relight";
    std::error_code ec;
    for (int k:{generator,hq,hrc,vts}) mounted[k]=fs::is_directory(root/slotName(k),ec);
}
SurfaceFrame* Materials::get(int kind,int state,const std::string& pose,int tier) {
    if (kind<0 || kind>=count || !mounted[kind]) return nullptr;
    const char* condition=state==0?"normal":state==1?"damaged":"ruin";
    const std::string file=std::string(slotName(kind))+"/"+condition+"/"+pose;
    for (int quality:{tier,1,0,2}) {
        const auto name=file+"-"+std::to_string(quality)+".wi7";
        if (unavailable.contains(name)) continue;
        for (auto it=cache.begin();it!=cache.end();++it) if (it->name==name) {
            cache.splice(cache.begin(),cache,it);return &cache.front();
        }
        const auto path=root/name;
        std::error_code ec;
        if (fs::is_regular_file(path,ec)) {
            SurfaceFrame item;
            // Art cannot silently change a live footprint or its exit rule.
            if (item.read(path) && item.cols==spec[kind].w && item.rows==spec[kind].h) {
                auto cost=[](const SurfaceFrame& s){return s.atlas.size()*sizeof(SDL_Color)*3;};
                while (!cache.empty() && bytes+cost(item)>budget) {
                    bytes-=cost(cache.back());cache.pop_back();
                }
                bytes+=cost(item);
                item.name=name;
                cache.push_front(std::move(item));return &cache.front();
            }
            ++errors;
        }
        unavailable.insert(name);
    }
    return nullptr;
}
}
