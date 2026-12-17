#include "basin_view.hpp"
#include "art.hpp"
#include "sequence.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace wi::basin::ui {
namespace {
namespace fs=std::filesystem;
constexpr const char* stems[]{"","","","","","tmac","ltank","troc","mtank","artillery","miner","mobilehq","HRC","proc","Reactor","HQ","Radar","Research","VTS","Warehouse","walls","","","mtower","rtower"};
static_assert(std::size(stems)==count);
constexpr int vacuum=count+3;
constexpr int code(int k,int s) { return k*64+s; }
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
    if (keyed) each([](Uint8* p) { if (p[0]==255 && !p[1] && p[2]==255) p[3]=0; });
    auto upload=[&](auto& target) {
        target.reset(SDL_CreateTextureFromSurface(r,s.get()),SDL_DestroyTexture);
        return target && SDL_SetTextureBlendMode(target.get(),SDL_BLENDMODE_BLEND) &&
               SDL_SetTextureScaleMode(target.get(),SDL_SCALEMODE_NEAREST);
    };
    f.w=w; f.h=h;
    if (!upload(f.image)) return false;
    // Remap only the saturated team paint. Keep dirt, steel, skin,
    // transparent pixels and neutral highlights identical on both sides.
    bool painted=false;
    each([&](Uint8* p) {
        if (p[3] && p[0]<24 && p[2]>=55 && p[1]>p[0]+18 && p[2]>p[1]*1.42f) {
            const int blue=p[2],green=p[1];
            p[0]=Uint8(blue); p[1]=Uint8(green*2/5); p[2]=Uint8(green/3);
            painted=true;
        }
    });
    if (painted && !upload(f.opposing)) { f.opposing.reset(); f.image.reset(); return false; }
    return true;
}
}
void Art::sequences(SDL_Renderer* r,const fs::path& dir) {
    struct File { int k; const char* stem; };
    constexpr File files[]={{guard,"sri"},{trooper,"lri"},{raider,"spi"},{scout,"scout"},{marksman,"marksman"},
        {replicator,"replicator"},{sparks,"bullet"},{missile,"rocket"},{burst,"vexplosion"},
        {blast,"sexplosion"},{dust,"ricochet"},{targetRing,"movetarget"},{slug,"tankshot"},
        {shell,"artilleryshot"},{plume,"smoke"},{badge,"upgrades"},{padLight,"activator"}};
    for (auto [k,stem]:files) {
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
            auto& strip=staging[code(k,slot)];
            for (const auto& frame:clip.frames) {
                Frame f;
                for (const auto& part:frame.layers) {
                    auto [it,created]=cache.try_emplace(part.file);
                    auto& image=it->second;
                    if (created && (cache.size()>160 || !texture(r,dir/stem/part.file,image,true))) {
                        complete=false; break;
                    }
                    if (!f.image) { f=image; f.x=part.x; f.y=part.y; }
                    else f.overlays.push_back({image.image,image.opposing,part.x,part.y,image.w,image.h});
                }
                if (!complete) break;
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
        if (!fs::is_directory(icons) && dir.filename()=="classic" &&
            dir.parent_path().filename()=="hd" && dir.parent_path().parent_path().filename()=="tools")
        {
            const auto root=dir.parent_path().parent_path().parent_path();
            icons=root/"m"/"GobImages"; extra=root/"data"/"art824";
            audio=root/"data"/"sounds"/"soundeffects";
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
                f.x=-f.w/2; f.y=-f.h/2;
                strips[code(symbol,i)].push_back(std::move(f));
            }
        }
        for (int n=0;n<3;++n) for (int i=0;i<2;++i) {
            Frame f;
            if (texture(r,icons/("Galaxite"+std::to_string(n+1)+char('b'+i)+".png"),f,true))
                strips[code(count+n,41+i)].push_back(std::move(f));
        }
    } catch (const fs::filesystem_error&) { ++missing; }
}
bool Art::show(SDL_Renderer* r,int k,int strip,int frame,float x,float y,bool east,bool icon,int clock) const {
    const auto found=strips.find(code(k,strip));
    if (found==strips.end() || found->second.empty()) return false;
    const auto& seq=found->second;
    if (clock>=0) {
        int period=0;
        for (const auto& f:seq) period+=f.hold;
        clock%=period; frame=0;
        while (clock>=seq[frame].hold) { clock-=seq[frame].hold; ++frame; }
    }
    if (frame>=0 && frame<int(seq.size()) && seq[frame].blank) return true;
    const Frame& f=frame>=0 && frame<int(seq.size()) && seq[frame].image?seq[frame]:seq.front();
    if (!f.image) return false;
    SDL_FRect dst{x+f.x,y+f.y,float(f.w),float(f.h)};
    if (icon) {
        const float w=strip!=40 || k>=count?24.f:portable(k)?25.f:float(spec[k].w*tile);
        const float h=strip!=40 || k>=count?24.f:portable(k)?28.f:float(spec[k].h*tile);
        const float scale=std::min(w/f.w,h/f.h);
        dst={x-scale*f.w*.5f,y-scale*f.h*.5f,scale*f.w,scale*f.h};
    }
    client::require(SDL_RenderTexture(r,(east && f.opposing?f.opposing:f.image).get(),nullptr,&dst));
    if (!icon) for (const auto& part:f.overlays) {
        const SDL_FRect bounds{x+part.x,y+part.y,float(part.w),float(part.h)};
        client::require(SDL_RenderTexture(r,(east && part.opposing?part.opposing:part.image).get(),nullptr,&bounds));
    }
    return true;
}
bool Art::once(SDL_Renderer* r,int k,int strip,float x,float y,bool east,int age,int duration) const {
    const auto it=strips.find(code(k,strip));
    if (it==strips.end() || age<0 || age>=duration) return false;
    int total=0;
    for (const auto& f:it->second) total+=f.hold;
    return show(r,k,strip,0,x,y,east,false,age*total/duration);
}
bool Art::portrait(SDL_Renderer* r,int k,float x,float y,bool east) const {
    if (k==count || k==count+1) return show(r,badge,k-count,0,x,y,east,true);
    if (k<0 || k>=count) return false;
    const int strip=k<eagle?42:k==replicator?5:k==hrc || k==vts || k==processor?6:
        k==rocket || k==gatling || (k>=eagle && k<=liberator)?(portable(k)?24:19):
        k==bullpup || k==dominion?8:k==cyclops?16:k==wall?0:3;
    return show(r,k,strip,0,x,y,east,true) ||
        (portable(k) && show(r,k,40,0,x,y,east,true));
}
bool Art::draw(SDL_Renderer* r,const Actor& a,const World& w,float x,float y) const {
    const int k=a.kind;
    const bool east=a.side!=0;
    const bool walking=a.next>=0;
    const float stride=walking && k<eagle?float((w.ticks/2)%2)*2:0;
    if (k==replicator && has(k,6)) {
        const int phase=a.enabled?2:0;
        show(r,k,phase,0,x,y,east);
        show(r,k,phase+1,0,x,y,east);
        if (a.enabled) show(r,k,6,0,x,y,east,false,w.ticks/2);
        return true;
    }
    if (!has(k,0) && show(r,k,40,0,x+a.def().w*16.f,y+a.def().h*16.f-stride,east,true)) return true;
    const int delta=(a.dir-a.oldDir+12)%8-4;
    const int dir=(a.next>=0 && a.motion.elapsed<4)?(a.oldDir+8+delta*a.motion.elapsed/4)%8:a.dir;
    int gun=dir*2;
    if (valid(a.aim) && (a.delay || a.action==attack || a.action==barrage)) {
        const auto angle=std::atan2(float(row(a.aim)-row(a.pos)),float(col(a.aim)-col(a.pos)));
        gun=(int(std::lround(angle*8.f/3.14159265f))+20)%16;
    }
    auto barrel=[&](int strip,float u,float v){
        if (a.delay) {
            const auto it=strips.find(code(k,strip));
            if (it!=strips.end()) {
                const int time=a.def().period-a.delay;
                int frame=1,t=0;
                for (const auto& f:it->second) {
                    if (&f==&it->second.front()) continue;
                    t+=f.hold;
                    if (time<t) return show(r,k,strip,frame,u,v,east);
                    ++frame;
                }
            }
        }
        return show(r,k,strip,0,u,v,east);
    };
    if (portable(k)) {
        x+=16; y+=16;
        if (k<eagle) {
            const int face=((gun+1)/2)%8;
            const int elapsed=a.def().period-a.delay;
            if (a.delay && elapsed<5 && once(r,k,8+face,x,y,east,elapsed,5)) return true;
            return show(r,k,walking?16+dir:a.delay?face:dir,0,x,y,east,false,w.ticks+a.id);
        }
        if (k==cyclops) {
            if (!walking && (a.delay || a.action==attack || a.action==barrage))
                return barrel(((gun+1)/2)%8,x,y);
            return show(r,k,8+dir,0,x,y,east,false,walking?w.ticks:0);
        }
        int chassis=dir;
        if (k==bullpup && a.timer && valid(a.goal)) {
            const auto face=std::atan2(float(row(a.goal)-row(a.pos)),float(col(a.goal)-col(a.pos)));
            chassis=(int(std::lround(face*4.f/3.14159265f))+10)%8;
            show(r,vacuum,chassis,0,x,y,east,false,a.timer);
        }
        if (!show(r,k,chassis,0,x,y,east,false,walking?w.ticks:0)) return false;
        if (k>=eagle && k<=liberator) barrel(8+gun,x,y);
        return true;
    }
    const int damaged=int(a.hp*2<=a.def().hp);
    if (k==wall) {
        int mask=0;
        for (int j=0;j<4;++j) {
            const int n[]{offset(a.pos,0,-1),offset(a.pos,1,0),offset(a.pos,0,1),offset(a.pos,-1,0)};
            const auto* b=w.get(w.at(n[j]));
            if (b && b->kind==wall) mask|=1<<j;
        }
        return show(r,k,damaged,mask,x,y,east);
    }
    const bool upgrade=(k==hrc && (w.team[a.side].tech&1)) || (k==vts && (w.team[a.side].tech&2));
    const int strip=(a.ready()?damaged:2)+(upgrade?3:0);
    int clock=a.ready() && w.powered(a)?w.ticks:0;
    if (k==warehouse && a.ready()) {
        const auto space=std::max(1,w.grid(a.side).storage);
        return show(r,k,strip,std::min(3,int(4LL*w.team[a.side].credits/space)),x,y,east);
    }
    if (!show(r,k,strip,0,x,y,east,false,clock) && !show(r,k,0,0,x,y,east)) return false;
    if ((k==gatling || k==rocket) && a.ready()) barrel(3+gun,x+16,y+7);
    if (k==processor && a.ready()) {
        if (const auto* miner=w.get(w.docked(a.id));miner && miner->service) {
            const int door=std::min({5,miner->service,12-miner->service});
            show(r,k,4,int(miner->service>=6 && miner->cargo),x+48,y+80-door*7.f,east);
            show(r,k,3,door,x,y,east);
            if (miner->service==6 && miner->cargo) show(r,k,5,0,x,y,east,false,clock);
        }
    }
    return true;
}
}
