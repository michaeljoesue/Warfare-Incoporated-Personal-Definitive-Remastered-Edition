#include "daylight.hpp"
#include "wi/match.hpp"
#include "structure_art.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace wi::basin::ui {
GeneratorClock::GeneratorClock(double age) {
    // 25 simulation ticks are two seconds. Deriving all indices from age
    // avoids drift at fractional speeds, after a pause or when seeking a replay.
    const double cycle=std::fmod(std::max(0.,age),25.);
    // Rotor.json contains one 60-frame revolution at 30 fps (30 rpm).
    const int sample=int(cycle*30/12.5+1e-6)%60;
    rotor=sample;
    // Entrance lamps play the six artist samples once, then stay dark
    // for four 8-frame gaps. This period must not restart at a fan wrap.
    cool=int(std::fmod(std::max(0.,age)*30/12.5,coolPeriod)+1e-6)%coolPeriod;
    // The red pulse straddles sample zero. Hold the dark midpoint for
    // one extra second so the rise and fall keep their original duration.
    blink=sample<45?std::min(sample,15):sample-30;
}
float GeneratorClock::beacon(int sample) {
    const int d=std::min(sample,30-sample);
    return d>=0 && d<8?.5f+.5f*std::cos(d*.39269908f):0.f;
}
float GeneratorClock::entrance(int sample) {
    constexpr float pulse[coolPulse]{.16f,1,1,.93f,.52f,.1f};
    return sample>=0 && sample<coolPulse?pulse[sample]:0.f;
}
namespace material {
static_assert(sizeof(Pixel)==4);
static_assert(spec[generator].w==2 && spec[generator].h==2);
void verify(bool ok) {
    if (!ok) throw std::runtime_error("invalid structure pack or texture");
}
Texture texture(SDL_Renderer* r,const Image& pixels,int size) {
    Texture t(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,size,size),SDL_DestroyTexture);
    verify(t && SDL_UpdateTexture(t.get(),nullptr,pixels.data(),4*size) &&
        SDL_SetTextureBlendMode(t.get(),SDL_BLENDMODE_BLEND) && SDL_SetTextureScaleMode(t.get(),SDL_SCALEMODE_LINEAR));
    return t;
}
Texture silhouette(SDL_Renderer* r,const Image& pixels,int size) {
    Image white(pixels.size());
    for (std::size_t i=0;i<pixels.size();++i) white[i]={255,255,255,pixels[i].a};
    return texture(r,white,size);
}
Uint8 channel(float x) { return Uint8(std::clamp(x+.5f,0.f,255.f)); }
Pixel paint(Pixel p,Uint8 mask,int side) {
    if (side>0 && side<maxSides && mask && p.b>p.r && p.b>p.g) {
        const float t=mask/255.f,c=std::min(float(p.b-p.r),1.85f*(p.b-p.g)),z=p.b-c;
        const float red=side==3?z+.7f*c:p.b;
        const float green=z+c*(side==2?.72f:side==3?.19f:.075f);
        const float blue=side==3?p.b:z+c*.065f;
        p.r=channel(p.r+t*(red-p.r));
        p.g=channel(p.g+t*(green-p.g));
        p.b=channel(p.b+t*(blue-p.b));
    }
    if (side>=paintBase && side<paintEnd && mask && p.b>p.r && p.b>p.g) {
        const auto rgb=palette[side-paintBase];
        const float t=mask/255.f,c=std::min(float(p.b-p.r),1.85f*(p.b-p.g)),base=p.b-c;
        auto mix=[&](int shift,Uint8 old) {
            return channel(old+t*(base+c*((rgb>>shift)&255)/255.f-old));
        };
        p.r=mix(16,p.r); p.g=mix(8,p.g); p.b=mix(0,p.b);
    }
    if (side==paintEnd) p.r=p.g=p.b=Uint8((p.r+2*p.g+p.b+200)/6);
    return p;
}
}
}
