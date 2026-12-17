#include "front_audio.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cstdio>
#include <memory>
#include <stdexcept>
namespace wi::copper::ui {
namespace {
void check(bool ok,const char* reason) { if (!ok) throw std::runtime_error(reason); }
void key(Front& f,SDL_Keycode k,SDL_Keymod mod=SDL_KMOD_NONE) {
    SDL_Event e{}; e.type=SDL_EVENT_KEY_DOWN; e.key.key=k; e.key.mod=mod; f.event(e);
}
void click(Front& f,float u,float v,bool right=false) {
    SDL_Event e{}; e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button=right?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT;
    e.button.x=u; e.button.y=v; e.button.clicks=1; f.event(e);
    e.type=SDL_EVENT_MOUSE_BUTTON_UP; f.event(e);
}
void choose(Front& f,int i) { click(f,mx+32,my+i*pitch+20); }
void frame(Front& f,SDL_Renderer* r,SDL_Texture* t,const char* name) {
    const auto before=f.game;
    f.until=0; f.pulse=0;
    f.draw(r,t);
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> img(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
    check(img && img->w==1440 && SDL_SavePNG(img.get(),name) && SDL_RenderPresent(r),"front screenshot");
    check(before==f.game,"drawing changed simulation");
}
void testFrame(const std::filesystem::path& path,Uint32 color,bool beacon=false) {
    // Deliberately span the neighbouring cell and use an off-centre pivot.
    constexpr unsigned width=144,height=64;
    std::vector<Uint32> d(32+width*height,color);
    std::fill_n(d.begin(),32,0u);
    d[0]=0x20534444; d[1]=124; d[2]=0x100f; d[3]=height; d[4]=width; d[5]=width*4;
    d[7]=1; d[19]=32; d[20]=0x41; d[22]=32; d[23]=0xff0000; d[24]=0xff00;
    d[25]=255; d[26]=0xff000000; d[27]=0x1000;
    if (beacon) {
        std::fill(d.begin()+32,d.end(),0u);
        auto box=[&](int x,int y,int w,int h,Uint32 ink) {
            for (int j=y;j<y+h;++j) std::fill_n(d.begin()+32+j*width+x,w,ink);
        };
        box(46,54,52,9,0x80213234);
        box(53,51,38,9,0xff263338);
        box(60,35,24,19,0xff1d2b31);
        box(64,35,4,16,0xff758589);
        box(54,12,36,25,0xff132129);
        box(57,15,30,18,0xff815237);
        box(60,17,24,14,color);
        box(62,18,20,3,color==0xffffbf32?0xfffff2ac:0xff975a38);
        box(51,32,42,4,0xffbec9bd);
        box(51,10,42,4,0xff333e42);
        for (int x=55;x<90;x+=10) box(x,51,5,7,0xfff9ab3b);
    }
    std::ofstream(path,std::ios::binary).write(reinterpret_cast<const char*>(d.data()),std::streamsize(d.size()*4));
}
Uint32 inspectPixel(Front& view,SDL_Renderer* r,SDL_Texture* t,int x,int y) {
    view.draw(r,t);
    SDL_Rect region{x,y,1,1};
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> pixel(SDL_RenderReadPixels(r,&region),SDL_DestroySurface);
    Uint8 a=0,b=0,c=0,d=0;
    check(pixel && SDL_ReadSurfacePixel(pixel.get(),0,0,&a,&b,&c,&d),"inspector readback");
    return (Uint32(a)<<16)|(Uint32(b)<<8)|Uint32(c);
}
void advance(Front& f,Word tick) {
    while (f.rate() && f.game.world.tick<tick) f.tick();
    check(f.game.world.tick==tick,"unexpected end");
}
}
void smoke(SDL_Renderer* r,SDL_Texture* t) {
    const auto root=std::filesystem::path("copper-trial-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"isolated data");
    {
        Front view(root);
        choose(view,0); choose(view,0);
        frame(view,r,t,"front-terrain.png");
        check(view.page==Page::setup && !view.ground.failed(),"preview");
        choose(view,3);
        check(Front(root).prefs.theme==land::Theme::snow,"saved theme");
        choose(view,3); choose(view,3);
        choose(view,4);
        check(view.page==Page::inspection && view.rate()==1,"native inspector");
        const auto snapshot=view.game;
        const auto pack=root/"terrain"/"temperate";
        std::filesystem::create_directories(pack);
        frame(view,r,t,"front-native.png");
        key(view,SDLK_LEFT); key(view,SDLK_UP);
        check(view.area.x==7 && view.area.y==1,"inspect pan");
        key(view,SDLK_RIGHT); key(view,SDLK_DOWN);
        key(view,SDLK_G); check(view.gridLines,"grid"); key(view,SDLK_G);
        std::ofstream(pack/"tiles.wi")<<"WI-TILES-1\nwater 1 0 6 8 0 a.dds b.dds\n";
        testFrame(pack/"a.dds",0xffff00ff); testFrame(pack/"b.dds",0xff00ff00);
        key(view,SDLK_R);
        check(inspectPixel(view,r,t,588,136)==0xff00ff && view.ground.overrides()==1,"override pivot");
        key(view,SDLK_SPACE);
        for (int i=0;i<12;++i) view.tick();
        check(view.inspectTick==0 && !view.rate(),"freeze");
        key(view,SDLK_SPACE);
        for (int i=0;i<6;++i) view.tick();
        check(inspectPixel(view,r,t,639,136)==0x00ff00,"override animation");
        for (int i=0;i<6;++i) view.tick();
        check(inspectPixel(view,r,t,639,136)==0xff00ff,"override loop");
        key(view,SDLK_RIGHT); // anchor to the left still contributes eight pixels
        for (int i=0;i<4;++i) key(view,SDLK_RIGHT);
        check(inspectPixel(view,r,t,83,136)==0xff00ff,"overhang clipping");
        std::filesystem::remove(pack/"b.dds");
        key(view,SDLK_R); view.draw(r,t);
        check(view.ground.failed() && !view.ground.overrides(),"atomic fallback");
        std::filesystem::remove(pack/"a.dds"); std::filesystem::remove(pack/"tiles.wi");
        key(view,SDLK_R); view.draw(r,t);
        check(!view.ground.failed() && view.game==snapshot,"reload recovery");
        const auto sample=root/"example";
        std::filesystem::create_directory(sample);
        std::ofstream(sample/"tiles.wi")<<"WI-TILES-1\ncliff 0 0 30 8 0 beacon-on.dds beacon-off.dds\n";
        testFrame(sample/"beacon-on.dds",0xffffbf32,true);
        testFrame(sample/"beacon-off.dds",0xff613828,true);
        if (!std::filesystem::exists(view.samplePath/"tiles.wi")) view.samplePath=sample;
        for (int i=0;i<5;++i) key(view,SDLK_LEFT);
        key(view,SDLK_E);
        check(inspectPixel(view,r,t,400,656)==0xffbf32 && view.example,"example lamp on");
        frame(view,r,t,"front-beacon.png");
        for (int i=0;i<30;++i) view.tick();
        check(inspectPixel(view,r,t,400,656)==0x613828,"example lamp off");
        for (auto file:{"tiles.wi","beacon-on.dds","beacon-off.dds"}) {
            std::filesystem::copy_file(sample/file,std::string("front-")+file,std::filesystem::copy_options::overwrite_existing);
            std::filesystem::remove(sample/file);
        }
        std::filesystem::remove(sample);
        key(view,SDLK_ESCAPE);
        check(!view.example && view.game==snapshot,"example escaped preview");
        std::printf("TERRAIN example blink=ok isolated=ok\n");
        check(view.page==Page::setup && view.focus==4,"inspector exit");
        choose(view,0);
        const auto before=view.game;
        for (auto file:{"front-temperate.png","front-snow.png","front-desert.png"}) {
            frame(view,r,t,file);
            check(view.game==before && !view.ground.failed() && view.ground.overrides()==0,"theme drift");
            key(view,SDLK_ESCAPE); choose(view,3); choose(view,0); choose(view,5);
            key(view,SDLK_ESCAPE); key(view,SDLK_ESCAPE); key(view,SDLK_ESCAPE);
        }
        check(view.prefs.theme==land::Theme::temperate,"three theme cycle");
        std::ofstream(pack/"tiles.wi")<<"WI-TILES-1\nground 0 0 6 0 0 missing.dds\n";
        view.ground.reset(); view.draw(r,t);
        check(view.ground.failed() && !view.ground.overrides() && view.game==before,"fallback");
        std::filesystem::remove(pack/"tiles.wi"); std::filesystem::remove(pack);
        std::filesystem::remove(root/"terrain");
        std::printf("TERRAIN UI dds_overlay=ok anchor=ok clock=ok crop=ok recovery=ok preview=ok themes=3 prefs=ok corrupt=ok state=ok\n");
    }
    {
        std::ofstream old(root/"front.ini");
        old<<"WI-FRONT-1 1 0 1 1 0\n";
    }
    Front f(root);
    check(f.hot(attack)=="Z" && f.hot(train)=="E","legacy controls");
    frame(f,r,t,"front-menu.png");
    choose(f,2); choose(f,2); choose(f,0); key(f,SDLK_Z);
    check(f.hot(train)=="Z" && f.hot(attack)=="E","swap keys");
    choose(f,2); key(f,SDLK_3);
    check(f.rebind==attack && f.hot(attack)=="E","reserved key");
    key(f,SDLK_ESCAPE);
    choose(f,2); key(f,SDLK_Q);
    check(f.rebind==-1 && Front(root).prefs==f.prefs && f.hot(attack)=="Q","persisted keys");
    frame(f,r,t,"front-keys.png");
    choose(f,6); choose(f,5);
    check(f.prefs.key==defaults,"defaults");
    key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE);
    choose(f,1);
    choose(f,2);
    check(Front(root).prefs.gain[2]==100,"mixer gain");
    frame(f,r,t,"front-audio.png");
    key(f,SDLK_ESCAPE); choose(f,0);
    choose(f,2); choose(f,4);
    check(Front(root).prefs==f.prefs && f.prefs.contrast && f.prefs.bigPointer,"accessibility");
    choose(f,2); choose(f,4);
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> previewWindow(
        SDL_CreateWindow("Display test",1280,800,SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
    check(bool(previewWindow),"test window");
    f.window=previewWindow.get();
    choose(f,0); choose(f,1);
    check(f.page==Page::confirm && f.prefs.video==2,"unconfirmed preview");
    f.expire(f.deadline);
    int width=0,height=0;
    check(SDL_GetWindowSize(f.window,&width,&height) && width==1280 && height==800 &&
        f.page==Page::video && f.prefs.video==2,"display timeout");
    choose(f,0); choose(f,1); choose(f,0);
    check(Front(root).prefs.video==3 && f.page==Page::video,"display confirmed");
    choose(f,0); choose(f,1); key(f,SDLK_ESCAPE);
    check(f.prefs.video==3 && f.pendingMode==3 && f.page==Page::video,"display rollback");
    // Hit the same well after a resize, including side bars on wide displays.
    for (int mode:{0,5,2}) {
        check(f.setVideo(mode) && SDL_SyncWindow(f.window),"resize");
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> screen(
            SDL_CreateRenderer(f.window,"software"),SDL_DestroyRenderer);
        check(screen && SDL_SetRenderLogicalPresentation(screen.get(),1440,900,SDL_LOGICAL_PRESENTATION_LETTERBOX) &&
            SDL_GetWindowSize(f.window,&width,&height),"display mapping");
        const float scale=std::min(width/1440.f,height/900.f);
        for (Cell target:{pump[0],pump[1],Cell{4,4},Cell{24,14}}) {
            SDL_Event e{};
            e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
            // SDL converts only events belonging to this renderer's window.
            e.button.windowID=SDL_GetWindowID(f.window);
            e.button.button=SDL_BUTTON_LEFT;
            e.button.x=width*.5f+(x(target)-720)*scale;
            e.button.y=height*.5f+(y(target)-450)*scale;
            check(e.button.windowID && SDL_ConvertEventToRenderCoordinates(screen.get(),&e),"event conversion");
            if (at(e.button.x,e.button.y)!=target) {
                std::fprintf(stderr,"COPPER resize %dx%d well %d,%d pointer %.2f,%.2f\n",
                             width,height,target.x,target.y,e.button.x,e.button.y);
                throw std::runtime_error("resized pointer hit");
            }
        }
    }
    f.window=nullptr;
    key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE);
    Mixer mix;
    check(mix.start(),"dummy audio stream");
    auto opts=f.prefs;
    opts.gain[5]=0;
    std::array<float,2048> pcm{};
    mix.cue(2,110,150,1); mix.mix(opts,pcm.data(),1024);
    double l=0,h=0;
    for (int i=0;i<1024;++i) { l+=std::abs(pcm[i*2]); h+=std::abs(pcm[i*2+1]); }
    check(l>0 && h>l*5,"stereo pan");
    opts.gain[2]=0;
    mix.mix(opts,pcm.data(),1024);
    check(std::all_of(pcm.begin(),pcm.end(),[](float a){return a==0;}),"channel mute");
    opts.gain[0]=0; opts.gain[5]=100;
    mix.cue(1,550,60); mix.mix(opts,pcm.data(),1024);
    check(std::all_of(pcm.begin(),pcm.end(),[](float a){return a==0;}),"master mute");
    mix.pump(f.prefs);
    check(mix.queued()>=0,"dummy audio queue");
    mix.close();
    check(mix.start(),"device reopen");
    check(f.focus==2 && f.page==Page::home,"menu focus");
    choose(f,0); choose(f,1); choose(f,0); choose(f,2);
    check(f.page==Page::ridge && f.ridge.sim.scenario()==watch::Mode::passes,"T05 route");
    key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE);
    check(f.page==Page::play && f.focus==1,"back");
    choose(f,0); choose(f,0);
    check(f.page==Page::combat && !f.rate(),"setup");
    frame(f,r,t,"front-deploy.png");
    key(f,SDLK_C);
    for (int i:{0,2}) {
        const Cell p=f.game.world.units[i].at;
        click(f,x(p),y(p));
        check(f.game.selected==(1u<<i),"selection");
        click(f,x(pump[i/2]),y(pump[i/2]),true);
    }
    key(f,SDLK_1,SDL_KMOD_CTRL);
    key(f,SDLK_SPACE);
    advance(f,185);
    key(f,SDLK_F6);
    check(f.note.starts_with("SAVED"),"first save");
    advance(f,404);
    key(f,SDLK_ESCAPE);
    choose(f,1); choose(f,0);
    check(f.page==Page::pause,"save and pause");
    const auto state=f.game;
    Front resumed(root);
    choose(resumed,1);
    frame(resumed,r,t,"front-slots.png");
    choose(resumed,3); choose(resumed,0);
    check(resumed.game.world.tick==185 && resumed.paused,"preview backup");
    key(resumed,SDLK_F9);
    check(resumed.game==state && resumed.paused,"resume current");
    key(resumed,SDLK_A); key(resumed,SDLK_1);
    check(resumed.game.selected==4,"recall");
    key(resumed,SDLK_1);
    check(resumed.highlight==4 && resumed.pulse>0,"double recall");
    mix.observe(resumed);
    check(!mix.shots,"repeated shot on load");
    key(resumed,SDLK_SPACE);
    advance(resumed,540);
    for (Word i=540;i<5000 && resumed.page==Page::combat;i+=180) {
        key(resumed,SDLK_A); key(resumed,SDLK_F);
        for (int n=0;n<180 && resumed.rate();++n) {
            resumed.tick();
            mix.observe(resumed);
            const auto count=mix.shots;
            mix.observe(resumed);
            check(mix.shots==count,"repeated shot on redraw");
            if (resumed.game.world.tick==840) frame(resumed,r,t,"front-crossing.png");
        }
    }
    check(resumed.game.world.result==Result::victory && resumed.page==Page::finished,"victory");
    check(mix.shots>0,"missing shot");
    frame(resumed,r,t,"front-win.png");
    const auto victory=resumed.game;
    choose(resumed,1);
    for (int n=0;n<5000 && resumed.tape;++n) resumed.tick();
    check(!resumed.tape && resumed.note=="REPLAY VERIFIED" && resumed.game==victory,"F5 replay");
    choose(resumed,0);
    check(resumed.game.world.tick==0 && resumed.paused && resumed.game.orders.empty(),"restart");
    key(resumed,SDLK_SPACE);
    for (int n=0;n<5000 && resumed.rate();++n) resumed.tick();
    check(resumed.game.world.result==Result::defeat,"defeat");
    choose(resumed,2); choose(resumed,3); choose(resumed,0);
    check(!resumed.running,"quit");
    Front modern(root);
    choose(modern,0); choose(modern,0); choose(modern,1); choose(modern,0);
    check(modern.game.world.rule==Rule::drive,"continuous rule");
    key(modern,SDLK_C);
    click(modern,x({8,4}),y({8,4}),true);
    SDL_SetModState(SDL_KMOD_SHIFT);
    click(modern,x({12,4}),y({12,4}),true);
    SDL_SetModState(SDL_KMOD_NONE);
    check(modern.game.world.units[0].pending==1,"shift queue");
    key(modern,SDLK_SPACE);
    advance(modern,27);
    frame(modern,r,t,"front-drive.png");
    const auto simBefore=modern.game;
    for (float fpart:{0.f,.25f,.5f,.75f,1.f}) {
        modern.fraction=fpart;
        modern.draw(r,t);
        check(modern.game==simBefore && modern.shown[0].serial==modern.game.world.units[0].serial,
              "interpolation changed simulation or identity");
    }
    key(modern,SDLK_ESCAPE); choose(modern,1); choose(modern,1);
    key(modern,SDLK_ESCAPE);
    check(modern.slot==1 && modern.game.world.tick==27,"second slot");
    Front next(root);
    choose(next,1); choose(next,1);
    check(next.game==modern.game && next.paused,"continuous UI load");
    key(next,SDLK_SPACE);
    advance(next,43);
    next.draw(r,t);
    const auto initial=next.shown[0];
    SDL_Event press{};
    press.type=SDL_EVENT_MOUSE_BUTTON_DOWN; press.button.button=SDL_BUTTON_LEFT;
    press.button.x=initial.p.x; press.button.y=initial.p.y;
    next.event(press);
    advance(next,67);
    next.draw(r,t);
    press.type=SDL_EVENT_MOUSE_BUTTON_UP;
    next.event(press);
    check(next.game.selected==1,"moving press identity");
    SDL_Event blur{}; blur.type=SDL_EVENT_WINDOW_FOCUS_LOST;
    next.event(blur);
    check(next.paused && !next.shown[0].serial,"focus loss");
    for (int i=0;i<10;++i) {
        key(next,SDLK_F9);
        check(next.game==modern.game && next.paused,"repeated reload");
    }
    key(next,SDLK_ESCAPE); choose(next,2);
    const auto live=next.game;
    choose(next,2);
    check(next.page==Page::loading && live==next.game,"failed load lost session");
    const auto damaged=root/"crossing-3.sav";
    { std::ofstream bad(damaged,std::ios::binary); bad<<"unreadable"; }
    next.preview();
    check(next.slots[2]=="NOT A COPPER SAVE","corruption preview");
    choose(next,2);
    check(next.page==Page::loading && next.game==live,"corrupt slot replaced game");
    check(!save(damaged,live).empty() && std::filesystem::file_size(damaged)==10,"corrupt slot overwritten");
    std::filesystem::remove(damaged);
    Front full(root);
    choose(full,0); choose(full,0); choose(full,1); choose(full,0);
    key(full,SDLK_C);
    full.draw(r,t);
    for (int i:{0,2}) {
        const auto p=full.shown[i].p;
        click(full,p.x,p.y);
        click(full,x(pump[i/2]),y(pump[i/2]),true);
    }
    key(full,SDLK_SPACE); advance(full,87);
    key(full,SDLK_ESCAPE); choose(full,1); choose(full,2);
    Front loaded(root);
    loaded.cycleTerrain();
    check(loaded.prefs.theme!=full.prefs.theme,"different local skins");
    choose(loaded,1); choose(loaded,2);
    loaded.draw(r,t);
    check(loaded.prefs.theme!=full.prefs.theme && !loaded.ground.failed(),"loading changed theme");
    check(loaded.game==full.game && loaded.slot==2 && loaded.paused,"load engagement");
    choose(full,0);
    key(loaded,SDLK_SPACE);
    for (int i=0;i<4000 && full.rate();++i) {
        const auto tick=full.game.world.tick;
        if (tick>=540 && tick%180==0) {
            for (auto player:{&full,&loaded}) {
                key(*player,SDLK_A); key(*player,SDLK_F);
            }
        }
        full.tick(); loaded.tick();
        check(full.game==loaded.game,"saved drive battle diverged");
    }
    check(loaded.page==Page::finished && loaded.game.world.result==Result::victory,"drive outcome");
    const auto end=loaded.game;
    key(loaded,SDLK_F5);
    for (int i=0;i<4000 && loaded.tape;++i) loaded.tick();
    check(!loaded.tape && loaded.game==end && loaded.note=="REPLAY VERIFIED","drive replay");
    choose(loaded,0);
    check(loaded.game.world.rule==Rule::drive && !loaded.game.world.tick && loaded.paused,"drive restart");
    std::filesystem::remove(damaged);
    std::printf("TERRAIN cross-theme save=87 victory=%u replay=ok\n",end.world.tick);
    std::printf("COPPER drive window restored=87 win=%u replay=ok restart=ok\n",end.world.tick);
    std::printf("COPPER display mapping=ok damaged=preserved reloads=10 selection=ok\n");
    std::printf("COPPER devices remap=ok groups=ok video=ok rollback=ok mixer=ok pan=ok drive=ok\n");
    for (auto file:{"crossing-2.sav","front.ini","crossing-1.sav","crossing-1.sav.bak"}) std::filesystem::remove(root/file);
    std::filesystem::remove(root);
    std::printf("COPPER UI play=ok prefs=ok groups=ok backup=ok reload=ok win=%u replay=ok loss=ok quit=ok\n",victory.world.tick);
}
}
