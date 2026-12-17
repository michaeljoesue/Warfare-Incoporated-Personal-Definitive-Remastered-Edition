#include "front_audio.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace wi::copper::ui {
Mixer::~Mixer() { close(); }
void Mixer::close() {
    if (stream) SDL_DestroyAudioStream(stream);
    stream=nullptr;
}
void Mixer::lost(SDL_AudioDeviceID device) {
    if (stream && SDL_GetAudioStreamDevice(stream)==device) close();
}
bool Mixer::start() {
    close();
    if (!(SDL_WasInit(SDL_INIT_AUDIO)&SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    SDL_AudioSpec spec{};
    spec.channels=2; spec.freq=sampleRate; spec.format=SDL_AUDIO_F32;
    stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
    if (stream && !SDL_ResumeAudioStreamDevice(stream)) close();
    return stream!=nullptr;
}
void Mixer::cue(int channel,float hz,int ms,float pan) {
    if (channel<1 || channel>4) return;
    for (const auto& v:voices)
        if (v.channel==channel && v.hz==hz && v.age<v.duration && v.age<sampleRate/32) return;
    for (auto& v:voices) if (v.age>=v.duration) {
        v={channel,0,ms*sampleRate/1000,hz,std::clamp(pan,-1.f,1.f)};
        return;
    }
}
bool Mixer::play(const std::string& name,int channel,float pan,float gain) {
    const auto wave=bank.wave(name);
    if (!wave) return false;
    // A volley that starts together is heard once, at its loudest.
    for (auto& v:voices) if (v.wave==wave && v.age<v.duration && v.age<sampleRate/24) {
        v.gain=std::max(v.gain,gain); return true;
    }
    auto slot=std::find_if(voices.begin(),voices.end(),[](auto& v){return v.age>=v.duration;});
    if (slot==voices.end()) {
        slot=std::min_element(voices.begin(),voices.end(),[](auto& a,auto& b){
            return (a.channel>2?2:a.gain)<(b.channel>2?2:b.gain); });
        if (slot->channel>2 || slot->gain>=gain) return true;
    }
    *slot={channel,0,int(wave->size()),0,std::clamp(pan,-1.f,1.f),gain,wave};
    ++filePlays;
    return true;
}
void Mixer::field(const basin::ui::View& display) {
    using namespace basin;
    const auto& w=display.world;
    const int side=display.side;
    const bool local=display.showArt;
    auto hear=[&](int p,float& pan,float& gain) {
        // Full volume on screen, fading over the next ten tiles.
        const float x=col(p)-display.leftCol+.5f,y=row(p)-display.topRow+.5f;
        const float out=std::max({0.f,-x,x-basin::ui::across,-y,y-basin::ui::downMap});
        pan=std::clamp((x-basin::ui::across*.5f)/(basin::ui::across*.5f),-1.f,1.f);
        gain=1-out/10;
        return gain>0 && w.visible(side,p);
    };
    auto noise=[&](const char* name,int p,float hz,int ms) {
        float pan=0,gain=0;
        if (hear(p,pan,gain) && (!local || !play(name,2,pan,gain)) && gain==1) cue(2,hz,ms,pan);
    };
    auto announce=[&](const char* name,float hz,int ms) { if (!local || !play(name,4)) cue(4,hz,ms); };
    constexpr const char* fire[]{"MachineGunInfantryFire","RocketInfantryFire","","AndyFire","AndyFire",
        "MachineGunVehicleFire","LightTankFire","RocketVehicleFire","MediumTankFire","ArtilleryFire"};
    for (const auto& e:w.effects) {
        const bool round=e.damage==shot || e.damage==forced;
        if (e.start>basinTick && e.start<=w.ticks) {
            const unsigned roll=unsigned(e.origin*7+e.start);
            if (round) {
                // Automatic weapons have one recording for the whole burst.
                const bool trailing=volleys(e.kind)==3 && std::any_of(w.effects.begin(),w.effects.end(),[&](auto& o){
                    return o.from==e.from && o.start<e.start && e.start-o.start<=6; });
                if (!trailing) {
                    noise(e.kind==gatling?"MachineGunTowerFire":e.kind==rocket?"RocketTowerFire":fire[std::min<int>(e.kind,cyclops)],
                          e.origin,102.f+float(e.kind%4)*12,90);
                    ++shots;
                }
            } else if (e.damage==destroyed) {
                const std::string cry="InfantryDestroyed"+std::to_string(roll%5);
                noise(e.kind==scout?"AndyDestroyed":e.kind==marksman?"FoxDestroyed":e.kind<eagle?cry.c_str():
                      portable(e.kind) || e.kind==wall?"VehicleDestroyed":e.kind==replicator?"ReplicatorDestroyed":"HeadquartersDestroyed",e.dest,53,245);
            } else if (e.damage==wounded) noise("HeadquartersDamaged",e.origin,61,180);
            else if (e.damage==copied) noise("ReplicatorBuild",e.origin,464,140);
            else if (e.side==side) {
                if (e.damage==built) announce(!portable(e.kind)?"HeadquartersStructureReady":e.kind<eagle?
                    "HumanResourceCenterUnitReady":"VehicleTransportStationVehicleReady",496,140);
                else if (e.damage==taken) announce("TakeoverSpecialistStructureCaptured",528,140);
                else if (e.damage==expanded) announce("MobileHeadquartersDeploy",560,140);
                else if (e.damage==salvaged) announce("GameCreditsIncreasing",592,140);
            }
        }
        if (round && e.due>basinTick && e.due<=w.ticks) {
            const char* hit=e.kind==broadsword?"LightTankImpact":e.kind==liberator?"MediumTankImpact":
                e.kind==cyclops?"ArtilleryImpact":e.kind==trooper?"RocketInfantryImpact":
                e.kind==hydra?"RocketVehicleImpact":e.kind==rocket?"RocketTowerImpact":nullptr;
            if (hit) noise(hit,e.dest,71,100);
        }
    }
    bool stalled=false;
    for (const auto& a:w.all) if (a.alive() && a.kind==bullpup && a.action==haul && a.service) {
        if (a.service==3) noise("GalaxiteProcessorDoorOpening",a.pos,220,60);
        if (!a.cargo && a.service==dockIn+12) noise("GalaxiteProcessorDoorClosing",a.pos,200,60);
        stalled=stalled || (a.side==side && a.cargo && a.service==dockIn && w.team[side].credits>=w.grid(side).storage);
    }
    const auto& s=w.team[side];
    if (basinSide==side) {
        if (s.tech&~basinTech&1) announce("GameNewRecruitOptions",620,200);
        if (s.tech&~basinTech&2) announce("GameNewVehicleOptions",650,200);
    }
    unsigned open=0;
    for (int k=hrc;k<count;++k) if (constructible(k) && !w.requirement(side,k)) open|=1u<<k;
    if (basinSide==side && options && (open&~options)) announce("GameNewStructureOptions",680,160);
    if (w.first(side,basin::hq)) options=open;
    if (w.grid(side).brownout() && w.ticks-powerNotice>=375) { powerNotice=w.ticks; announce("ReactorPowerTooLow",150,260); }
    if (stalled && w.ticks-storeNotice>=375) { storeNotice=w.ticks; announce("GalaxiteWarehouseTooFull",180,260); }
    if (basinSide==side && s.delivered/500>basinIncome/500) announce("GameCreditsIncreasing",565,90);
    if (w.result && !basinResult) announce(w.result==side+1?"GameWinLevel":"GameLoseLevel",w.result==side+1?780.f:170.f,600);
}
void Mixer::observe(const Front& f) {
    if (f.page==Page::sandbox && f.field) {
        const auto& view=*f.field;
        const auto& display=view.playback?*view.playback:view;
        const auto& world=display.world;
        if (display.showArt && display.art.audio!=bank.root()) bank.open(display.art.audio,display.art.cues);
        if (basinTick>world.ticks) powerNotice=storeNotice=-100000;
        if (basinTick>=0 && basinTick<world.ticks) field(display);
        // Crews answer one at a time.
        for (const auto& name:display.voices)
            if (!display.showArt || !play(name,3)) { if (name!="Nothing") cue(3,430,70); }
        display.voices.clear();
        basinTech=world.team[display.side].tech; basinSide=display.side;
        basinTick=world.ticks; basinResult=world.result;
        basinIncome=world.team[display.side].delivered;
        return;
    }
    basinTick=-1;
    const auto& w=f.game.world;
    if (!ready || epoch!=f.audioEpoch || prior>w.tick) {
        epoch=f.audioEpoch; prior=w.tick; wells=w.owner;
        ready=true;
        for (auto& v:voices) if (v.channel!=1) v={};
        if (stream) SDL_ClearAudioStream(stream);
        return;
    }
    if (prior==w.tick) return;
    // A tick/vehicle pair can only fire once. The consumed-step cursor
    // resets on a load, replay cut or new game, never on a redraw.
    for (int i=0;i<total;++i) {
        const auto& a=w.units[i];
        if (a.fired<=prior || (i>=capacity && !w.sees(0,a.location()))) continue;
        cue(2,85.f+float(i%5)*11.f,110,(a.location().x-12)/13.f);
        ++shots;
    }
    if (wells!=w.owner) { cue(4,640,200); wells=w.owner; }
    if (w.result!=Result::live) cue(4,w.result==Result::victory?784.f:165.f,600);
    prior=w.tick;
}
void Mixer::mix(const Prefs& p,float* out,int frames) {
    constexpr float tau=6.283185307f;
    constexpr float score[]{110,164.81f,220,146.83f,130.81f,196,164.81f,123.47f};
    for (int i=0;i<frames;++i,++phase) {
        const auto musicStep=phase/(sampleRate/2);
        const float t=float(phase%(sampleRate/2))/sampleRate;
        const float base=score[(musicStep/4)%8];
        const float bed=.023f*std::sin(tau*t)*(std::sin(tau*base*t)+
                        .45f*std::sin(tau*score[musicStep%8]*t*2));
        float l=bed*p.gain[5]/100.f,r=l;
        for (auto& v:voices) {
            if (v.age>=v.duration) continue;
            if (v.wave) {
                const float sample=(*v.wave)[v.age++]*.38f*v.gain*p.gain[v.channel]/100.f;
                l+=sample*(1-v.pan*.8f); r+=sample*(1+v.pan*.8f);
                continue;
            }
            const float a=float(v.age)/v.duration;
            const float sec=float(v.age++)/sampleRate;
            const auto wave=std::sin(tau*sec*v.hz*(v.channel==2?1.25f-.5f*a:1.f));
            const auto harmonic=v.channel==3?.35f*std::sin(tau*sec*v.hz*1.5f):0.f;
            const float env=std::min(1.f,sec*250.f)*(1-a)*(1-a);
            const float sample=(wave+harmonic)*env*(v.channel==2?.16f:.11f)*p.gain[v.channel]/100.f;
            l+=sample*(1-v.pan*.8f); r+=sample*(1+v.pan*.8f);
        }
        out[i*2]=std::clamp(l*p.gain[0]/100.f,-.95f,.95f);
        out[i*2+1]=std::clamp(r*p.gain[0]/100.f,-.95f,.95f);
    }
}
int Mixer::queued() const { return stream?SDL_GetAudioStreamQueued(stream):-1; }
void Mixer::pump(const Prefs& p) {
    if (!stream) return;
    int n=queued();
    if (n<0) { close(); return; }
    std::array<float,960> buf{};
    for (;n<int(sizeof(buf))*3;n+=int(sizeof(buf))) {
        mix(p,buf.data(),480);
        if (!SDL_PutAudioStreamData(stream,buf.data(),int(sizeof(buf)))) { close(); break; }
    }
}
}
