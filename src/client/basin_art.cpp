#include "basin_view.hpp"
#include "canvas.hpp"
#include "sequence.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace wi::basin::ui {
namespace {
namespace fs=std::filesystem;
constexpr const char* stems[]{"","","","","","tmac","ltank","troc","mtank","artillery","miner","mobilehq","HRC","proc","Reactor","HQ","Radar","Research","VTS","Warehouse","walls","Research","","mtower","rtower"};
static_assert(std::size(stems)==count);
constexpr int vacuum=count+3;
constexpr int code(int k,int s) { return k*64+s; }
// The map art was painted for 24 pixel tiles. The game's own build scales it
// to 32, except menu pictures. One colour key marks cast shadow.
constexpr float artScale=4.f/3;
struct Sheet { int k; const char* stem; };
constexpr Sheet sheets[]={{guard,"sri"},{trooper,"lri"},{raider,"spi"},{scout,"andy"},{marksman,"andy"},
    {eagle,"tmac"},{broadsword,"ltank"},{hydra,"troc"},{liberator,"mtank"},{cyclops,"artillery"},
    {bullpup,"miner"},{dominion,"mobilehq"},{hrc,"hrc"},{processor,"proc"},{generator,"reactor"},{hq,"hq"},
    {radar,"radar"},{lab,"research"},{vts,"vts"},{warehouse,"warehouse"},{wall,"walls"},{command,"research"},
    {gatling,"mtower"},{rocket,"rtower"},{vacuum,"vacuum"},
    {replicator,"replicator"},{sparks,"bullet"},{missile,"rocket"},{burst,"vexplosion"},
    {blast,"sexplosion"},{dust,"ricochet"},{targetRing,"movetarget"},{slug,"tankshot"},
    {shell,"artilleryshot"},{plume,"smoke"},{badge,"upgrades"},{padLight,"activator"},{tracer,"andyshot"}};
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
bool texture(SDL_Renderer* r,const fs::path& file,Art::Frame& f,bool keyed=false) {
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
    bool cast=false;
    std::vector<Uint8> shadow;
    if (keyed) {
        shadow.resize(std::size_t(w)*h*4);
        std::size_t at=0;
        each([&](Uint8* p) {
            if (p[0]==255 && !p[1] && p[2]==255) p[3]=0;
            else if (p[0]==156 && p[1]==212 && p[2]==248) { p[3]=0; shadow[at+3]=102; cast=true; }
            at+=4;
        });
    }
    auto upload=[&](auto& target) {
        target.reset(SDL_CreateTextureFromSurface(r,s.get()),SDL_DestroyTexture);
        return target && SDL_SetTextureBlendMode(target.get(),SDL_BLENDMODE_BLEND) &&
               SDL_SetTextureScaleMode(target.get(),SDL_SCALEMODE_NEAREST);
    };
    f.w=w; f.h=h;
    if (!upload(f.image)) return false;
    if (cast) {
        f.shade.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,w,h),SDL_DestroyTexture);
        if (!f.shade || !SDL_UpdateTexture(f.shade.get(),nullptr,shadow.data(),w*4) ||
            !SDL_SetTextureBlendMode(f.shade.get(),SDL_BLENDMODE_BLEND) ||
            !SDL_SetTextureScaleMode(f.shade.get(),SDL_SCALEMODE_NEAREST)) return false;
    }
    // Team paint uses five fixed palette shades. Swap just those.
    Shade now[5];
    for (int n=0;n<5;++n) now[n]=ramps[westPaint][n];
    for (int livery:{int(eastPaint),int(sitePaint)}) {
        bool painted=false;
        each([&](Uint8* p) {
            for (int n=0;n<5;++n) if (p[3] && p[0]==now[n][0] && p[1]==now[n][1] && p[2]==now[n][2]) {
                for (int c=0;c<3;++c) p[c]=ramps[livery][n][c];
                painted=true; break;
            }
        });
        if (!painted) break;
        auto& target=livery==eastPaint?f.opposing:f.site;
        if (!upload(target)) { f.image.reset(); return false; }
        for (int n=0;n<5;++n) now[n]=ramps[livery][n];
    }
    return true;
}
}
void Art::sequences(SDL_Renderer* r,const fs::path& dir) {
    for (auto [k,stem]:sheets) {
        const auto raw=bytes(dir/(std::string(stem)+".amx"),262144);
        if (raw.empty()) continue;
        const auto clips=sequence::read(raw,stem);
        if (clips.empty()) { ++rejected; continue; }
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
                    if (created && (cache.size()>200 || !texture(r,dir/stem/part.file,image,true))) {
                        complete=false; break;
                    }
                    if (!f.image) { f=image; f.x=part.x; f.y=part.y; }
                    else f.overlays.push_back({image.image,image.opposing,image.site,image.shade,part.x,part.y,image.w,image.h});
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
        if (!complete || staging.empty()) { ++rejected; continue; }
        if (k<count && !has(k,40) && !has(k,0)) ++types;
        ++documents; frames+=total; images+=int(cache.size());
        for (auto& [index,clip]:staging) strips[index]=std::move(clip);
    }
}
void Art::load(SDL_Renderer* r,const fs::path& folder) {
    if (tried) return;
    tried=true;
    try {
        auto path=bytes(folder/"classic-path.txt",4096);
        while (!path.empty() && (path.back()=='\r' || path.back()=='\n')) path.pop_back();
        if (path.starts_with("\xef\xbb\xbf")) path.erase(0,3);
        if (path.empty()) {
            const char* base=SDL_GetBasePath();
            if (!base) return;
            path=std::string(base)+"classic";
        }
        fs::path dir(std::u8string(path.begin(),path.end()));
        if (!dir.is_absolute() || !fs::is_directory(dir)) return;
        auto icons=dir/"icons",extra=dir/"sequences";
        audio=dir/"sounds";
        cues=dir/"all.sfx";
        fs::path hdRoot;
        if (!fs::is_directory(icons) && dir.filename()=="classic" &&
            dir.parent_path().filename()=="hd" && dir.parent_path().parent_path().filename()=="tools")
        {
            const auto root=dir.parent_path().parent_path().parent_path();
            icons=root/"m"/"GobImages"; extra=root/"data"/"art824";
            audio=root/"data"/"sounds"/"soundeffects";
            hdRoot=root/"data"/"hd";
            cues=root/"data"/"all.sfx";
        }
        constexpr const char* terrain[]{"ground.png","road.png","ridge.png"};
        for (int i=0;i<3;++i) {
            Frame tileFrame;
            tileFrame.w=tileFrame.h=tile;
            if (texture(r,dir/"terrain"/terrain[i],tileFrame))
                strips[code(count+4+i,40)].push_back(std::move(tileFrame));
        }
        for (int k=0;k<=vacuum;++k) {
            if (k==marksman || k==scout) continue;
            const auto start=loaded;
            if (k==vacuum || k<count) {
                const std::string stem=std::string(k==vacuum?"vacuum":*stems[k]?stems[k]:spec[k].image)+".anir";
                std::istringstream in(bytes(dir/(stem+".txt"),65536));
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
                        if (!std::getline(in,line)) break;
                        auto& f=strip.emplace_back();
                        std::istringstream rowInfo(line);
                        int index=-1,right=0,bottom=0,hold=0;
                        if (!(rowInfo>>word>>index>>word>>f.x>>f.y>>right>>bottom>>word>>hold) ||
                            index!=j || f.x< -256 || f.y< -256 || f.x>255 || f.y>255 ||
                            right>256 || bottom>256 || hold<0 || hold>255) { ++missing; continue; }
                        f.hold=1+hold+delay;
                        // An empty frame is a timed pause, not a lost PNG.
                        if (f.x==0 && f.y==0 && right==0 && bottom==0) {
                            f.blank=true; ++blanks; continue;
                        }
                        if (right<=f.x || bottom<=f.y) { ++missing; continue; }
                        f.w=right-f.x; f.h=bottom-f.y;
                        if (texture(r,dir/(stem+"_"+std::to_string(i)+"_"+std::to_string(j)+".png"),f)) ++loaded;
                        else ++missing;
                    }
                }
            }
            if (k==vacuum) continue;
            if (loaded==start) {
                const std::string name=k<count?spec[k].image:"Galaxite"+std::to_string(k-count+1)+"a";
                Frame image;
                if (texture(r,icons/(name+".png"),image,true)) {
                    strips[code(k,40)].push_back(std::move(image)); ++loaded;
                } else ++missing;
            }
            if (loaded>start && k<count) ++types;
        }
        sequences(r,extra);
        constexpr const char* bits[]{"needs_power_symbol","needs_credits_symbol","repairing_symbol",
            "scorch_8x8","scorch_16x16","scorch_32x16","scorch_48x48","rocks",
            "tree","tree1","tree2","tree3","tree4","tree5","tree6","tree7",
            "plant","plant1","plant2","plant3","plant4","plant5"};
        for (int i=0;i<int(std::size(bits));++i) {
            Frame f;
            if (texture(r,extra/"bitmaps"/(std::string(bits[i])+".bmp"),f,true)) {
                f.x=-f.w/2; f.y=-f.h/2; f.zoom=artScale;
                strips[code(symbol,i)].push_back(std::move(f));
            }
        }
        if (hdRoot.empty()) hdRoot=dir/"hd";
        hd.load(hdRoot,[&](const std::string& document,const std::string& strip) {
            const auto name=lower(document);
            int k=-1;
            if (name=="commandcenter.anir") k=command;
            else for (const auto& sheet:sheets) if (name==std::string(sheet.stem)+".anir") { k=sheet.k; break; }
            if (k<0) return -1;
            const auto it=named[k].find(strip);
            return it==named[k].end()?-1:code(k,it->second);
        });
        for (int n=0;n<3;++n) for (int i=0;i<2;++i) {
            Frame f;
            if (texture(r,icons/("Galaxite"+std::to_string(n+1)+char('b'+i)+".png"),f,true))
                strips[code(count+n,41+i)].push_back(std::move(f));
        }
    } catch (const fs::filesystem_error&) { ++missing; }
}
int Art::length(int k,int strip) const {
    const auto it=strips.find(code(k,strip));
    int total=0;
    if (it!=strips.end()) for (const auto& f:it->second) total+=f.hold;
    return total;
}
void glowing(SDL_Renderer* r,SDL_Texture* texture,const SDL_FRect& where,bool glow) {
    // Added over itself the picture flares up in its own shape.
    SDL_BlendMode plain=SDL_BLENDMODE_BLEND;
    if (glow) client::require(SDL_GetTextureBlendMode(texture,&plain) && SDL_SetTextureBlendMode(texture,
        plain==SDL_BLENDMODE_BLEND?SDL_BLENDMODE_ADD:SDL_BLENDMODE_ADD_PREMULTIPLIED));
    const bool drawn=SDL_RenderTexture(r,texture,nullptr,&where);
    if (glow) client::require(SDL_SetTextureBlendMode(texture,plain));
    client::require(drawn);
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
    if (!icon && !glow && f.shade) client::require(SDL_RenderTexture(r,f.shade.get(),nullptr,&dst));
    if (sharp && hd.draw(r,code(k,strip),std::max(0,frame)+part,int(seq.size()),ticks+beat,x,y,side,harmed,closing,w,h,glow)) return true;
    auto dye=[&](const auto& layer) {
        return (side==eastPaint && layer.opposing?layer.opposing:side==sitePaint && layer.site?layer.site:layer.image).get();
    };
    glowing(r,dye(f),dst,glow);
    if (!icon) for (const auto& layer:f.overlays) {
        const SDL_FRect bounds{x+layer.x*f.zoom,y+layer.y*f.zoom,layer.w*f.zoom,layer.h*f.zoom};
        if (layer.shade && !glow) client::require(SDL_RenderTexture(r,layer.shade.get(),nullptr,&bounds));
        glowing(r,dye(layer),bounds,glow);
    }
    return true;
}
bool Art::once(SDL_Renderer* r,int k,int strip,float x,float y,int side,int age,bool keep) const {
    const int total=length(k,strip);
    if (!total || age<0 || (age>=total && !keep)) return false;
    return show(r,k,strip,0,x,y,side,false,std::min(age,total-1));
}
bool Art::portrait(SDL_Renderer* r,int k,float x,float y,int side) const {
    harmed=false;
    if (k==count || k==count+1) return show(r,badge,k-count,0,x,y,side,true);
    if (k<0 || k>=count) return false;
    const int strip=k<eagle?42:k==replicator?5:k==hrc || k==vts || k==processor?6:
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
    const int side=a.ready()?a.side:int(sitePaint);
    const bool walking=a.next>=0;
    harmed=a.ready() && a.hp*2<a.def().hp; closing=false;
    if (k==replicator && has(k,6)) {
        const int phase=a.enabled?2:0;
        show(r,k,phase,0,x,y,side);
        show(r,k,phase+1,0,x,y,side);
        if (a.enabled) show(r,k,6,0,x,y,side,false,w.ticks/2);
        return true;
    }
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
    const bool upgrade=(k==hrc && (w.team[a.side].tech&1)) || (k==vts && (w.team[a.side].tech&2));
    const int strip=int(harmed)+(upgrade?3:0);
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
    if (k==processor && a.ready()) {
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
