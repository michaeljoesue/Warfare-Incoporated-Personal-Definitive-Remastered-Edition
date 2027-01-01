#include "basin_view.hpp"
#include "canvas.hpp"
#include "sequence.hpp"
#include "software_field.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cstring>
#include <sstream>

namespace wi::basin::ui {
namespace {
namespace fs=std::filesystem;
constexpr const char* stems[]{"","","","tmac","ltank","troc","mtank","artillery","miner","mobilehq","","proc","","","VTS","Warehouse","walls","mtower","rtower"};
static_assert(std::size(stems)==count);
constexpr int vacuum=count+3;
constexpr int code(int k,int s) { return k*64+s; }
// The map art was painted for 24 pixel tiles. The game's own build scales it
// to 32, except menu pictures.
constexpr float artScale=4.f/3;
struct Sheet { int k; const char* stem; };
constexpr Sheet sheets[]={{guard,"sri"},{trooper,"lri"},{raider,"spi"},
    {eagle,"tmac"},{broadsword,"ltank"},{hydra,"troc"},{liberator,"mtank"},{cyclops,"artillery"},
    {bullpup,"miner"},{dominion,"mobilehq"},{processor,"proc"},
    {vts,"vts"},{warehouse,"warehouse"},{wall,"walls"},
    {gatling,"mtower"},{rocket,"rtower"},{vacuum,"vacuum"},
    {sparks,"bullet"},{missile,"rocket"},{burst,"vexplosion"},
    {blast,"sexplosion"},{dust,"ricochet"},{targetRing,"movetarget"},{slug,"tankshot"},
    {shell,"artilleryshot"},{plume,"smoke"}};
std::string lower(std::string s) { for (char& c:s) if (c>='A' && c<='Z') c=char(c+32); return s; }
std::string bytes(const fs::path& path,std::size_t max) {
    std::error_code error;
    const auto size=fs::file_size(path,error);
    if (error || !size || size>max) return {};
    std::ifstream file(path,std::ios::binary);
    std::string data(std::size_t(size),'\0');
    if (!file.read(data.data(),std::streamsize(size))) return {};
    return data;
}
// Legacy sprites are tiny. Submitting thousands of separate colour
// textures stalls the first visible frame and prevents batching vehicles.
// Share immutable nearest-filter pages. Keep one guard texel on every edge.
class Pages {
    static constexpr int span=1024;
    SDL_Renderer* renderer;
    std::shared_ptr<SDL_Texture> page;
    std::vector<Uint32> pixels;
    int x=0,y=0,row=0;
public:
    explicit Pages(SDL_Renderer* r):renderer(r) {}
    void finish() {
        if (!page) return;
        SDL_Rect area{0,0,span,y+row};
        wi::ui::require(SDL_UpdateTexture(page.get(),&area,pixels.data(),4*span));
        page.reset();
        x=y=row=0;
    }
    bool store(SDL_Surface* s,Art::Region& target) {
        const int w=s->w,h=s->h;
        if (x+w+2>span) {x=0;y+=row;row=0;}
        if (y+h+2>span) finish();
        if (!page) {
            std::shared_ptr<SDL_Texture> next(SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,
                                                               SDL_TEXTUREACCESS_STATIC,span,span),SDL_DestroyTexture);
            if (!next || !SDL_SetTextureScaleMode(next.get(),SDL_SCALEMODE_NEAREST) ||
                !SDL_SetTextureBlendMode(next.get(),SDL_BLENDMODE_BLEND)) return false;
            page=std::move(next);
            pixels.assign(span*span,0);
        }
        for (int j=-1;j<=h;++j) {
            const auto* src=static_cast<const Uint8*>(s->pixels)+std::clamp(j,0,h-1)*s->pitch;
            auto* dst=pixels.data()+(y+1+j)*span+x+1;
            std::memcpy(dst,src,4*w);
            dst[-1]=dst[0];dst[w]=dst[w-1];
        }
        target={page,{float(x+1),float(y+1),float(w),float(h)}};
        row=std::max(row,h+2);x+=w+2;
        return true;
    }
};
bool texture(SDL_Renderer* r,const fs::path& file,Art::Frame& f,Pages& pages,bool keyed=false,bool vehicle=false) {
    const auto raw=bytes(file,262144);
    if (raw.size()<33) return false;
    const bool bmp=keyed && raw.size()>=54 && raw.starts_with("BM") && file.extension()==".bmp";
    if (!bmp && (raw.compare(0,8,"\x89PNG\r\n\x1a\n") || raw.compare(12,4,"IHDR"))) return false;
    auto dim=[&](int n){ return raw[n]||raw[n+1]?0:int(Uint8(raw[n+2]))*256+Uint8(raw[n+3]); };
    auto little=[&](int n){return raw[n+2] || raw[n+3]?0:int(Uint8(raw[n]))+int(Uint8(raw[n+1]))*256;};
    const int w=bmp?little(18):dim(16),h=bmp?little(22):dim(20);
    if (w<1 || h<1 || w>256 || h>256 || (!keyed && (f.w!=w || f.h!=h))) return false;
    auto* stream=SDL_IOFromConstMem(raw.data(),raw.size());
    if (!stream) return false;
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
    Surface s(bmp?SDL_LoadBMP_IO(stream,true):SDL_LoadPNG_IO(stream,true),SDL_DestroySurface);
    if (!s || s->w!=w || s->h!=h) return false;
    s.reset(SDL_ConvertSurface(s.get(),SDL_PIXELFORMAT_RGBA32));
    if (!s) return false;
    auto each=[&](auto visit) {
        for (int j=0;j<h;++j) {
            auto* pixel=static_cast<Uint8*>(s->pixels)+j*s->pitch;
            for (int i=0;i<w;++i,pixel+=4) visit(pixel);
        }
    };
    // Treat both legacy keys as empty before team paint or compositing.
    // The shadow key also occurs on overlay sheets used underneath HD art.
    if (keyed) each([](Uint8* p) {
        const bool transparent=p[0]==255 && !p[1] && p[2]==255;
        const bool castShadow=p[0]==156 && p[1]==212 && p[2]==248;
        if (transparent || castShadow) p[3]=0;
    });
    auto upload=[&](Art::Region& target) {
        if (SDL_strcmp(SDL_GetRendererName(r),"gpu")==0 && pages.store(s.get(),target)) return true;
        // Small binary-alpha vehicle strips only. A non-native zoom, an
        // HD replacement or even one translucent pixel keeps the SDL path.
        if (vehicle && w<=64 && h<=64 && SDL_strcmp(SDL_GetRendererName(r),"software")==0) {
            auto native=std::make_shared<std::vector<SDL_Color>>(w*h);
            for (int y=0;y<h;++y)
                std::memcpy(native->data()+y*w,static_cast<const Uint8*>(s->pixels)+y*s->pitch,4*w);
            if (std::none_of(native->begin(),native->end(),[](auto p){return p.a && p.a!=255;}))
                target.native=std::move(native);
        }
        target.texture.reset(SDL_CreateTextureFromSurface(r,s.get()),SDL_DestroyTexture);
        return target && SDL_SetTextureBlendMode(target.texture.get(),SDL_BLENDMODE_BLEND) &&
               SDL_SetTextureScaleMode(target.texture.get(),SDL_SCALEMODE_NEAREST);
    };
    f.w=w; f.h=h;
    if (!upload(f.image)) return false;
    // Team paint uses five fixed palette shades. Swap just those.
    Shade now[5];
    for (int n=0;n<5;++n) now[n]=ramps[westPaint][n];
    for (int livery=eastPaint;livery<liveries;++livery) {
        bool painted=false;
        each([&](Uint8* p) {
            for (int n=0;n<5;++n) if (p[3] && p[0]==now[n][0] && p[1]==now[n][1] && p[2]==now[n][2]) {
                for (int c=0;c<3;++c) p[c]=ramps[livery][n][c];
                painted=true; break;
            }
        });
        if (!painted) break;
        auto& target=f.colors[livery];
        if (!upload(target)) { f.image={}; return false; }
        for (int n=0;n<5;++n) now[n]=ramps[livery][n];
    }
    return true;
}
}
bool Art::completeSequences() const { return documents==int(std::size(sheets)); }
void Art::sequences(SDL_Renderer* r,const fs::path& dir) {
    Pages pages(r);
    for (auto [k,stem]:sheets) {
        const auto raw=bytes(dir/(std::string(stem)+".amx"),262144);
        if (raw.empty()) { unreadable(dir,std::string(stem)+".amx"); continue; }
        const auto clips=sequence::read(raw,stem);
        if (clips.empty()) { problem(std::string(stem)+".amx",true); continue; }
        std::map<std::string,Frame> cache;
        std::map<int,std::vector<Frame>> staging;
        bool complete=true;
        int number=0,total=0;
        for (const auto& clip:clips) {
            int slot=number++;
            const bool menu=clip.name=="icon" || clip.name=="help";
            if (k<eagle) {
                const int d=clip.name.back()-'0';
                if (clip.name=="icon") slot=42;
                else if (clip.name=="help") slot=43;
                else if (clip.name.starts_with("die ")) slot=24;
                else if (d<0 || d>=8) continue;
                else if (clip.name.starts_with("idle ")) slot=d;
                else if (clip.name.starts_with("fire ")) slot=8+d;
                else if (clip.name.starts_with("jog ")) slot=16+d;
                else continue;
            }
            named[k][clip.name]=slot;
            auto& strip=staging[code(k,slot)];
            for (const auto& frame:clip.frames) {
                Frame f;
                for (const auto& part:frame.layers) {
                    auto [it,created]=cache.try_emplace(part.file);
                    auto& image=it->second;
                    if (created && (cache.size()>200 || !texture(r,dir/stem/part.file,image,pages,true))) {
                        complete=false; break;
                    }
                    if (!f.image) { f=image; f.x=part.x; f.y=part.y; }
                    else f.overlays.push_back({image.image,image.colors,part.x,part.y,image.w,image.h});
                }
                if (!complete) break;
                f.blank=frame.layers.empty();
                f.zoom=menu?1.f:artScale;
                f.mount={frame.mountX*f.zoom,frame.mountY*f.zoom};
                f.hold=frame.hold; strip.push_back(std::move(f)); ++total;
            }
            if (!complete) break;
        }
        // Install one complete document atomically. A missing bitmap
        // should never replace an entire working unit with a blank.
        if (!complete || staging.empty()) { problem(std::string(stem)+".amx",true); continue; }
        if (k<count && !has(k,40) && !has(k,0)) ++types;
        ++documents; frames+=total; images+=int(cache.size());
        for (auto& [index,clip]:staging) strips[index]=std::move(clip);
    }
    pages.finish();
}
void Art::load(SDL_Renderer* r) {
    if (tried) return;
    // SDL gives the executable directory in UTF-8, independent of the
    // launch directory, player profile and the location of saved games.
    const char* base=SDL_GetBasePath();
    if (!base) { tried=true; return; }
    const std::string path(base);
    loadFrom(r,fs::path(std::u8string(path.begin(),path.end()))/"assets");
}
void Art::loadFrom(SDL_Renderer* r,const fs::path& dir) {
    if (tried) return;
    tried=true;
    try {
        if (!dir.is_absolute() || !fs::is_directory(dir)) { problem("assets"); return; }
        Pages pages(r);
        const auto classic=dir/"classic",icons=dir/"icons",extra=dir/"sequences";
        audio=dir/"sounds";
        cues=dir/"all.sfx";
        barracks.load(dir/"structures"/"barracks");
        for (int item=0;item<=count;++item) {
            const int k=item==count?vacuum:item;
            if (k==generator || k==hrc || k==hq) {
                const auto folder=k==hrc?dir/"structures":dir/"relight";
                const char* name=k==generator?"generator":k==hrc?"barracks":"yard";
                if (k==hrc?barracks.ready():fs::is_directory(folder/name)) ++types;
                else unreadable(folder,name);
                continue;
            }
            const auto start=loaded;
            {
                const std::string stem=std::string(k==vacuum?"vacuum":*stems[k]?stems[k]:spec[k].image)+".anir";
                const auto data=bytes(classic/(stem+".txt"),65536);
                // Infantry use an icon and AMX clips, without classic strips.
                if (data.empty() && k>=eagle) unreadable(classic,stem+".txt");
                std::istringstream in(data);
                std::string line,word;
                for (int i=0;i<32 && std::getline(in,line);++i) {
                    std::istringstream header(line);
                    int id=0,n=0,delay=0;
                    if (!(header>>word>>id) || word!="strip" || id!=i) break;
                    const auto q=line.find(" frames ");
                    if (q==std::string::npos) break;
                    std::istringstream tail(line.substr(q));
                    if (!(tail>>word>>n>>word>>delay) || n<1 || n>32 || delay<0 || delay>255) break;
                    auto& strip=strips[code(k,id)];
                    for (int j=0;j<n;++j) {
                        if (!std::getline(in,line)) { problem(stem+".txt"); break; }
                        auto& f=strip.emplace_back();
                        std::istringstream rowInfo(line);
                        int index=-1,right=0,bottom=0,hold=0;
                        if (!(rowInfo>>word>>index>>word>>f.x>>f.y>>right>>bottom>>word>>hold) ||
                            index!=j || f.x< -256 || f.y< -256 || f.x>255 || f.y>255 ||
                            right>256 || bottom>256 || hold<0 || hold>255) { problem(stem+".txt"); continue; }
                        f.hold=1+hold+delay;
                        // An empty frame is a timed pause, not a lost PNG.
                        if (f.x==0 && f.y==0 && right==0 && bottom==0) {
                            f.blank=true; ++blanks; continue;
                        }
                        if (right<=f.x || bottom<=f.y) { problem(stem+".txt"); continue; }
                        f.w=right-f.x; f.h=bottom-f.y;
                        const auto frameName=stem+"_"+std::to_string(i)+"_"+std::to_string(j)+".png";
                        if (texture(r,classic/frameName,f,pages,false,mobileVehicle(k))) ++loaded;
                        else unreadable(classic,frameName);
                    }
                }
            }
            if (k==vacuum) continue;
            if (loaded==start) {
                const std::string name=spec[k].image;
                Frame image;
                if (texture(r,icons/(name+".png"),image,pages,true)) {
                    strips[code(k,40)].push_back(std::move(image)); ++loaded;
                } else unreadable(icons,name+".png");
            }
            if (loaded>start) ++types;
        }
        sequences(r,extra);
        constexpr const char* bits[]{"needs_power_symbol","needs_credits_symbol","repairing_symbol",
            "scorch_8x8","scorch_16x16","scorch_32x16","scorch_48x48"};
        for (int i=0;i<int(std::size(bits));++i) {
            Frame f;
            if (texture(r,extra/"bitmaps"/(std::string(bits[i])+".bmp"),f,pages,true)) {
                f.x=-f.w/2; f.y=-f.h/2; f.zoom=artScale;
                strips[code(symbol,i)].push_back(std::move(f));
            } else unreadable(extra/"bitmaps",std::string(bits[i])+".bmp");
        }
        pages.finish();
        hd.load(dir/"hd",[&](const std::string& document,const std::string& strip) {
            const auto name=lower(document);
            int k=-1;
            for (const auto& sheet:sheets) if (name==std::string(sheet.stem)+".anir") { k=sheet.k; break; }
            if (k<0) return -1;
            const auto it=named[k].find(strip);
            return it==named[k].end()?-1:code(k,it->second);
        });
        for (const char* name:{"broadsword","bullpup","cyclops","dominion","eagle","guard","hydra","liberator",
                              "mtower","proc","rtower","trooper","vts","vts2","wall","warehouse"})
            if (!hd.hasPack(name)) unreadable(dir/"hd",std::string(name)+".hdp");
    } catch (const fs::filesystem_error&) { problem("assets"); }
}
int Art::length(int k,int strip) const {
    const auto it=strips.find(code(k,strip));
    int total=0;
    if (it!=strips.end()) for (const auto& f:it->second) total+=f.hold;
    return total;
}
static void drawRegion(SDL_Renderer* r,SDL_Texture* texture,const SDL_FRect* src,const SDL_FRect& where,bool glow) {
    VehicleBatch::flush();
    // Added over itself the picture flares up in its own shape.
    SDL_BlendMode plain=SDL_BLENDMODE_BLEND;
    // The SDL software renderer clamps texture color multipliers to 1.
    // Keep the exact clip and alpha silhouette for the remaining light.
    const bool addLight=!glow && (actorLight[0]>1 || actorLight[1]>1 || actorLight[2]>1)
                        && SDL_strcmp(SDL_GetRendererName(r),"software")==0;
    if (glow || addLight || buildFade<1) wi::ui::require(SDL_GetTextureBlendMode(texture,&plain));
    const bool premult=buildFade<1 && plain==SDL_BLENDMODE_BLEND_PREMULTIPLIED;
    const bool tint=premult || actorLight[0]!=1 || actorLight[1]!=1 || actorLight[2]!=1;
    const float scale=premult?buildFade:1.f;
    auto base=[&](float c){return scale*(addLight?std::min(1.f,c):c);};
    if (tint) wi::ui::require(SDL_SetTextureColorModFloat(texture,base(actorLight[0]),base(actorLight[1]),base(actorLight[2])));
    if (glow) wi::ui::require(SDL_SetTextureBlendMode(texture,
        plain==SDL_BLENDMODE_BLEND?SDL_BLENDMODE_ADD:SDL_BLENDMODE_ADD_PREMULTIPLIED));
    if (buildFade<1) wi::ui::require(SDL_SetTextureAlphaModFloat(texture,buildFade));
    bool drawn=SDL_RenderTexture(r,texture,src,&where);
    if (addLight && drawn) {
        // The additive pass works on the actor only. Never brighten a
        // rectangular patch of terrain, its health bar or the minimap.
        auto extra=[&](int i){return scale*std::clamp(actorLight[i]-1.f,0.f,1.f);};
        drawn=SDL_SetTextureColorModFloat(texture,extra(0),extra(1),extra(2)) &&
              SDL_SetTextureBlendMode(texture,plain==SDL_BLENDMODE_BLEND_PREMULTIPLIED?
                                       SDL_BLENDMODE_ADD_PREMULTIPLIED:SDL_BLENDMODE_ADD) &&
              SDL_RenderTexture(r,texture,src,&where);
    }
    if (buildFade<1) wi::ui::require(SDL_SetTextureAlphaModFloat(texture,1));
    if (tint) wi::ui::require(SDL_SetTextureColorModFloat(texture,1,1,1));
    if (glow || addLight) wi::ui::require(SDL_SetTextureBlendMode(texture,plain));
    wi::ui::require(drawn);
}
void glowing(SDL_Renderer* r,SDL_Texture* texture,const SDL_FRect& where,bool glow) {
    drawRegion(r,texture,nullptr,where,glow);
}
SDL_FPoint Art::mount(int k,int strip,int frame) const {
    const auto it=strips.find(code(k,strip));
    return it==strips.end() || frame<0 || frame>=int(it->second.size())?SDL_FPoint{}:it->second[frame].mount;
}
SDL_FPoint Art::muzzle(int k,float dx,float dy) const {
    const float turn=std::atan2(dy,dx)/3.14159265f;
    const int way=(10+int(std::lround(turn*4)))%8,aimed=(20+int(std::lround(turn*8)))%16;
    if (k<eagle) return mount(k,8+way,k==trooper?0:1);
    if (k==cyclops) return mount(k,way,1);
    const auto seat=mount(k,tower(k)?0:way),tip=mount(k,(tower(k)?3:8)+aimed,1);
    const float corner=tower(k)?16.f:0.f;
    return {seat.x+tip.x-corner,seat.y+tip.y-corner};
}
bool Art::show(SDL_Renderer* r,int k,int strip,int frame,float x,float y,int side,bool icon,int clock) const {
    const auto found=strips.find(code(k,strip));
    if (found==strips.end() || found->second.empty()) return false;
    const auto& seq=found->second;
    const int ticks=std::max(0,clock);
    float part=0;
    if (clock>=0) {
        int period=0;
        for (const auto& f:seq) period+=f.hold;
        clock%=period; frame=0;
        while (clock>=seq[frame].hold) { clock-=seq[frame].hold; ++frame; }
        part=std::min(.999f,(clock+beat)/seq[frame].hold);
    }
    const bool inside=frame>=0 && frame<int(seq.size());
    if (inside && seq[frame].blank) return true;
    const Frame& f=inside && seq[frame].image?seq[frame]:seq.front();
    if (!f.image) return false;
    SDL_FRect dst{x+f.x*f.zoom,y+f.y*f.zoom,f.w*f.zoom,f.h*f.zoom};
    float w=0,h=0;
    if (icon) {
        w=strip!=40 || k>=count?24.f:portable(k)?25.f:float(spec[k].w*tile);
        h=strip!=40 || k>=count?24.f:portable(k)?28.f:float(spec[k].h*tile);
        const float scale=std::min(w/f.w,h/f.h);
        dst={x-scale*f.w*.5f,y-scale*f.h*.5f,scale*f.w,scale*f.h};
    }
    if (sharp && hd.draw(r,code(k,strip),std::max(0,frame)+part,int(seq.size()),ticks+beat,x,y,side,harmed,closing,w,h,glow)) return true;
    auto dye=[&](const auto& layer,const SDL_FRect& bounds) {
        const auto& region=layer.colors[side]?layer.colors[side]:layer.image;
        if (region.native && !icon && !glow && buildFade==1 && f.zoom==1) {
            if (VehicleBatch::draw(r,bounds,region.native->data())) return;
        }
        drawRegion(r,region.texture.get(),region.src.w?&region.src:nullptr,bounds,glow);
    };
    dye(f,dst);
    if (!icon) for (const auto& layer:f.overlays) {
        const SDL_FRect bounds{x+layer.x*f.zoom,y+layer.y*f.zoom,layer.w*f.zoom,layer.h*f.zoom};
        dye(layer,bounds);
    }
    return true;
}
bool Art::once(SDL_Renderer* r,int k,int strip,float x,float y,int side,int age,bool keep) const {
    const int total=length(k,strip);
    if (!total || age<0 || (age>=total && !keep)) return false;
    return show(r,k,strip,0,x,y,side,false,std::min(age,total-1));
}
// Menu art stays independent of the three world sprite packs, including in F3 mode.
// Draw on a 15 by 15 grid so the symbols stay legible at the panel's 30 px size.
static void temporaryIcon(SDL_Renderer* r,int k,float x,float y,Uint32 team) {
    wi::ui::Canvas c(r);
    c.move(x-15,y-15);
    constexpr Uint32 ink=0x0b1c24,steel=0x647d86,light=0xcde0df,gold=0xffc758;
    auto bar=[&](int u,int v,int w,int h,Uint32 color) {
        c.box(2.f*u,2.f*v,2.f*w,2.f*h,color);
    };
    bar(0,12,15,3,ink);
    bar(1,13,13,1,steel);
    if (k==generator) {
        // Turbine housing and a high-contrast lightning bolt.
        bar(3,1,9,12,ink);
        bar(1,3,13,9,ink);
        bar(4,2,7,1,light);
        bar(2,4,2,7,steel); bar(11,4,2,7,steel);
        for (int v:{4,7,10}) {
            bar(2,v,2,1,team); bar(11,v,2,1,team);
        }
        bar(7,3,3,2,gold); bar(6,5,3,2,gold);
        bar(5,7,5,1,gold); bar(7,8,2,2,gold);
        bar(6,10,2,2,gold); bar(5,12,2,1,gold);
    } else if (k==hq) {
        // Construction crane, suspended hook and workshop bay.
        bar(3,0,4,9,ink); bar(4,1,2,7,steel);
        bar(0,2,15,3,ink); bar(1,3,13,1,gold);
        bar(1,4,2,2,team); bar(11,5,1,4,light);
        bar(11,9,3,1,gold); bar(13,8,1,1,gold);
        bar(0,7,10,6,ink); bar(1,8,8,1,light);
        bar(1,9,8,1,team); bar(1,10,2,3,steel); bar(7,10,2,3,steel);
        bar(11,11,3,2,team);
    } else {
        // Twin barracks wings and rank chevrons.
        for (int u:{0,8}) {
            bar(u,6,7,7,ink); bar(u+1,5,5,1,ink);
            bar(u+1,7,5,5,steel); bar(u+2,6,3,1,light);
            bar(u+1,8,5,1,team); bar(u+2,10,3,3,ink);
        }
        if (k==count) {
            for (int j:{0,3}) for (int i=-3;i<=3;++i)
                bar(7+i,j+std::abs(i)/2,1,2,gold);
        } else {
            bar(6,1,1,6,light); bar(7,1,5,3,team); bar(7,4,3,1,team);
        }
    }
}
bool Art::portrait(SDL_Renderer* r,int k,float x,float y,int side) const {
    harmed=false;
    if (temporaryPortrait(k)) {
        if (side<0 || side>=paintEnd) return false;
        temporaryIcon(r,k,x,y,factionColor[side]);
        return true;
    }
    if (k<0 || k>=count) return false;
    const int strip=k<eagle?42:k==vts || k==processor?6:
        k==rocket || k==gatling || (k>=eagle && k<=liberator)?(portable(k)?24:19):
        k==bullpup || k==dominion?8:k==cyclops?16:k==wall?0:3;
    // Buildings have no painted menu picture, so show the building itself.
    const int body=tower(k)?3+10:strip;
    if (sharp && !portable(k) && !hd.has(code(k,strip)) && hd.has(code(k,tower(k)?body:0)))
        return show(r,k,tower(k)?body:0,0,x,y,side,true);
    return show(r,k,strip,0,x,y,side,true) ||
        (portable(k) && show(r,k,40,0,x,y,side,true));
}
bool Art::draw(SDL_Renderer* r,const Actor& a,const World& w,float x,float y) const {
    const int k=a.kind;
    const int side=a.ready()?w.banner[a.side]:int(sitePaint);
    const bool walking=a.next>=0;
    harmed=a.ready() && a.damagedAppearance(); closing=false;
    // Classic sheets bake the battery-powered reader into the dark frame.
    // Use the unlit built-in quarters throughout an isolated transition.
    if (k==hrc && !a.connected()) return false;
    if (k==hrc) return barracks.draw(r,x,y,w.banner[a.side],a.ready()?int(harmed):3,
        BarracksClock::at(w,a,beat),darkness,!shortage[a.side],glow,false,&nightMasks);
    if (k==hq || k==generator) return false; // View already tried the T07 package.
    if (!has(k,0) && show(r,k,40,0,x+a.def().w*16.f,y+a.def().h*16.f,side,true)) return true;
    const int delta=(a.dir-a.oldDir+12)%8-4;
    const int dir=(walking && a.motion.elapsed<4)?(a.oldDir+8+delta*a.motion.elapsed/4)%8:a.dir;
    const int fired=a.delay?a.def().period-a.delay:-1;
    // Firing strips rest on frame 0. The shot itself starts at frame 1.
    auto barrel=[&](int strip,float u,float v) {
        const auto it=strips.find(code(k,strip));
        if (fired>=0 && it!=strips.end()) {
            int t=fired+(it->second.empty()?0:it->second.front().hold);
            if (t<length(k,strip)) return show(r,k,strip,0,u,v,side,false,t);
        }
        return show(r,k,strip,0,u,v,side);
    };
    if (portable(k)) {
        x+=16; y+=16;
        if (k<eagle) {
            if (a.exitFrom>=0) {
                const int age=w.ticks-a.born;
                // Reveal the walking sprite below the lintel, without
                // scaling the soldier or touching the camera's outer clip.
                if (a.exitFacing<0 && age<4 && SDL_RenderClipEnabled(r)) {
                    SDL_Rect clip{};
                    wi::ui::require(SDL_GetRenderClipRect(r,&clip));
                    const auto p=a.display(w.ticks,beat);
                    const float top=y-float(p.y)+row(a.exitFrom)*32.f;
                    const int low=std::max(clip.y,int(std::round(top+77-4*(age+beat))));
                    const SDL_Rect visible{clip.x,low,clip.w,clip.y+clip.h-low};
                    if (visible.h<=0) return true;
                    wi::ui::require(SDL_SetRenderClipRect(r,&visible));
                    const bool drawn=show(r,k,16+dir,0,x,y,side,false,age);
                    wi::ui::require(SDL_SetRenderClipRect(r,&clip));
                    return drawn;
                }
                return show(r,k,16+dir,0,x,y,side,false,age);
            }
            if (walking) return show(r,k,16+dir,0,x,y,side,false,w.ticks+a.id*3);
            if (fired>=0) {
                const auto it=strips.find(code(k,8+dir));
                const int skip=it==strips.end()?0:it->second.front().hold;
                if (fired+skip<length(k,8+dir)) return show(r,k,8+dir,0,x,y,side,false,fired+skip);
            }
            const int rest=a.action==idle?fidget(a,w.ticks):1000;
            return rest<length(k,dir)?show(r,k,dir,0,x,y,side,false,rest):show(r,k,dir,0,x,y,side);
        }
        if (k==cyclops) {
            if (!walking && (a.delay || a.action==attack || a.action==barrage)) return barrel(dir,x,y);
            return show(r,k,8+dir,0,x,y,side,false,walking?w.ticks:0);
        }
        if (!show(r,k,dir,0,x,y,side,false,walking?w.ticks:0)) return false;
        if (k==bullpup && a.timer && valid(a.goal)) show(r,vacuum,dir,0,x,y,side,false,w.ticks);
        if (k>=eagle && k<=liberator) {
            const auto seat=mount(k,dir);
            barrel(8+a.turret,x+seat.x,y+seat.y);
        }
        return true;
    }
    if (k==wall) {
        int mask=0;
        for (int j=0;j<4;++j) {
            const int n[]{offset(a.pos,0,-1),offset(a.pos,1,0),offset(a.pos,0,1),offset(a.pos,-1,0)};
            const auto* b=w.get(w.at(n[j]));
            if (b && b->kind==wall) mask|=1<<j;
        }
        return show(r,k,int(harmed),mask,x,y,side);
    }
    const int strip=int(harmed);
    const int clock=a.ready() && w.powered(a)?w.ticks-a.born:0;
    if (k==warehouse) {
        // Ten steps of stock over four pictures, as the original counts it.
        const int space=w.grid(a.side).storage;
        const int pips=space && a.ready()?std::min(10,(w.team[a.side].credits*10+space/20)/space):0;
        return show(r,k,strip,pips/3,x,y,side);
    }
    if (!show(r,k,strip,0,x,y,side,false,clock) && !show(r,k,0,0,x,y,side)) return false;
    if (tower(k)) {
        const auto seat=mount(k,strip);
        barrel(3+a.turret,x+seat.x,y+seat.y);
    }
    if (k==processor && a.operating()) {
        const auto* truck=w.get(w.docked(a.id));
        int door=0;
        if (truck) {
            // It backs in a sixteenth of a tile per update, from the pad to
            // the middle of the bay. The door follows its distance.
            const bool leaving=!truck->cargo && truck->service>=dockIn;
            const float t=truck->service+beat*int(truck->service%dockIn!=0);
            const float far=leaving?30+2*(t-dockIn):80-2*t;
            closing=leaving;
            door=leaving?5-std::clamp(int(far-54)/2,0,5):std::clamp(int(70-far)/2,0,5);
            show(r,k,4,far<32?1:0,x+48,y+far,side);
        }
        show(r,k,3,door,x,y,side);
        if (truck && truck->cargo && truck->service>=dockIn) show(r,k,5,0,x,y,side,false,w.ticks);
    }
    return true;
}
}
