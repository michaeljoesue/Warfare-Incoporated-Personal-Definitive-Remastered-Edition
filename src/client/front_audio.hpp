#pragma once
#include "front.hpp"
#include <map>
#include <memory>
#include <vector>

namespace wi::copper::ui {
// Only the main thread touches the world. SDL consumes queued PCM samples.
class Mixer {
    struct Voice {
        int channel=0,age=0,duration=0;
        float hz=0,pan=0;
        std::shared_ptr<const std::vector<float>> wave{};
    };
    std::array<Voice,12> voices{};
    std::filesystem::path soundRoot;
    std::map<std::string,std::shared_ptr<const std::vector<float>>> sounds;
    bool playFile(const char* file,int channel,float pan);
    SDL_AudioStream* stream=nullptr;
    Uint64 phase=0;
    unsigned epoch=0;
    Word prior=0;
    int basinTick=-1,basinIncome=0,basinResult=0;
    std::array<int,2> wells{-1,-1};
    bool ready=false;
public:
    static constexpr int sampleRate=24000;
    Mixer()=default;
    Mixer(const Mixer&)=delete;
    Mixer& operator=(const Mixer&)=delete;
    ~Mixer();
    bool start();
    void close();
    void lost(SDL_AudioDeviceID device);
    void cue(int channel,float hz,int ms,float pan=0);
    void observe(const Front& f);
    void mix(const Prefs& p,float* out,int frames);
    void pump(const Prefs& p);
    int queued() const;
    unsigned shots=0,filePlays=0;
};
}
