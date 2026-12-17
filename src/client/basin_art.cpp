#include "basin_view.hpp"
#include "art.hpp"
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
    if (raw.size()<33 || raw.compare(0,8,"\x89PNG\r\n\x1a\n") || raw.compare(12,4,"IHDR")) return false;
    auto dim=[&](int n){ return raw[n]||raw[n+1]?0:int(Uint8(raw[n+2]))*256+Uint8(raw[n+3]); };
    const int w=dim(16),h=dim(20);
    if (w<1 || h<1 || w>256 || h>256 || (!keyed && (f.w!=w || f.h!=h))) return false;
    auto* stream=SDL_IOFromConstMem(raw.data(),raw.size());
    if (!stream) return false;
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
    Surface s(SDL_LoadPNG_IO(stream,true),SDL_DestroySurface);
    if (!s || s->w!=w || s->h!=h) return false;
    if (keyed) {
        s.reset(SDL_ConvertSurface(s.get(),SDL_PIXELFORMAT_RGBA32));
        if (!s || !SDL_SetSurfaceColorKey(s.get(),true,SDL_MapSurfaceRGB(s.get(),255,0,255))) return false;
    }
    f.w=w; f.h=h;
    f.image.reset(SDL_CreateTextureFromSurface(r,s.get()),SDL_DestroyTexture);
    if (!f.image || !SDL_SetTextureBlendMode(f.image.get(),SDL_BLENDMODE_BLEND) ||
        !SDL_SetTextureScaleMode(f.image.get(),SDL_SCALEMODE_NEAREST)) { f.image.reset(); return false; }
    return true;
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
        auto icons=dir/"icons";
        if (!fs::is_directory(icons) && dir.filename()=="classic" &&
            dir.parent_path().filename()=="hd" && dir.parent_path().parent_path().filename()=="tools")
            icons=dir.parent_path().parent_path().parent_path()/"m"/"GobImages";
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
        const float w=k>=count?24.f:portable(k)?25.f:float(spec[k].w*tile);
        const float h=k>=count?24.f:portable(k)?28.f:float(spec[k].h*tile);
        const float scale=std::min(w/f.w,h/f.h);
        dst={x-scale*f.w*.5f,y-scale*f.h*.5f,scale*f.w,scale*f.h};
    }
    client::require(SDL_SetTextureColorMod(f.image.get(),255,east?160:255,east?139:255));
    client::require(SDL_RenderTexture(r,f.image.get(),nullptr,&dst));
    return true;
}
bool Art::draw(SDL_Renderer* r,const Actor& a,const World& w,float x,float y) const {
    const int k=a.kind;
    const bool east=a.side!=0;
    const bool walking=a.next>=0 && a.progress>3;
    const float stride=walking && k<eagle?float((a.progress/2)%2)*2:0;
    if (show(r,k,40,0,x+a.def().w*16.f,y+a.def().h*16.f-stride,east,true)) return true;
    if (k==scout || k==marksman) return false;
    const int delta=(a.dir-a.oldDir+12)%8-4;
    const int dir=(a.next>=0 && a.progress<4)?(a.oldDir+8+delta*a.progress/4)%8:a.dir;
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
            if (a.flash && barrel(8+((gun+1)/2)%8,x,y)) return true;
            return show(r,k,dir,0,x,y,east,false,walking?a.progress:0);
        }
        if (k==cyclops) {
            if (!walking && (a.delay || a.action==attack || a.action==barrage))
                return barrel(((gun+1)/2)%8,x,y);
            return show(r,k,8+dir,0,x,y,east,false,walking?a.progress:0);
        }
        int chassis=dir;
        if (k==bullpup && a.timer && valid(a.goal)) {
            const auto face=std::atan2(float(row(a.goal)-row(a.pos)),float(col(a.goal)-col(a.pos)));
            chassis=(int(std::lround(face*4.f/3.14159265f))+10)%8;
            show(r,vacuum,chassis,0,x,y,east,false,a.timer);
        }
        if (!show(r,k,chassis,0,x,y,east,false,walking?a.progress:0)) return false;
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
    const int clock=a.ready() && w.powered(a)?w.ticks:0;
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
