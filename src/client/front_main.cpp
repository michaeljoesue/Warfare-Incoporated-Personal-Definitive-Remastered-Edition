#include "front_audio.hpp"
#include "canvas.hpp"
#include "yard_sample.hpp"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <future>
#include <string_view>
namespace wi::ui {
int run(bool test,bool audit,bool review,bool rendering,bool accelerated,bool lightTest,bool yardTest,bool groundTest) {
    if (test) std::setvbuf(stdout,nullptr,_IONBF,0);
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("WI  /  Copper Crossing    T07 R5",test?1440:1280,test?900:800,
        test?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY),SDL_DestroyWindow);
    require(bool(window));
    const auto started=SDL_GetTicksNS();
    std::future<void> assets;
    if (basin::ui::Relight::yardB) {
        const auto* base=SDL_GetBasePath();
        require(base!=nullptr);
        const auto path=std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(base)))/"assets"/"r1b"/"yard.r1a";
        // Hash, inflate and project CPU geometry while the main thread creates
        // the window pipeline. Do not publish a playable world until both end.
        assets=std::async(std::launch::async,[path]{basin::ui::YardSample::mount(path);});
    }
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> r(
        basin::ui::fieldRenderer(window.get(),test && !accelerated),SDL_DestroyRenderer);
    require(bool(r));
    const auto ready=SDL_GetTicksNS();
    const auto pipeline=basin::ui::Pipeline::acquire(r.get());
    const auto compiled=SDL_GetTicksNS();
    std::unique_ptr<FieldResources> prepared;
    if (assets.valid()) {
        // Decode the common roster, read the material index and prepare
        // unedited ground while the independent FOUR reader works. SDL
        // resources stay on this thread and die before their renderer.
        if (basin::ui::Relight::specialists && !SDL_getenv("WI_LAZY_FIELD")) {
            prepared=std::make_unique<FieldResources>();
            const auto start=SDL_GetTicksNS();
            prepared->art.load(r.get());
            const auto sprites=SDL_GetTicksNS();
            prepared->lights.prepare(r.get(),prepared->art.audio);
            const auto materials=SDL_GetTicksNS();
            prepared->terrain.prime(r.get(),pipeline->pass!=nullptr);
            if (test) std::printf("PREPARE sprites=%.3f index=%.3f ground=%.3f\n",
                (sprites-start)/1e6,(materials-sprites)/1e6,(SDL_GetTicksNS()-materials)/1e6);
        }
        assets.get();
        const auto title=std::string("WI  /  Copper Crossing    ")+
            (basin::ui::Relight::yardC?"R1-C Hybrid":"R1-B")+"   Construction Yard "+
            basin::ui::Relight::yardVersion+"   0 degrees / normal";
        const auto stations=std::string("WI  /  Copper Crossing    R5   ")+
            basin::ui::Relight::stationVersions+basin::ui::YardSample::coverage();
        SDL_SetWindowTitle(window.get(),basin::ui::Relight::specialists?stations.c_str():title.c_str());
    }
    if (test) std::printf("STARTUP renderer=%.3f pipeline=%.3f assets_wait=%.3f total=%.3f\n",
        (ready-started)/1e6,(compiled-ready)/1e6,(SDL_GetTicksNS()-compiled)/1e6,(SDL_GetTicksNS()-started)/1e6);
    require(SDL_SetRenderLogicalPresentation(r.get(),1440,900,SDL_LOGICAL_PRESENTATION_STRETCH));
    require(SDL_SetRenderDrawBlendMode(r.get(),SDL_BLENDMODE_BLEND));
