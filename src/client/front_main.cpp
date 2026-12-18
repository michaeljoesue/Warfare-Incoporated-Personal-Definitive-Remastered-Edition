#include "front_audio.hpp"
#include "art.hpp"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <string_view>
namespace wi::copper::ui {
int run(bool test,bool audit,bool review) {
    using client::require;
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("WI  /  Copper Crossing    T06.5",test?1440:1280,test?900:800,
        test?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY),SDL_DestroyWindow);
    require(bool(window));
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> r(
        SDL_CreateRenderer(window.get(),test?"software":nullptr),SDL_DestroyRenderer);
    require(bool(r));
    require(SDL_SetRenderLogicalPresentation(r.get(),1440,900,SDL_LOGICAL_PRESENTATION_LETTERBOX));
    require(SDL_SetRenderDrawBlendMode(r.get(),SDL_BLENDMODE_BLEND));
    auto infantry=client::infantryAtlas(r.get());
#ifdef WI_FRONT_TEST
    if (test && !audit) { smoke(r.get(),infantry.get()); return 0; }
#endif
    require(SDL_SetWindowMinimumSize(window.get(),960,600));
    const bool synced=SDL_SetRenderVSync(r.get(),1);
    std::unique_ptr<char,decltype(&SDL_free)> root(SDL_GetPrefPath("WI","CopperCrossing"),SDL_free);
    require(bool(root));
    const std::string dir(root.get());
    Front front{std::filesystem::path(std::u8string(dir.begin(),dir.end()))};
    if (audit) {
        namespace b=wi::basin;
        front.field=std::make_unique<b::ui::View>(front.folder);
        auto& v=*front.field; front.page=Page::sandbox;
        auto& art=v.art;
        art.load(r.get(),front.folder);
        int sampled=0,bad=0;
        for (const auto& [id,seq]:art.strips) {
            for (int i=0;i<int(seq.size());++i) {
                for (bool sharp:{false,true}) {
                    art.sharp=sharp;
                    if (!art.show(r.get(),id/64,id%64,i,400,300,i%3)) ++bad;
                    else ++sampled;
                }
            }
        }
        int hdShown=0;
        art.hd.each([&](int code,int n) {
            for (int i=0;i<n;++i) for (bool harmed:{false,true})
                if (art.hd.draw(r.get(),code,float(i),n,float(i),400,300,i%3,harmed)) ++hdShown; else ++bad;
        });
        Mixer mixer;
        v.reset(2);
        auto& w=v.world;
        int id=w.spawn(0,b::guard,b::cell(4,10));
        w.spawn(1,b::guard,b::cell(6,10));
        w.spawn(0,b::processor,b::cell(12,3));
        int miner=w.spawn(0,b::bullpup,b::cell(13,5));
        w.team[0].credits=0; w.get(miner)->cargo=100;
        w.direct(miner,b::cell(12,3)); w.direct(id,b::cell(6,10));
        w.spawn(0,b::replicator,b::cell(18,9));
        mixer.observe(front);
        for (int i=0;i<150;++i) {
            v.step(); mixer.observe(front);
            front.draw(r.get(),infantry.get());
            require(SDL_RenderPresent(r.get()));
            float pcm[960];
            mixer.mix(front.prefs,pcm,480);
        }
        std::printf("LIBRARY types=%d classic=%d sequences=%d images=%d frames=%d drawn=%d missing=%d rejected=%d failed=%d packs=%d hd=%d hdDrawn=%d hdBroken=%d sounds=%u names=%d decoded=%d delivered=%d safe=%d\n",
            art.types,art.loaded,art.documents,art.images,art.frames,sampled,art.missing,
            art.rejected,bad,art.hd.packsRead,art.hd.pictures,hdShown,art.hd.broken,mixer.filePlays,mixer.library(),mixer.audit(),w.team[0].delivered,int(w.safe()));
#ifdef WI_FRONT_TEST
        if (review) reviewField(r.get(),infantry.get(),art);
#else
        (void)review;
#endif
        return art.types==b::count && art.documents>=37 && !bad && !art.hd.broken && mixer.audit()==mixer.library() && !art.rejected && !art.missing &&
            mixer.filePlays && w.team[0].delivered==1000 && w.safe()?0:2;
    }
    front.window=window.get();
    if (!front.setVideo(front.prefs.video)) {
        front.prefs.video=front.pendingMode=2;
        front.setVideo(2);
        front.tell("USING WINDOWED DEFAULT");
    }
    Mixer audio;
    audio.start();
    Uint64 previous=SDL_GetTicksNS(),debt=0;
    while (front.running) {
        const auto now=SDL_GetTicksNS();
        front.expire(SDL_GetTicks());
        const int speed=front.rate();
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type==SDL_EVENT_MOUSE_BUTTON_DOWN || event.type==SDL_EVENT_MOUSE_BUTTON_UP ||
                event.type==SDL_EVENT_MOUSE_MOTION)
                require(SDL_ConvertEventToRenderCoordinates(r.get(),&event));
            if (event.type==SDL_EVENT_RENDER_DEVICE_RESET) {
                front.art.reset(); infantry=client::infantryAtlas(r.get());
            }
            if (event.type==SDL_EVENT_AUDIO_DEVICE_REMOVED) audio.lost(event.adevice.which);
            if (event.type==SDL_EVENT_AUDIO_DEVICE_ADDED && audio.queued()<0) audio.start();
            auto orders=front.game.orders.size();
            front.event(event);
            if (front.game.orders.size()>orders && front.page==Page::combat) audio.cue(3,420,90);
            else if ((event.type==SDL_EVENT_KEY_DOWN && !event.key.repeat) || event.type==SDL_EVENT_MOUSE_BUTTON_DOWN)
                audio.cue(1,880,52);
        }
        if (SDL_GetWindowFlags(window.get())&SDL_WINDOW_MINIMIZED) {
            previous=now; debt=0; SDL_Delay(40); continue;
        }
        if (speed<=0 || front.rate()!=speed) debt=0;
        else debt+=std::min<Uint64>(now-previous,250000000)*60*speed;
        previous=now;
        for (int k=0;k<6 && front.consumeTime(debt);++k) audio.observe(front);
        audio.observe(front);
        audio.pump(front.prefs);
        front.fraction=std::min(1.f,float(debt)/1000000000.f);
        front.draw(r.get(),infantry.get());
        require(SDL_RenderPresent(r.get()));
        if (!synced) SDL_DelayNS(4000000);
    }
    return 0;
}
}
int main(int argc,char** argv) {
    int code=1;
    try {
        wi::client::require(SDL_Init(SDL_INIT_VIDEO));
        const bool review=argc==2 && std::string_view(argv[1])=="--review-library";
        const bool audit=review || (argc==2 && std::string_view(argv[1])=="--check-library");
        code=wi::copper::ui::run(audit || (argc==2 && std::string_view(argv[1])=="--smoke"),audit,review);
    } catch (const std::exception& e) {
        std::fprintf(stderr,"COPPER error %s\n",e.what());
        if (argc==1) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Copper Crossing",e.what(),nullptr);
    }
    SDL_Quit();
    return code;
}
