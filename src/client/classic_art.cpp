#include "classic_art.hpp"
#include "canvas.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace wi::copper::ui {
namespace {
namespace fs=std::filesystem;
void validate(bool ok) {
    if (!ok) throw std::runtime_error("Invalid classic sprite data");
}
int slot(bool tank,int strip,int frame) {
    if (tank) return strip<8?strip:8+(strip-8)*3+frame;
    return 56+strip*8+frame;
}
std::string bytes(const fs::path& path,std::size_t limit) {
    const auto n=fs::file_size(path);
    validate(n>0 && n<=limit);
    std::string s(std::size_t(n),'\0');
    std::ifstream in(path,std::ios::binary);
    validate(bool(in.read(s.data(),std::streamsize(n))));
    return s;
}
}
void ClassicArt::read(const fs::path& dir,const std::string& name) {
    const bool tank=name=="ltank";
    const std::string stem=name+".anir";
    std::istringstream input(bytes(dir/(stem+".txt"),65536));
    std::string line,word;
    for (int strip=0;strip<(tank?24:3);++strip) {
        validate(bool(std::getline(input,line)));
        std::istringstream header(line);
        int id=-1;
        validate(bool(header>>word>>id) && word=="strip" && id==strip);
        const int count=tank?(strip<8?1:3):(strip<2?8:1);
        validate(line.find(" frames "+std::to_string(count)+" delay ")!=std::string::npos);
        for (int j=0;j<count;++j) {
            validate(bool(std::getline(input,line)));
            auto& f=frames.at(slot(tank,strip,j));
            int right=0,bottom=0;
            std::istringstream row(line);
            validate(bool(row>>word>>id) && word=="frame" && id==j);
            validate(bool(row>>word>>f.x>>f.y>>right>>bottom) && word=="bounds");
            validate(bool(row>>word>>f.hold) && word=="hold" && f.hold>=0 && f.hold<=255);
            validate(f.x>=-128 && f.x<128 && f.y>=-128 && f.y<128 &&
                     right>f.x && right<=256 && bottom>f.y && bottom<=256);
            f.w=right-f.x; f.h=bottom-f.y;
            const auto data=bytes(dir/(stem+"_"+std::to_string(strip)+"_"+std::to_string(j)+".png"),262144);
            validate(data.size()>=33 && data.compare(0,8,"\x89PNG\r\n\x1a\n")==0 &&
                     data.compare(12,4,"IHDR")==0);
            auto dimension=[&](int p,int v) {
                return !data[p] && !data[p+1] && Uint8(data[p+2])*256+Uint8(data[p+3])==v;
            };
            validate(dimension(16,f.w) && dimension(20,f.h));
            auto* stream=SDL_IOFromConstMem(data.data(),data.size());
            validate(stream!=nullptr);
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> surface(
                SDL_LoadPNG_IO(stream,true),SDL_DestroySurface);
            validate(surface && surface->w==f.w && surface->h==f.h);
            f.image.reset(SDL_CreateTextureFromSurface(renderer,surface.get()));
            validate(f.image && SDL_SetTextureBlendMode(f.image.get(),SDL_BLENDMODE_BLEND) &&
                     SDL_SetTextureScaleMode(f.image.get(),SDL_SCALEMODE_NEAREST));
        }
    }
}
void ClassicArt::reset() {
    frames={}; renderer=nullptr; attempted=false; invalid=false;
}
void ClassicArt::ensure(SDL_Renderer* r,const fs::path& preferences) {
    if (attempted || !enabled) return;
    attempted=true;
    try {
        const auto link=preferences/"classic-path.txt";
        fs::path dir;
        if (fs::exists(link)) {
            auto path=bytes(link,4096);
            while (!path.empty() && (path.back()=='\r' || path.back()=='\n')) path.pop_back();
            if (path.starts_with("\xef\xbb\xbf")) path.erase(0,3);
            validate(path.find_first_of("\r\n\0",0,3)==std::string::npos);
            dir=fs::path(std::u8string(path.begin(),path.end()));
            validate(dir.is_absolute());
        } else {
            const auto* base=SDL_GetBasePath();
            if (!base) return;
            const std::string s(base);
            dir=fs::path(std::u8string(s.begin(),s.end()))/"classic";
            if (!fs::exists(dir)) return;
        }
        renderer=r;
        read(dir,"ltank"); read(dir,"HQ");
    } catch (const std::exception&) {
        reset(); attempted=true; invalid=true;
    }
}
void ClassicArt::blit(int index,float x,float y,float scale,bool east,bool center) const {
    const auto& f=frames.at(index);
    const float u=center?-.5f*f.w:float(f.x),v=center?-.5f*f.h:float(f.y);
    const SDL_FRect to{x+u*scale,y+v*scale,scale*f.w,scale*f.h};
    auto* tex=f.image.get();
    client::require(SDL_SetTextureColorMod(tex,255,east?166:255,east?147:255));
    client::require(SDL_RenderTexture(renderer,tex,nullptr,&to));
}
void ClassicArt::headquarters(float x,float y,bool east,int hp,int maximum,Uint32 tick) const {
    if (!hp) { blit(72,x,y,.63f,east,true); return; }
    int first=hp*2<=maximum?64:56;
    int period=0;
    for (int j=0;j<8;++j) period+=frames[first+j].hold+1;
    int pos=int(tick*5/24)%period;
    while (pos>frames[first].hold) { pos-=frames[first].hold+1; ++first; }
    blit(first,x,y-3,.63f,east,true);
}
void ClassicArt::tank(float x,float y,float yaw,float dx,float dy,bool east,int flash) const {
    const int chassis=(int(std::lround(yaw/450.f))+10)%8;
    const int gun=(int(std::lround(std::atan2(dy,dx)*8.f/3.14159265f))+20)%16;
    blit(chassis,x,y,1.f,east);
    blit(8+gun*3+flash,x,y,1.f,east);
}
}
