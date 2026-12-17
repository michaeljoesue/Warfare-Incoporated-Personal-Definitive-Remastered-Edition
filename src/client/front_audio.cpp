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
bool Mixer::playFile(const char* name,int channel,float pan) {
    if (soundRoot.empty()) return false;
    auto [it,newFile]=sounds.try_emplace(name);
    auto& wave=it->second;
    if (newFile) {
        std::error_code error;
        const auto path=soundRoot/name;
        const auto n=std::filesystem::file_size(path,error);
        if (error || n<45 || n>262144) return false;
        std::ifstream in(path,std::ios::binary);
        std::string wav(std::size_t(n),'\0');
        if (!in.read(wav.data(),std::streamsize(n)) || !wav.starts_with("RIFF") ||
            wav.compare(8,8,"WAVEfmt ") || wav.compare(36,4,"data")) return false;
        auto le=[&](int i){ return unsigned(Uint8(wav[i]))+(unsigned(Uint8(wav[i+1]))<<8); };
        // The local library uses mono 8 kHz PCM. Check lengths and layout
        // before allocating, then interpolate to the application's mixer.
        if (le(16)!=16 || le(18) || le(20)!=1 || le(22)!=1 || le(24)!=8000 || le(26) ||
            le(32)!=1 || le(34)!=8) return false;
        const auto count=le(40)+(le(42)<<16);
        if (!count || count>n-44) return false;
        auto samples=std::make_shared<std::vector<float>>();
        samples->reserve(count*3);
        for (unsigned i=0;i<count;++i) {
            float x=float(Uint8(wav[44+i]))-128.f;
            float y=i+1<count?float(Uint8(wav[45+i]))-128.f:0.f;
            for (int t=0;t<3;++t) samples->push_back((x+(y-x)*(t/3.f))/128.f);
        }
        wave=samples;
    }
    if (!wave) return false;
    for (const auto& v:voices) if (v.wave==wave && v.age<v.duration && v.age<sampleRate/24) return true;
    for (auto& v:voices) if (v.age>=v.duration) {
        v={channel,0,int(wave->size()),0,std::clamp(pan,-1.f,1.f),wave};
        ++filePlays; break;
    }
    return true;
}
void Mixer::observe(const Front& f) {
    if (f.page==Page::sandbox && f.field) {
        const auto& view=*f.field;
        const auto& display=view.playback?*view.playback:view;
        const auto& world=display.world;
        const auto path=display.showArt?display.art.audio:std::filesystem::path{};
        if (path!=soundRoot) { soundRoot=path; sounds.clear(); }
        if (basinTick>=0 && basinTick<world.ticks) {
            for (const auto& e:world.effects) {
                const bool impact=e.due>e.start && e.due>basinTick && e.due<=world.ticks;
                const int pos=impact?e.dest:e.origin;
                if ((!impact && e.start<=basinTick) || !world.visible(display.side,pos)) continue;
                float pan=(basin::col(pos)-display.leftCol-16)/16.f;
                if (pan>=-1 && pan<=1 && basin::row(pos)>=display.topRow &&
                    basin::row(pos)<display.topRow+basin::ui::downMap) {
                    const bool missile=e.kind==basin::rocket || e.kind==basin::hydra;
                    if (impact) {
                        if (!playFile(missile?"rocket_impact.wav":"BigTankImpact.wav",2,pan)) cue(2,71,100,pan);
                        continue;
                    }
                    if (e.damage>=basin::built) {
                        const char* file=e.damage==basin::copied?"ReplicatorBuild.wav":
                            e.damage==basin::expanded?"HQDeploy1_1P3.wav":e.damage==basin::salvaged?"CreditsUp.wav":
                            e.damage==basin::upgraded?"Repair.wav":"PlaceAndConstruct.wav";
                        if (!playFile(file,4,pan)) cue(4,400.f+float(e.damage)*32,140,pan);
                    }
                    else {
                        const char* file=!e.damage?"BigExplosion3.wav":missile?"rocket_fire.wav":
                            e.kind==basin::gatling?"tower_machgun_fire.wav":e.kind==basin::eagle?"vehicle_machgun_fire.wav":
                            e.kind==basin::trooper?"Grenade1.wav":e.kind<basin::eagle?"sri_machgun_fire.wav":
                            e.kind==basin::broadsword?"TankGun.wav":"BigTank.wav";
                        if (!playFile(file,2,pan)) cue(2,e.damage?102.f+float(e.kind%4)*12:53.f,e.damage?90:245,pan);
                        if (e.damage) ++shots;
                    }
                }
            }
            if (world.team[display.side].delivered/500>basinIncome/500 &&
                !playFile("CreditsUp.wav",4,0)) cue(4,565,90);
            if (world.result && !basinResult) cue(4,world.result==view.side+1?780.f:170.f,600);
        }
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
                const float sample=(*v.wave)[v.age++]*.38f*p.gain[v.channel]/100.f;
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
