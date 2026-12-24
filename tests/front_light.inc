// Exercise the shipping loader and renderer with small numerical swatches.
// Never read artist masters or write inside the shipping asset directory.
static void materialCheck(SDL_Renderer* r,const std::filesystem::path& root,bool gpu) {
    namespace b=wi::basin;
    namespace lens=wi::basin::ui;
    namespace fs=std::filesystem;
    using Mode7=lens::LightMode;
    check(lens::solarDirection(.5).x>0 && lens::solarDirection(1.5).x<0 &&
          lens::solarDirection(3).power==0,"solar direction");
    Front f(root); choose(f,0); choose(f,3);
    auto& v=*f.field; v.reset(2); v.cam={};
    auto& w=v.world; w.fog=0; w.light={1,0};
    auto& fx=v.lighting7;
    const auto assets=fs::absolute(root/"fixture");
    auto make=[&](const char* name,int grid,int group,int orientation) {
        const auto dir=assets/"relight"/name/"normal";
        fs::create_directories(dir);
        std::ofstream out(dir/"idle-0.wi7",std::ios::binary);
        out<<"WI7A 32 "<<grid<<" "<<grid<<" 64 16 16 32 1\n1 0 0 18 26 1 0.7 0.4 1\n";
        for (int y=0;y<64;++y) for (int x=0;x<64;++x) {
            SDL_Color p;
            if (y<32) p=x<32?SDL_Color{158,143,137,255}:SDL_Color{Uint8(orientation),128,205,36};
            else p=x<32?SDL_Color{240,145,44,Uint8(x<6?255:0)}:
                         SDL_Color{Uint8(x>55?218:0),0,0,Uint8(group)};
            out.write(reinterpret_cast<const char*>(&p),4);
        }
        check(bool(out),"write T07 swatch");
    };
    make("generator",2,2,228);
    make("yard",4,4,25);
    make("barracks",3,8,128); // out-of-range circuit
    make("warfactory",4,0,128); // not the legacy VTS footprint
    v.art.tried=true; v.art.audio=assets/"sounds"; v.showArt=true;
    const auto gen=w.spawn(0,b::generator,b::cell(6,6));
    check(gen && w.spawn(0,b::hq,b::cell(10,6)) && w.spawn(0,b::hrc,b::cell(16,6)) &&
          w.spawn(0,b::vts,b::cell(21,6)),"T07 buildings");
    const auto before=std::make_unique<b::World>(w);
    auto sample=[&](SDL_Rect box) {
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> p(SDL_RenderReadPixels(r,&box),SDL_DestroySurface);
        check(bool(p),"T07 readback");
        p.reset(SDL_ConvertSurface(p.get(),SDL_PIXELFORMAT_RGBA32));
        check(p && p->w==box.w && p->h==box.h,"T07 pixels");
        unsigned total=0;
        for (int y=0;y<p->h;++y) for (int x=0;x<p->w;++x) {
            const auto* c=static_cast<const Uint8*>(p->pixels)+p->pitch*y+x*4;
            total+=c[0]+c[1]+c[2];
        }
        return total;
    };
    auto render=[&]() {
        f.draw(r);
        const auto p=v.toScreen(v.point(*w.get(gen)));
        return sample({int(p.x)+10,int(p.y)+10,12,12});
    };
    const auto day=render();
    const auto grass=sample({90,140,16,16});
    check(grass>26000,"daylight terrain missing");
    v.biome=lens::Biome::snow;render();
    check(sample({90,140,16,16})>grass,"snow terrain missing");
    v.biome=lens::Biome::grass;render();
    check(fx.surfaces()==2 && fx.rejected()==2 && fx.gpu()==gpu,"T07 mount, rejection or shader driver");
    check(w==*before && day==render() && day>5000,"T07 paused and simulation-neutral");
    key(f,SDLK_F8,SDL_KMOD_SHIFT);
    check(f.prefs.lighting==Mode7::shadows && Front(root).prefs.lighting==Mode7::shadows && v.tape.empty(),"T07 preference");
    render();
    const SDL_Rect field{26,98,990,560};
    const auto shaded=sample(field);
    key(f,SDLK_F8,SDL_KMOD_SHIFT); render();
    check(fx.surfaces()==0 && !fx.gpu(),"classic bypass");
    key(f,SDLK_F8,SDL_KMOD_SHIFT);
    check(day==render() && shaded!=sample(field) && w==*before,"T07 mode round trip");
    w.light={3,0}; const auto dark=render();
    check(dark<day && dark>0,"T07 night response");
    w.fog=1; std::fill(w.sight.begin(),w.sight.end(),0);
    f.draw(r);
    const auto hidden=sample(field);
    const auto hit=b::cell(12,9);
    w.effects.push_back({b::hydra,1,b::cell(8,8),hit,0,0,12,0,b::shot});
    f.draw(r);
    check(hidden==sample(field),"no hidden impact");
    w.fog=0;w.light={1,0};f.draw(r);
    const auto flash=sample(field);
    fx.advance(w);check(!fx.marks.empty(),"T07 impact mark");
    w.effects.clear();fx.marks.clear();f.draw(r);
    check(flash!=sample(field),"daytime flash");
    const int truck=w.spawn(0,b::bullpup,b::cell(4,14));
    check(truck && !w.direct(truck,b::cell(21,14)),"T07 convoy");
    for (int i=0;i<10;++i) v.step();
    check(!fx.marks.empty(),"T07 wheel tracks");
    v.reset(2);check(fx.marks.empty(),"T07 no stale tracks");
    // Only the four known fixture files were created by this test.
    for (const char* name:{"generator","yard","barracks","warfactory"}) {
        const auto folder=assets/"relight"/name;
        fs::remove(folder/"normal"/"idle-0.wi7");
        fs::remove(folder/"normal");fs::remove(folder);
    }
    fs::remove(assets/"relight");fs::remove(assets);
    std::printf("T07 swatches driver=%s dxil=%d accepted=2 rejected=2 day=%u night=%u\n",SDL_GetRendererName(r),int(gpu),day,dark);
}
void reviewLight(SDL_Renderer* r,bool gpu) {
    namespace b=wi::basin;
    namespace lens=wi::basin::ui;
    const auto root=std::filesystem::path("Light-review-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"light review folder");
    std::printf("T07 driver=%s review=%s\n",SDL_GetRendererName(r),root.string().c_str());
    SDL_SetRenderVSync(r,0);
    materialCheck(r,root,gpu);
    Front f(root);choose(f,0);choose(f,3);
    auto& v=*f.field;auto& w=v.world;
    v.art.load(r);
    std::printf("T07 legacy generator=%d yard=%d barracks=%d bad=%d\n",int(v.art.reactor.ready()),int(v.art.yard.ready()),
        int(v.art.barracks.ready()),v.art.badFiles());
    v.reset(2);v.cam={};w.fog=0;
    check(w.spawn(0,b::generator,b::cell(8,9)) && w.spawn(0,b::generator,b::cell(8,12)) &&
          w.spawn(0,b::hq,b::cell(11,8)) && w.spawn(0,b::hrc,b::cell(16,9)),"T07 legacy scene");
    for (int j=1;j<20;++j) check(w.landscape(b::cell(3+j/5,j),'~'),"T07 river");
    for (auto biome:lens::biomes) {
        v.biome=biome;
        for (int i=0;i<4;++i) {
            w.light={i,0};f.prefs.lighting=lens::LightMode::shadows;
            const auto file=root/(std::string(lens::terrainName(biome))+"-"+std::to_string(i)+".png");
            frame(f,r,file.string().c_str());
        }
    }
    for (int n:{0,500}) for (int mode:{0,1,2}) {
        f.prefs.lighting=lens::LightMode(mode);
        v.reset(2);v.cam={};w.light={3,0};w.fog=0;
        if (n) {
            for (int i=0;i<n;++i) {
                const int id=w.spawn(0,b::eagle+i%7,b::cell(1+i%29,1+i/29));
                check(id && !w.direct(id,b::cell(47,1+i/29)),"T07 load");
            }
        } else {
            v.cam.zoom=3; w.team.resize(4);
            for (int i=0;i<4;++i) {
                const int id=w.spawn(i,b::hq,b::cell(1+i%2*5,1+i/2*5));
                check(id && !w.order(id,b::generator,b::cell(14+i*4,2)),"T07 yard load");
            }
        }
        std::vector<double> ms;
        for (int i=0;i<144;++i) {
            const double tick=i*12.5/60;
            while (w.ticks<int(tick)) v.step();
            v.subTick=float(tick-int(tick));
            const auto start=SDL_GetTicksNS();
            f.draw(r);check(SDL_RenderPresent(r),"T07 present");
            if (i>=24) ms.push_back((SDL_GetTicksNS()-start)/1e6);
        }
        std::sort(ms.begin(),ms.end());
        check(w.safe() && (!n || w.legs),"T07 safe field");
        std::printf("T07 scene=%s mode=%d frames=120 median_ms=%.2f p95_ms=%.2f max_ms=%.2f\n",
                    n?"convoy500":"yards4",mode,ms[59],ms[113],ms.back());
    }
}
