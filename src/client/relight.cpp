#include "basin_view.hpp"
#include "surface_light.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace wi::basin::ui {
namespace {
float sat(float x) { return std::clamp(x,0.f,1.f); }
int at(float x,float y) { return cell(int(std::floor(x/tile)),int(std::floor(y/tile))); }
float square(float v) { return v*v; }
struct Flash { Beam light; float age; int seed; };
constexpr int lifetime=125;
constexpr int resolution=2;
Tex7 falloff(SDL_Renderer* r,SDL_BlendMode blend) {
    constexpr int size=64;
    Tex7 t(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,size,size),SDL_DestroyTexture);
    SDL_Color pixels[size*size];
    for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
        const float d=square((x-31.5f)/32)+square((y-31.5f)/32);
        pixels[y*size+x]={255,255,255,Uint8(255*square(sat(1-d))/(1+4*d))};
    }
    if (!t || !SDL_UpdateTexture(t.get(),nullptr,pixels,4*size) ||
        !SDL_SetTextureBlendMode(t.get(),blend)) return {};
    SDL_SetTextureScaleMode(t.get(),SDL_SCALEMODE_LINEAR);
    return t;
}
// Work in world pixels. Shrink soft lobes at the edge of visibility so a
// light cannot brighten the boundary or leak out of the player's sight.
float clearance(const View& v,float x,float y,float radius) {
    const auto& w=v.world;
    if (!w.visible(v.side,at(x,y))) return 0;
    const int x0=int(std::floor((x-radius)/tile)),x1=int((x+radius)/tile);
    const int y0=int(std::floor((y-radius)/tile)),y1=int((y+radius)/tile);
    for (int j=y0;j<=y1;++j) for (int i=x0;i<=x1;++i) if (!w.visible(v.side,cell(i,j))) {
        const float dx=x-std::clamp(x,float(i*tile),float((i+1)*tile));
        const float dy=y-std::clamp(y,float(j*tile),float((j+1)*tile));
        radius=std::min(radius,std::max(0.f,std::sqrt(dx*dx+dy*dy)-1));
    }
    return radius;
}
void puff(SDL_Renderer* r,const Tex7& tex,SDL_FPoint base,float x,float y,
          float radius,SDL_Color tint,float strength,float aspect=1) {
    if (!tex || radius<.5f || strength<.004f) return;
    SDL_SetTextureColorMod(tex.get(),tint.r,tint.g,tint.b);
    SDL_SetTextureAlphaModFloat(tex.get(),sat(strength));
    SDL_FRect dest{base.x+x-radius,base.y+y-radius*aspect,2*radius,2*radius*aspect};
    SDL_RenderTexture(r,tex.get(),nullptr,&dest);
}
}
Sun solarDirection(double phase) {
    const double angle=phase*1.5707963267948966;
    const float z=sat(float(std::sin(angle)));
    const float x=float(std::cos(angle)),y=-.44f;
    const float norm=1/std::sqrt(x*x+y*y+z*z);
    return {x*norm,y*norm,z*norm,.76f*lampLevel(sat(z*1.65f))};
}
struct Relight::Scene {
    Pipeline pipeline;
    Materials bank;
    Sun sun{};
    float night=0,seconds=0;
    Tex7 halo,soft,shadow;
    int sw=0,sh=0;
    std::unordered_set<int> painted;
    std::vector<Flash> flashes;
    std::vector<Beam> fixtures;
    struct Door { int pos,facing,side,born; std::vector<SDL_FPoint> points; };
    std::vector<Door> doors;
    explicit Scene(SDL_Renderer* r):pipeline(r),halo(falloff(r,SDL_BLENDMODE_ADD)),soft(falloff(r,SDL_BLENDMODE_BLEND)) {}
    void cast(SDL_Renderer*,const View&);
};
Actor::Spot Relight::display(const Actor& unit,int ticks,double fraction) const {
    if (scene && active() && unit.exitFacing>=0 && valid(unit.exitFrom)) {
        const int kind=unit.kind<eagle?hrc:vts;
        for (const auto& d:scene->doors) if (d.pos==unit.exitFrom && d.facing==unit.exitFacing &&
            d.side==unit.side && d.born<=unit.born && d.points.size()==std::size_t(kind==hrc?2:1)) {
            const auto bay=apron(kind,d.pos,d.facing);
            const auto& origin=d.points[unit.pos==bay.cells[0] || kind==vts?0:1];
            const auto landing=unit.place(fraction);
            const double t=std::clamp((ticks-unit.born+fraction)/unit.crossing(),0.,1.);
            const double half=footprint(kind,d.facing).w*16.;
            return {std::lerp(col(d.pos)*32.+half+origin.x,landing.x,t),
                    std::lerp(row(d.pos)*32.+half+origin.y,landing.y,t)};
        }
    }
    return unit.display(ticks,fraction);
}
bool Relight::gpu() const { return active() && scene && scene->pipeline.pass; }
int Relight::surfaces() const { return active() && scene?int(scene->painted.size()):0; }
int Relight::rejected() const { return scene?scene->bank.errors:0; }
bool Relight::painted(int id) const { return active() && scene && scene->painted.contains(id); }
bool Relight::terrain(SDL_Renderer* r,int biome,bool beginPass) const {
    if (!gpu()) return false;
    if (!beginPass) return SDL_SetGPURenderState(r,nullptr);
    LightArgs args{};
    args.sun=scene->sun;
    args.layout[0]=float(biome); args.layout[3]=1; args.team[3]=scene->seconds;
    return scene->pipeline.bind(r,args);
}
void Relight::advance(const World& w) {
    while (!marks.empty() && (w.ticks-marks.front().tick>lifetime || w.ticks<marks.back().tick)) marks.pop_front();
    auto record=[&](float x,float y,float dx,float dy,bool crater) {
        const int p=at(x,y);
        if (!valid(p) || w.surface(p)=='~') return;
        unsigned viewers=0;
        for (int s=0;s<w.sides();++s) if (w.visible(s,p)) viewers|=1u<<s;
        if (!viewers) return;
        if (marks.size()>=2048) marks.pop_front();
        marks.push_back({x,y,dx,dy,w.ticks,viewers,crater});
    };
    for (const auto& a:w.all) {
        if (!a.alive() || a.kind<eagle || !portable(a.kind) || a.next<0 ||
            (a.kind==bullpup && a.service) || (w.ticks+a.id)%3) continue;
        const auto p=a.place(),q=a.place(.5);
        const float dx=float(q.x-p.x),dy=float(q.y-p.y),length=std::hypot(dx,dy);
        if (length>.01f) record(float(p.x),float(p.y),dx/length,dy/length,false);
    }
    for (const auto& e:w.effects) if (e.damage<=forced && e.kind>=eagle && e.due==w.ticks) {
        const bool ruin=e.damage==destroyed;
        record(col(e.dest)*32.f+16*(ruin?footprint(e.kind,e.facing).w:1),row(e.dest)*32.f+16*(ruin?footprint(e.kind,e.facing).h:1),0,0,true);
    }
}
void Relight::begin(SDL_Renderer* r,const View& v,double phase) {
    if (!active()) return;
    if (!scene) scene=std::make_shared<Scene>(r);
    auto& s=*scene;
    if (s.bank.root.empty() && !v.art.audio.empty()) s.bank.scan(v.art.audio.parent_path());
    s.sun=solarDirection(phase);
    s.night=lampLevel(v.art.darkness);
    s.painted.clear(); s.flashes.clear(); s.fixtures.clear(); s.doors.clear();
    const double now=v.world.ticks+double(v.subTick);
    s.seconds=float(std::fmod(now/12.5,4096.));
    for (const auto& e:v.world.effects) {
        if (now<e.start || e.damage>forced) continue;
        const float age=float(now-e.due),elapsed=float(now-e.start);
        const bool ruin=e.damage==destroyed;
        const float x=col(e.origin)*32.f+16,y=row(e.origin)*32.f+16;
        const float u=col(e.dest)*32.f+16*(ruin?footprint(e.kind,e.facing).w:1);
        const float t=row(e.dest)*32.f+16*(ruin?footprint(e.kind,e.facing).h:1);
        if (!ruin && elapsed<3 && v.world.visible(v.side,e.origin)) {
            const float len=std::max(.01f,std::hypot(u-x,t-y));
            s.flashes.push_back({{x+13*(u-x)/len,y+13*(t-y)/len,12,30,1,.67f,.27f,.82f*(1-elapsed/3)},-1,e.origin});
        }
        if (age<0 && (e.kind==rocket || e.kind==hydra || e.kind==trooper) &&
            v.world.visible(v.side,e.origin) && v.world.visible(v.side,e.dest)) {
            const float f=elapsed/std::max(1,e.due-e.start);
            s.flashes.push_back({{x+f*(u-x),y+f*(t-y),17,21,1,.54f,.18f,.58f},-1,e.origin});
        }
        if (age>=0 && age<9 && v.world.visible(v.side,e.dest))
            s.flashes.push_back({{u,t,ruin?29.f:14.f,ruin?78.f:39.f,1,.44f,.105f,
                (1-age/9)*(ruin?1.48f:.92f)},age,e.dest+e.due});
    }
    if (v.showArt && v.art.yard.ready() && !s.bank.mounted[hq] && s.night<1) {
        for (const auto& a:v.world.all) {
            if (!a.alive() || a.kind!=hq || !v.world.seen(v.side,a)) continue;
            const auto clock=YardClock::at(v.world,a,v.subTick);
            const auto weld=v.art.yard.lights(clock);
            if (weld.arc<=0) continue;
            const float x=col(a.pos)*32.f+64+weld.weld.x,y=row(a.pos)*32.f+64+weld.weld.y;
            s.flashes.push_back({{x,y,13,19,.31f,.78f,1,.51f*weld.arc*(1-s.night)},-1,a.id});
        }
    }
    for (auto& flash:s.flashes) {
        auto& b=flash.light;
        b.radius=clearance(v,b.x,b.y,b.radius);
    }
}
// Project the footprint in the direction opposite the sun. Contact and
// penumbra share a max mask, so overlapping actors cannot double-darken.
void Relight::Scene::cast(SDL_Renderer* r,const View& v) {
    const auto base=v.base(),lo=v.toMap(ox,oy),hi=v.toMap(ox+v.mapW(),oy+v.mapH());
    const float left=std::floor((lo.x-base.x)/resolution)*resolution-2;
    const float top=std::floor((lo.y-base.y)/resolution)*resolution-2;
    const int w=int((hi.x-lo.x)/resolution)+5,h=int((hi.y-lo.y)/resolution)+5;
    if (!shadow || w!=sw || h!=sh) {
        sw=w;sh=h;
        shadow.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,w,h),SDL_DestroyTexture);
        if (!shadow || !SDL_SetTextureBlendMode(shadow.get(),SDL_BLENDMODE_BLEND)) return;
        SDL_SetTextureScaleMode(shadow.get(),SDL_SCALEMODE_LINEAR);
    }
    void* buf=nullptr;
    int pitch=0;
    if (!SDL_LockTexture(shadow.get(),nullptr,&buf,&pitch)) return;
    auto line=[&](int j){return reinterpret_cast<SDL_Color*>(static_cast<Uint8*>(buf)+j*pitch);};
    for (int j=0;j<h;++j) std::fill_n(line(j),w,SDL_Color{9,16,25,0});
    for (const auto& a:v.world.all) {
        if (!a.alive() || (a.kind==bullpup && a.service) || !v.world.seen(v.side,a)) continue;
        const auto p=a.display(v.world.ticks,v.subTick);
        const float x=float(p.x)+(a.def().w-1)*16,y=float(p.y)+(a.def().h-1)*16;
        const bool mobile=portable(a.kind);
        const float rx=mobile?(a.kind<eagle?3.f:9.f):a.def().w*13.f,ry=mobile?rx*.65f:a.def().h*12.f;
        const float ht=mobile?7.f:std::min(41.f,ry+7);
        const float dx=-ht*sun.x/(sun.z+.47f),dy=-ht*sun.y*.79f/(sun.z+.47f);
        const float inv=1/std::max(.01f,square(dx/rx)+square(dy/ry));
        const float fade=mobile?1.f:placement(v.world,a,v.subTick);
        const int i0=std::max(0,int((x-left+std::min(dx,0.f)-rx-10)/resolution));
        const int i1=std::min(w,int((x-left+std::max(dx,0.f)+rx+10)/resolution));
        const int j0=std::max(0,int((y-top+std::min(dy,0.f)-ry-10)/resolution));
        const int j1=std::min(h,int((y-top+std::max(dy,0.f)+ry+10)/resolution));
        auto edge=[&](float u,float v0) {
            u=std::abs(u)/rx; v0=std::abs(v0)/ry;
            return mobile?u*u+v0*v0:std::max(u,v0)+.14f*std::min(u,v0);
        };
        for (int j=j0;j<j1;++j) for (int i=i0;i<i1;++i) {
            const float u=left+i*resolution+1,v0=top+j*resolution+1;
            if (!v.world.visible(v.side,at(u,v0))) continue;
            const float a0=u-x,b0=v0-y,t=sat((dx*a0/square(rx)+dy*b0/square(ry))*inv);
            const float contact=98*sat((1.36f-edge(a0,b0))*2.1f)*(1-.65f*night);
            const float castLight=116*sun.power*sat((1.21f-edge(a0-dx*t,b0-dy*t))*(3.1f-1.8f*t));
            auto& alpha=line(j)[i].a;
            alpha=std::max(alpha,Uint8(std::max(contact,castLight)*fade));
        }
    }
    SDL_UnlockTexture(shadow.get());
    const SDL_FRect dest{base.x+left,base.y+top,float(w*resolution),float(h*resolution)};
    SDL_RenderTexture(r,shadow.get(),nullptr,&dest);
}
void Relight::ground(SDL_Renderer* r,const View& v) const {
    if (!active() || !scene) return;
    if (mode==LightMode::shadows) scene->cast(r,v);
    const auto base=v.base(),lo=v.toMap(ox,oy),hi=v.toMap(ox+v.mapW(),oy+v.mapH());
    const SDL_Color color=v.biome==Biome::snow?SDL_Color{70,100,131,255}:SDL_Color{42,27,14,255};
    for (const auto& m:marks) {
        const float x=m.x+base.x,y=m.y+base.y;
        if (x<lo.x-22 || x>hi.x+22 || y<lo.y-22 || y>hi.y+22 ||
            !(m.viewers&(1u<<v.side)) || !v.world.visible(v.side,at(m.x,m.y))) continue;
        const float age=v.world.ticks-m.tick+v.subTick;
        const float f=sat(1-age/lifetime);
        if (v.world.fog && clearance(v,m.x,m.y,m.crater?16.f:8.f)<(m.crater?16.f:8.f)) continue;
        if (m.crater) {
            puff(r,scene->soft,base,m.x,m.y,16,{15,11,8,255},.88f*f,.76f);
        } else {
            SDL_SetRenderDrawColor(r,color.r,color.g,color.b,Uint8(84*f));
            for (float d:{-5.f,5.f}) {
                const float u=x+d*m.dy,t=y-d*m.dx;
                SDL_RenderLine(r,u-4*m.dx,t-4*m.dy,u+4*m.dx,t+4*m.dy);
            }
            if (age<10) {
                const auto dirt=v.biome==Biome::snow?SDL_Color{231,242,255,255}:SDL_Color{214,185,133,255};
                puff(r,scene->soft,base,m.x+age*.4f,m.y-age*.65f,clearance(v,m.x+age*.4f,m.y-age*.65f,6+age),dirt,(1-age*.1f)*.42f);
            }
        }
    }
}
void Relight::spill(SDL_Renderer* r,const View& v) const {
    if (!active() || !scene) return;
    auto glow=[&](const Beam& b,float scale) {
        const SDL_Color c{Uint8(sat(b.r)*255),Uint8(sat(b.g)*255),Uint8(sat(b.b)*255),255};
        puff(r,scene->halo,v.base(),b.x,b.y,b.radius,c,b.gain*scale);
        puff(r,scene->halo,v.base(),b.x,b.y,b.radius*.26f,c,b.gain*.48f);
    };
    for (const auto& f:scene->flashes) glow(f.light,.34f+.34f*scene->night);
    for (const auto& b:scene->fixtures) glow(b,.26f);
}
void Relight::sparks(SDL_Renderer* r,const View& v) const {
    if (!active() || !scene) return;
    for (const auto& f:scene->flashes) {
        if (f.age<0 || f.light.radius<4) continue;
        for (int i=0;i<7;++i) {
            const float angle=float(f.seed%73)+i*2.4f;
            const float d=(1+f.age)*(1.4f+.38f*(i%4));
            const float x=f.light.x+d*std::cos(angle),y=f.light.y+d*std::sin(angle)-f.age*(4-.48f*f.age);
            if (clearance(v,x,y,3.5f)<3.5f) continue;
            puff(r,scene->halo,v.base(),x,y,3.5f,{255,184,63,255},f.light.gain);
        }
    }
}
bool Relight::object(SDL_Renderer* r,const View& v,const Actor& a,float x,float y,bool preview,
                     const std::function<void()>& crossing) const {
    if (!active() || !scene || !scene->bank.mounted[a.kind]) return false;
    const auto& w=v.world;
    const bool ruin=!a.alive(),powered=!ruin && !v.art.shortage[a.side];
    const int state=ruin?2:int(2*a.hp<a.def().hp);
    const double age=std::max(0.,w.ticks-a.born+double(v.subTick));
    const GeneratorClock clock(age);
    const int sample=int(std::fmod(age,25.)*4.8+2e-6)%120;
    LightArgs args{};
    args.sun=scene->sun;
    const auto skyNow=sky(w.light.position(w.ticks,v.subTick));
    args.sky[0]=square(skyNow.red/255);args.sky[1]=square(skyNow.green/255);args.sky[2]=square(skyNow.blue/255);
    const Uint32 color=factionColor[w.banner[a.side]];
    for (int i=0;i<3;++i) args.team[i]=float((color>>(16-i*8))&255)/255;
    const float night=scene->night;
    auto& gate=args.gates;
    gate[0]=powered?1.f:0.f;
    gate[1]=powered?night:0;
    constexpr float pulse[]{.16f,1,1,.93f,.52f,.1f};
    const float doorPulse=clock.cool<GeneratorClock::coolPulse?pulse[clock.cool]:0;
    bool stalled=false;
    if (!ruin && a.kind!=hrc && a.kind!=vts) {
        gate[2]=clock.blink<15?night*(.5f+.5f*std::cos(clock.blink*.39269908f)):0;
        if (powered && (a.kind!=generator || !state) && clock.cool<GeneratorClock::coolPulse)
            gate[3]=pulse[clock.cool];
    }
    std::string pose="idle";
    if (!ruin && a.kind==generator) pose="rotor-"+std::to_string(sample);
    if (!ruin && a.kind==hq) {
        const auto yc=YardClock::at(w,a,v.subTick);
        const bool work=a.yard.ready>=0 || (a.n && a.work<duration(a.queue[0])*100);
        pose=work?"work-"+std::to_string(yc.work*2+yc.half):"idle-"+std::to_string(sample%60);
        stalled=work && yc.stalled;
        gate[4]=yc.welding()?1.f:0.f;
        gate[7]=powered && work && !yc.stalled?1.f:0.f;
    }
    if (!ruin && factory(a.kind) && a.n)
        stalled=!a.enabled || !a.canPayTraining(w.team[a.side].credits);
    if (!ruin && a.kind==hrc) {
        const auto bc=BarracksClock::at(w,a,v.subTick);
        gate[5]=bc.reader();
        if (bc.frame>=0) {
            const bool dispatch=bc.frame>=bc.last,queued=bc.frame>=bc.queued;
            const int index=bc.frame-(queued?bc.queued:dispatch?bc.last:0);
            pose=std::string(queued?"queued-":dispatch?"dispatch-":"production-")+std::to_string(index*2+bc.half);
            gate[6]=powered?1.f:0.f;
            gate[7]=powered?bc.opening():0.f;
        }
    }
    if (!ruin && a.kind==vts) {
        pose="idle-"+std::to_string(sample%60);
        if (a.dispatch) {
            const double frameTime=a.dispatch-1+(a.exitBlocked()?0.:double(v.subTick));
            const int frameIndex=std::min(203,int(frameTime*4.8+2e-6));
            pose=std::string(a.n?"queued-":"dispatch-")+std::to_string(frameIndex);
        } else if (a.n) {
            const double paid=a.work+(stalled?0.:(v.art.shortage[a.side]?
                ((w.ticks&1)+double(v.subTick))*.5:v.subTick));
            const int index=int(paid*4.8+2e-6);
            pose=index<48?"startup-"+std::to_string(index):"production-"+std::to_string((index-48)%72);
        } else if (a.cancelTick>=0) {
            const int index=int((w.ticks-a.cancelTick+double(v.subTick))*4.8+2e-6);
            if (index<18) pose="cancel-"+std::to_string(index);
        }
        gate[7]=powered && (a.dispatch || (a.n && !stalled))?1.f:0.f;
    }
    const int tier=v.scale()>=2.25f?2:v.scale()>=1.35f?1:0;
    auto get=[&](const std::string& action,const std::string& part,int quality) {
        auto layer=scene->bank.get(a.kind,state,action,quality,a.facing,part);
        if (!layer && action!="idle") layer=scene->bank.get(a.kind,state,"idle",quality,a.facing,part);
        return layer;
    };
    auto frame=get(pose,"",tier);
    if (!frame) return false;
    // Hold all decoded layers until the pass finishes, even across LRU eviction.
    std::vector<Materials::Frame> body{frame},front;
    const int size=64*a.def().w;
    const int loadedTier=frame->n==size?0:frame->n==size*2?1:tier;
    for (const auto& part:frame->parts) {
        std::string key=pose;
        if (part.clock && !ruin) {
            const auto sampleTime=std::int64_t(age*.08*part.fps+1e-6);
            key="frame-"+std::to_string((sampleTime+part.phase)%part.count);
        }
        auto layer=get(key,part.name,loadedTier);
        if (!layer || !layer->parts.empty() || layer->circuits!=frame->circuits ||
            layer->span!=frame->span || layer->maxZ!=frame->maxZ ||
            std::abs(layer->ax/layer->n-frame->ax/frame->n)>.00001f ||
            std::abs(layer->ay/layer->n-frame->ay/frame->n)>.00001f) return false;
        (part.front?front:body).push_back(std::move(layer));
    }
    // Preset 3 keeps the legacy broken-front rule. A named entrance can
    // keep the same pulse in the damaged rear view via its own mask.
    for (std::size_t i=0;i<frame->circuits.size() && !ruin;++i) {
        const auto& c=frame->circuits[i];
        if (!(c.mask&(1<<state)) || (!c.supply && !powered) || (c.supply==2 && powered)) continue;
        float gain=0;
        switch (c.trigger) {
        case 3: gain=doorPulse; break;
        case 8: gain=1; break;
        case 9: gain=night; break;
        case 10: gain=a.dispatch?1.f:0.f; break;
        case 11: gain=a.n && !stalled?1.f:0.f; break;
        case 12: gain=stalled?1.f:0.f; break;
        default: gain=gate[c.trigger]; break;
        }
        const auto t=(std::int64_t(age*4.8+2e-6)+c.phase)%c.period;
        gate[8+i]=gain*c.curve[std::size_t(t)*c.curve.size()/c.period];
    }
    const float cx=x+a.def().w*16,cy=y+a.def().h*16;
    const float pixel=frame->span/frame->n;
    const SDL_FRect dest{cx-frame->ax*pixel,cy-frame->ay*pixel,frame->span,frame->span};
    args.layout[0]=float(frame->n);args.layout[1]=frame->span;args.layout[2]=frame->maxZ;
    int used=0;
    auto add=[&](const Beam& b) {
        if (b.gain<=0 || b.radius<.1f || used>=34) return;
        auto& p=args.lamps[used];auto& q=args.radiance[used++];
        p[0]=b.x+v.base().x-dest.x;p[1]=b.y+v.base().y-dest.y+b.z*.61566f;
        p[2]=b.z;p[3]=1/square(b.radius);
        q[0]=b.r;q[1]=b.g;q[2]=b.b;q[3]=b.gain;
    };
    for (const auto& flash:scene->flashes) {
        const auto& b=flash.light;
        if (used>=2) break;
        if (std::abs(cx-v.base().x-b.x)<b.radius+frame->span*.5f &&
            std::abs(cy-v.base().y-b.y)<b.radius+frame->span*.5f) add(b);
    }
    const auto first=scene->fixtures.size();
    for (const auto* stack:{&body,&front}) for (const auto& layer:*stack)
    for (const auto& socket:layer->sockets) {
        const float gain=socket.gain*gate[socket.group];
        if (gain<=0) continue;
        Beam b{cx-v.base().x+socket.x,cy-v.base().y+socket.y,socket.z,socket.radius,
               socket.r,socket.g,socket.b,gain};
        b.radius=clearance(v,b.x,b.y,b.radius);
        add(b);
        // Entrance light belongs to the material, not to the surrounding lawn.
        if (socket.ground && socket.group!=3 &&
            (socket.group<8 || frame->circuits[socket.group-8].trigger!=3) && b.radius>0) {
            b.radius*=.72f;b.gain=std::min(1.f,gain)*buildFade;
            scene->fixtures.push_back(b);
        }
    }
    // Preserve the hit cue on structures that no longer pass through Art::draw.
    if (!preview && a.id==v.struck && SDL_GetTicks()<v.struckUntil)
        args.sky[3]=.36f;
    const float opacity=preview?.55f:buildFade;
    bool drew=false;
    auto paint=[&](const Materials::Frame& layer) {
        args.layout[0]=float(layer->n);
        const bool bound=scene->pipeline.bind(r,args);
        bool ok=false;
        try { ok=layer->draw(r,dest,args,bound,opacity); }
        catch (const std::runtime_error&) { ++scene->bank.errors; }
        catch (...) { if (bound) SDL_SetGPURenderState(r,nullptr); throw; }
        if (bound) SDL_SetGPURenderState(r,nullptr);
        if (ok && !preview) v.art.nightMasks.push_back({layer->silhouette,dest,opacity,true});
        return ok;
    };
    for (const auto& layer:body) {
        if (!paint(layer)) { if (!drew) scene->fixtures.resize(first); return drew; }
        drew=true;
    }
    if (!preview && !ruin && a.facing>=0 && !frame->thresholds.empty())
        scene->doors.push_back({a.pos,a.facing,a.side,a.born,frame->thresholds});
    if (crossing) crossing();
    for (const auto& layer:front) if (!paint(layer)) ++scene->bank.errors;
    if (preview) { scene->fixtures.resize(first); return true; }
    if (!ruin) scene->painted.insert(a.id);
    return true;
}
}
