#include "barracks.hpp"
#include "structure_art.hpp"
#include <cmath>
#include <cstring>
#include <fstream>
#include <list>
#include <stdexcept>

namespace wi::basin::ui {
BarracksClock BarracksClock::at(const World& w,const Actor& a,float fraction) {
    if (!a.ready()) return {};
    if (a.dispatch) {
        // If all landing squares are occupied the queue keeps its paid
        // recruit inside the open door. The door motor has backup power.
        const double age=a.dispatch-1+(a.recruit>=0 && a.dispatch>doorOpen?0.:double(fraction));
        const int frameIndex=int(age*2.4+1e-6);
        // Orders can be added or cancelled while a paid recruit is
        // walking out. Switch tracks without restarting the shutters.
        if (frameIndex<dispatchFrames) return {(a.n?queued:last)+frameIndex};
    }
    if (!a.n) return {};
    const int k=a.queue[0];
    const auto cash=w.team[a.side].credits;
    const bool canPay=cash>0 && cash>=cost(k)*(a.work+1)/duration(k)-a.paid;
    double progress=a.work;
    if (w.powered(a) && canPay) {
        progress+=w.grid(a.side).brownout()?((w.ticks&1)+double(fraction))*.5:fraction;
    }
    return {int(progress*2.4+1e-6)%productionFrames};
}

// Only the built-in art needs scalar poses. Both renderers use at() above.
float BarracksClock::opening() const {
    if (frame<last) return 0;
    const int i=(frame-last)%dispatchFrames;
    if (i<4 || i>50) return 0;
    if (i<=10) return std::min(i-3,5)*.1f;
    if (i<15) return (i-5)*.1f;
    return i<=42?1.f:(51-i)/9.f;
}
float BarracksClock::reader() const {
    constexpr float weak=.09f;
    if (frame<0) return weak;
    const int i=frame>=last?(frame-last)%dispatchFrames:frame;
    const float pulse=.5f-.5f*std::cos((i%36)*.174532925f);
    if (frame<last) return weak+(1-weak)*pulse;
    if (i<3) return .86f+.046f*i;
    if (frame>=queued) return i<56?1.f:1-(1-pulse)*(i-56)/7.f;
    return i<=51?1.f:weak+(1-weak)*(63-i)/12.f;
}

namespace {
using namespace material;
namespace fs=std::filesystem;
constexpr float spanPx=111;
static_assert(spec[hrc].w==3 && spec[hrc].h==3);
void checkPack(bool test) {
    if (!test) throw std::runtime_error("Invalid Barracks pack");
}
struct Bytes {
    std::vector<Uint8> data;
    std::size_t at=0;
    void read(void* out,std::size_t count) {
        checkPack(count<=data.size()-at);
        std::memcpy(out,data.data()+at,count);
        at+=count;
    }
    unsigned word() {
        Uint8 b[4];
        read(b,4);
        return b[0]+256u*b[1]+65536u*b[2]+16777216u*b[3];
    }
};
struct Row { unsigned index,n,begin; };
struct Plane {
    std::vector<Row> rows;
    void load(Bytes& src,unsigned n,unsigned channels) {
        const auto length=src.word();
        const auto end=src.at+length;
        checkPack(end<=src.data.size());
        unsigned prev=0;
        while (src.at<end) {
            checkPack(end-src.at>=8);
            const auto index=src.word(),count=src.word();
            checkPack(index>=prev && index<n*n && count && count<=n-index%n && count*channels<=end-src.at);
            rows.push_back({index,count,unsigned(src.at)});
            src.at+=count*channels;
            prev=index+count;
        }
        checkPack(src.at==end);
    }
    void add(const Bytes& src,Image& rgb) const {
        for (auto [index,n,start]:rows) {
            const auto* p=src.data.data()+start;
            for (unsigned j=index;j<index+n;++j) {
                auto& col=rgb[j];
                col.r+=*p++; col.g+=*p++; col.b+=*p++;
            }
        }
    }
};
struct Delta { Plane off,on,mask,battery; };
struct Surface { Image off,on; std::vector<Uint8> mask; };
struct Endpoint {
    Bytes bytes;
    Surface base;
    Plane idleReader,room;
    std::vector<Delta> frames;
    void load(const fs::path& path,unsigned n,bool ruin) {
        const auto size=fs::file_size(path);
        checkPack(size>=4+9*n*n && size<=64*1024*1024);
        bytes.data.resize(std::size_t(size));
        checkPack(bool(std::ifstream(path,std::ios::binary).read(reinterpret_cast<char*>(bytes.data.data()),std::streamsize(size))));
        checkPack(bytes.word()==n);
        base.off.resize(n*n); base.on.resize(n*n); base.mask.resize(n*n);
        bytes.read(base.off.data(),4*n*n);
        bytes.read(base.on.data(),4*n*n);
        bytes.read(base.mask.data(),n*n);
        if (!ruin) {
            idleReader.load(bytes,n,3); room.load(bytes,n,3);
            frames.resize(BarracksClock::total);
        }
        for (auto& f:frames) {
            f.off.load(bytes,n,3); f.on.load(bytes,n,3);
            f.mask.load(bytes,n,1); f.battery.load(bytes,n,3);
        }
        checkPack(bytes.at==bytes.data.size());
    }
    void sample(Surface& out,int frame,bool powered) const {
        out.off=base.off; out.mask=base.mask;
        const auto* change=frame<0?nullptr:&frames.at(frame);
        if (change) {
            change->off.add(bytes,out.off);
            for (auto [index,n,start]:change->mask.rows)
                for (unsigned j=0;j<n;++j) out.mask[index+j]+=bytes.data[start+j];
        }
        out.on=powered?base.on:out.off;
        if (powered && change) room.add(bytes,out.on);
        if (!powered) idleReader.add(bytes,out.on);
        if (change) (powered?change->on:change->battery).add(bytes,out.on);
    }
};
struct Variant {
    Endpoint day,night;
    Texture mask;
};
struct Key {
    int level,state,side,frame,night;
    bool powered;
    bool operator==(const Key&) const=default;
};
struct Entry { Key key; Texture tex; };
Pixel color(const Surface& s,int i,int side) {
    const auto base=s.off[i],lit=s.on[i];
    if (side==0 || !lit.a || !s.mask[i] || (base.a<245 && lit.a!=base.a)) return lit;
    auto p=paint(base,s.mask[i],side);
    auto mix=[](int c){ return Uint8(std::clamp(c,0,255)); };
    return {mix(p.r+lit.r-base.r),mix(p.g+lit.g-base.g),mix(p.b+lit.b-base.b),lit.a};
}
}
struct BarracksArt::Pack {
    static constexpr int canvas=768;
    Variant variants[3][3];
    Texture icons[maxSides];
    Surface day,night;
    Image result;
    std::list<Entry> cache;
    SDL_Texture* get(SDL_Renderer* r,const Key& k) {
        for (auto it=cache.begin();it!=cache.end();++it) if (it->key==k) {
            cache.splice(cache.begin(),cache,it);
            return cache.front().tex.get();
        }
        const int n=canvas>>k.level;
        auto& v=variants[k.level][k.state];
        if (k.night<255) v.day.sample(day,k.frame,k.powered);
        if (k.night>0) v.night.sample(night,k.frame,k.powered);
        result.resize(n*n);
        for (int i=0;i<n*n;++i) {
            if (k.night==0 || k.night==255) {
                result[i]=color(k.night?night:day,i,k.side);
                continue;
            }
            const auto a=color(day,i,k.side),b=color(night,i,k.side);
            const int u=a.a*(255-k.night),w=b.a*k.night,total=u+w;
            if (!total) { result[i]={}; continue; }
            auto blend=[&](int x,int y){return Uint8((x*u+y*w+total/2)/total);};
            result[i]={blend(a.r,b.r),blend(a.g,b.g),blend(a.b,b.b),Uint8((total+127)/255)};
        }
        cache.push_front({k,texture(r,result,n)});
        if (cache.size()>24) cache.pop_back();
        return cache.front().tex.get();
    }
};
void BarracksArt::load(SDL_Renderer* r,const fs::path& dir) {
    pack.reset();
    try {
        std::string header;
        if (!std::getline(std::ifstream(dir/"rig.txt"),header)) return;
        if (header!="Barracks-T40") return;
        auto p=std::make_shared<Pack>();
        material::icons(r,dir/"Icons"/"128",p->icons);
        for (int level=0;level<3;++level) {
            const unsigned n=unsigned(p->canvas)>>level;
            const auto size=std::to_string(n);
            const auto root=dir/(size+"x"+size);
            for (int s=0;s<3;++s) {
                const std::string state=s==0?"Normal":s==1?"Damaged":"Ruin";
                auto& v=p->variants[level][s];
                v.day.load(root/(state+"Day.bin"),n,s==2);
                v.night.load(root/(state+"Night.bin"),n,s==2);
            }
        }
        pack=std::move(p);
    } catch (const std::exception& error) { SDL_Log("Barracks: %s",error.what()); }
}
bool BarracksArt::icon(SDL_Renderer* r,float x,float y,int side) const {
    const SDL_FRect dst{x-15,y-15,30,30};
    return pack && SDL_RenderTexture(r,pack->icons[side].get(),nullptr,&dst);
}
bool BarracksArt::draw(SDL_Renderer* r,float x,float y,int side,int state,BarracksClock clock,
                       float darkness,bool powered,bool flash,bool ghost,std::vector<NightMask>* masks) const {
    if (!pack || state<0 || state>3) return false;
    const bool site=state==3;
    const int level=material::tier(r,spanPx,pack->canvas/4),night=site?0:material::channel(darkness*255);
    const Key k{level,site?0:state,site?maxSides:side,state<2?clock.frame:-1,night,powered && state<2};
    const SDL_FRect dst{x+48-spanPx/2,y+48-spanPx/2,spanPx,spanPx};
    try {
        auto* t=pack->get(r,k);
        if (darkness>0 && !site && masks && !ghost && !flash) {
            auto& v=pack->variants[level][state];
            // RGB patches preserve alpha. Mask the physical structure, not
            // the translucent light pool baked into the powered endpoint.
            auto& cut=v.mask;
            if (!cut) cut=material::silhouette(r,v.day.base.off,pack->canvas>>level);
            masks->push_back({cut,dst});
        }
        SDL_SetTextureAlphaMod(t,ghost?136:flash?160:255);
        SDL_SetTextureBlendMode(t,flash?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND);
        return SDL_RenderTexture(r,t,nullptr,&dst);
    } catch (const std::exception&) { return false; }
}
}