#ifdef WI_FRONT_TEST
    if (groundTest) {reviewGround(r.get(),accelerated);return 0;}
    if (yardTest) {
        if (basin::ui::Relight::specialists) reviewStations(r.get(),accelerated,std::move(prepared));
        else reviewYard(r.get(),accelerated);
        return 0;
    }
    if (lightTest) {reviewLight(r.get(),accelerated);return 0;}
    if (rendering) {
        reviewRendering(window.get(),r.get(),accelerated);
        return 0;
    }
    if (test && !audit) { smoke(r.get()); return 0; }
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
        auto& v=*front.field; front.page=Page::field;
        auto& art=v.art;
        art.load(r.get());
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
        mixer.observe(front);
        for (int i=0;i<150;++i) {
            v.step(); mixer.observe(front);
            front.draw(r.get());
            require(basin::ui::YardSample::present(r.get()));
            float pcm[960];
            mixer.mix(front.prefs,pcm,480);
        }
        const int decoded=mixer.audit();
        if (art.badFiles()) std::printf("ASSET ERROR %s fallback=%d\n",art.firstProblem.c_str(),b::count-art.types);
        const SDL_FRect preview{0,0,512,512};
        bool ground=true;
        for (auto biome:b::ui::biomes) ground&=v.ground.draw(r.get(),w,preview,biome);
        std::printf("TERRAIN procedural=grass+snow+desert drawn=%d\n",int(ground));
        std::printf("LIBRARY types=%d classic=%d sequences=%d images=%d frames=%d drawn=%d missing=%d rejected=%d failed=%d packs=%d hd=%d hdDrawn=%d hdBroken=%d sounds=%u names=%d decoded=%d delivered=%d safe=%d\n",
            art.types,art.loaded,art.documents,art.images,art.frames,sampled,art.missing,
            art.rejected,bad,art.hd.packsRead,art.hd.pictures,hdShown,art.hd.broken,mixer.filePlays,mixer.library(),decoded,w.team[0].delivered,int(w.safe()));
        // Verify decoded material layers in the game, not just folder names.
        auto probe=std::make_unique<b::ui::View>(front.folder);
        probe->reset(2); probe->cam={}; probe->world.fog=0;
        probe->art.tried=true; probe->art.audio=art.audio; probe->showArt=true;
        const int gen=probe->world.spawn(0,b::generator,b::cell(4,4));
        const int hq=probe->world.spawn(0,b::hq,b::cell(8,4));
        probe->draw(r.get(),false);
        const bool generatorOk=gen && probe->lighting7.painted(gen);
        const bool yardOk=hq && probe->lighting7.painted(hq);
        const bool structures=generatorOk && yardOk && art.barracks.ready() && !probe->lighting7.rejected();
        std::printf("STRUCTURES Generator=%d Yard=%d Barracks=%d T07_rejected=%d\n",
            int(generatorOk),int(yardOk),int(art.barracks.ready()),probe->lighting7.rejected());
        if (!structures) std::printf("ASSET ERROR missing or invalid T07 or Barracks pack\n");
#ifdef WI_FRONT_TEST
        if (review) reviewField(r.get(),art);
#else
        (void)review;
#endif
        // Full checks require all packs referenced by the current roster.
        return structures && ground && art.types==b::count && art.completeSequences() && !bad && !art.hd.broken &&
            art.hd.packsRead>=16 && hdShown>0 && decoded>=151 && decoded==mixer.library() &&
            !art.rejected && !art.missing &&
            mixer.filePlays && w.team[0].delivered==1000 && w.safe()?0:2;
    }
    front.prepared=std::move(prepared);
    front.window=window.get();
    if (!front.showWindow()) {
        front.prefs.full=false;
        front.showWindow();
        front.tell("FULL SCREEN UNAVAILABLE");
    }
    Mixer audio;
    audio.start();
    Uint64 previous=SDL_GetTicksNS(),debt=0;
    while (front.running) {
        const auto now=SDL_GetTicksNS();
        front.fit(r.get());
        const int speed=front.rate();
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type==SDL_EVENT_MOUSE_BUTTON_DOWN || event.type==SDL_EVENT_MOUSE_BUTTON_UP ||
                event.type==SDL_EVENT_MOUSE_MOTION)
                require(SDL_ConvertEventToRenderCoordinates(r.get(),&event));
            if (event.type==SDL_EVENT_AUDIO_DEVICE_REMOVED) audio.lost(event.adevice.which);
            if (event.type==SDL_EVENT_AUDIO_DEVICE_ADDED && audio.queued()<0) audio.start();
            front.event(event);
            if ((event.type==SDL_EVENT_KEY_DOWN && !event.key.repeat) || event.type==SDL_EVENT_MOUSE_BUTTON_DOWN)
                audio.cue(1,880,52);
        }
        if (SDL_GetWindowFlags(window.get())&SDL_WINDOW_MINIMIZED) {
            previous=now; debt=0; SDL_Delay(40); continue;
        }
        const float elapsed=float(now-previous)/1e9f;
        front.advanceClock(now-previous,speed,debt,[&]{audio.observe(front);});
        previous=now;
        if (!front.renderPanel && front.page==Page::field && (SDL_GetWindowFlags(window.get())&SDL_WINDOW_FULLSCREEN) &&
            (SDL_GetWindowFlags(window.get())&SDL_WINDOW_MOUSE_FOCUS)) {
            auto& view=*front.field;
            (view.playback?*view.playback:view).glide(std::min(.1f,elapsed));
        }
        audio.observe(front);
        audio.pump(front.prefs);
        front.fraction=std::min(1.f,float(debt)/1000000000.f);
        front.draw(r.get());
        require(basin::ui::YardSample::present(r.get()));
        if (!synced) SDL_DelayNS(4000000);
    }
    return 0;
}
}
#ifdef WI_FRONT_TEST
static int verifyReplay(const char* name) {
    const std::string path(name);
    const std::filesystem::path file(std::u8string(path.begin(),path.end()));
    auto view=std::make_unique<wi::basin::ui::View>(file.parent_path());
    if (!view->loadReplay(file) || !view->beginReplay()) return 1;
    while (view->probe) view->pumpProbe();
    if (!view->playback) return 1;
    // Also exercise checkpoint restore and commands spanning a rewind.
    const int start=view->anchor->world.ticks,span=view->world.ticks-start;
    for (int target:{start+span-1,start+span/3}) {
        view->jumpTo(target);
        while (view->seekGoal>=0) view->pumpSeek();
    }
    while (view->playback) view->replayTick();
    std::printf("VERIFY rules=%d span=%d inputs=%zu verified=%d\n",
                int(view->rules),span,view->tape.size(),int(view->replayOk));
    return view->replayOk?0:1;
}
#endif
int main(int argc,char** argv) {
    int code=1;
    try {
        wi::ui::require(SDL_Init(SDL_INIT_VIDEO));
#ifdef WI_FRONT_TEST
        if (argc==3 && std::string_view(argv[1])=="--verify-replay") {
            const int result=verifyReplay(argv[2]);
            SDL_Quit();
            return result;
        }
#endif
        const bool review=argc==2 && std::string_view(argv[1])=="--review-library";
        const bool audit=review || (argc==2 && std::string_view(argv[1])=="--check-library");
        const std::string_view arg=argc==2?argv[1]:"";
        const bool lightTest=arg=="--t07-gpu" || arg=="--t07-software";
        const bool groundTest=arg=="--terrain-gpu" || arg=="--terrain-software";
        const bool stations=arg=="--r1c-sites-gpu" || arg=="--r1c-sites-software";
        const bool continuous=stations || arg=="--r1c-gpu" || arg=="--r1c-software";
        const bool sample=continuous || arg=="--r1b-gpu" || arg=="--r1b-software";
        const bool yardTest=arg=="--r1-gpu" || arg=="--r1-software" || sample;
        using namespace wi::basin::ui;
        // Only the marked review package opts in on double click. Explicit
        // launches (including --original and replay checks) take precedence.
        Relight::specialists=stations || arg=="--r1c-sites";
        Relight::yardC=Relight::specialists || continuous || arg=="--r1c-hybrid";
        if (argc==1) {
            if (const auto* base=SDL_GetBasePath()) {
                std::error_code ec;
                const auto root=std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(base)));
                Relight::specialists=std::filesystem::is_regular_file(root/"r1c-sites.flag",ec);
                Relight::yardC=Relight::specialists || std::filesystem::is_regular_file(root/"r1c-hybrid.flag",ec);
            }
        }
        Relight::yardB=Relight::yardC || sample || arg=="--r1b-realtime" || arg=="--r1b-hybrid";
        if (arg=="--r1-realtime" || arg=="--r1b-realtime") Relight::yardStudy=YardStudy::realtime;
        if (Relight::yardC || arg=="--r1-hybrid" || arg=="--r1b-hybrid") Relight::yardStudy=YardStudy::hybrid;
        const bool gpu=arg=="--r1c-sites-gpu" || arg=="--r1c-gpu" || arg=="--r1b-gpu" || arg=="--review-gpu" || arg=="--t07-gpu" || arg=="--r1-gpu" || arg=="--terrain-gpu";
        const bool rendering=gpu || (argc==2 && std::string_view(argv[1])=="--review-software");
        code=wi::ui::run(groundTest || yardTest || lightTest || audit || rendering || (argc==2 && std::string_view(argv[1])=="--smoke"),
                         audit,review,rendering,gpu,lightTest,yardTest,groundTest);
    } catch (const std::exception& e) {
        std::fprintf(stderr,"GAME error %s\n",e.what());
        if (argc==1 || (argc==2 && (std::string_view(argv[1])=="--r1c-hybrid" || std::string_view(argv[1])=="--r1b-hybrid" || std::string_view(argv[1])=="--r1b-realtime")))
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Copper Crossing",e.what(),nullptr);
    }
    SDL_Quit();
    return code;
}
