// A single working yard must use one directed source. A plain light with
// an invented vertical direction is not a substitute for a tool attachment.
static bool singleToolArc(const wi::basin::ui::Relight::Counts& c) {
    return c.arcs==1 && c.explicitArcs+c.steered==1;
}

// Exercise the shipping loader and renderer with small numerical swatches.
// Never read artist masters or write inside the shipping asset directory.
static void materialCheck(SDL_Renderer* r,const std::filesystem::path& root,bool gpu) {
    namespace b=wi::basin;
    namespace lens=wi::basin::ui;
    namespace fs=std::filesystem;
    using Mode7=lens::LightMode;
    {
        const lens::space::Occluder source{7,true},other{9,false};
        check(source.owner==7 && !source.blocks(7,0) && !source.blocks(8,0) &&
              other.blocks(7,0) && !other.blocks(7,9),"R2 emitter identity and separate geometry");
        lens::space::Site wall;
        wall.size=4;wall.cx=20;wall.cy=50;wall.columns.resize(16);
        wall.columns[10]={5,11};
        check(wall.intersects(20.5f,50.5f,8) && !wall.intersects(20.5f,50.5f,3) &&
              !wall.intersects(20.5f,50.5f,13) && !wall.intersects(19.5f,50.5f,8) &&
              !wall.intersects(17.5f,50.5f,8),"R2 column and overhead gap");
    }
    for (auto path:{lens::SunPath::original,lens::SunPath::northUp}) {
        auto sample=[path](double phase) { return lens::daylightAt(phase,{},false,path); };
        const bool east=path==lens::SunPath::northUp;
        const auto dawn=sample(0),noon=sample(1),dusk=sample(2),night=sample(3);
        if (east) {
            auto aligned=[](lens::Sun s,float x,float y,float z) {
                return std::abs(s.x*z-s.z*x)<.0001f && std::abs(s.y*z-s.z*y)<.0001f;
            };
            check(aligned(dawn.sun,.919f,.065f,.389f) && aligned(noon.sun,-.629f,.143f,.89f) &&
                  aligned(dusk.sun,-.925f,.085f,.372f),"R3 field light axes");
        }
        check((east?dawn.sun.x>.8f:dawn.sun.x<-.8f) && noon.sun.x<-.45f && (east?dusk.sun.x<-.8f:dusk.sun.x>.8f) &&
              dawn.sun.z<.45f && noon.sun.z>.75f && dusk.sun.z<.4f &&
              dawn.sun.power>0 && dusk.sun.power>0 && night.sun.power==0 &&
              night.moon.power>0 && night.moon.x<0 && noon.moon.power==0,"R3 field light bearings");
        check(dawn.air.blue>dawn.air.red && dusk.air.blue<dusk.air.red &&
              dawn.direct[2]>dusk.direct[2] && dusk.desaturation<noon.desaturation &&
              noon.desaturation<dawn.desaturation && dawn.desaturation<night.desaturation,
              "R3 twilight hue and saturation");
        lens::RenderOptions off;
        off.toggle(lens::RenderOptions::Grade);
        const auto snow=lens::daylightAt(3,{},true);
        check(snow.air.blue-snow.air.red < .5f*(night.air.blue-night.air.red) &&
              snow.air.blue>snow.air.red && snow.moon.power==night.moon.power &&
              lens::daylightAt(2,{},true).air.blue==dusk.air.blue,"R3 snow tint");
        auto raw=lens::daylightAt(3,off);
        check(raw.terrainSky==night.terrainSky && !raw.desaturation && !raw.exposure && raw.air.darkness==night.air.darkness &&
              raw.moon.power==night.moon.power && raw.air.red<night.air.red,"R3 grade isolation");
        off.toggle(lens::RenderOptions::Sunlight);
        check(!lens::daylightAt(3,off).moon.power && !lens::daylightAt(1,off).sun.power &&
              lens::daylightAt(1,off).terrainSky==noon.terrainSky,
              "R3 key light isolation");
        for (int k=0;k<4096;++k) {
            const double phase=k/1024.;
            const auto a=sample(phase),b0=sample(phase+1./1024);
            const auto replay=sample(phase-4);
            const auto& s=a.sun;
            check(std::abs(s.x*s.x+s.y*s.y+s.z*s.z-1)<1e-5f &&
                  s.x==replay.sun.x && a.air.red==replay.air.red &&
                  a.desaturation==replay.desaturation && a.moon.power==replay.moon.power,
                  "R3 cycle or seek mismatch");
            check(std::abs(s.x-b0.sun.x)<.013f && std::abs(s.z-b0.sun.z)<.013f &&
                  std::abs(s.power-b0.sun.power)<.004f && std::abs(a.moon.power-b0.moon.power)<.001f &&
                  std::abs(a.desaturation-b0.desaturation)<.001f &&
                  std::abs(a.air.red-b0.air.red)<.4f && s.z>0,"R3 time step discontinuity");
            if (phase<=2.39 || phase>=3.6)
                check(east?s.x>=b0.sun.x-.00001f:s.x<=b0.sun.x+.00001f,"R3 solar bearing reversed");
            if (phase>=2 && phase<2.39) check(b0.sun.z<=s.z+.00001f,"R3 sunset rose again");
            if (phase>=3.6) check(b0.sun.z>=s.z-.00001f,"R3 dawn dipped");
            check(std::abs(a.terrainSky-b0.terrainSky)<.003f,"R3 terrain fill discontinuity");
            if (phase>=2.4 && phase<=3.6) check(!s.power,"R3 solar shadow after sunset");
        }
        std::printf("R3 daylight samples=4096 twilight=distinct wrap=ok isolation=ok\n");
    }
    {
        fs::create_directories(root);
        std::ofstream old(root/"front.ini");
        old<<"WI-FRONT-7 2 3 0 125 0 0";
        for (auto k:defaults) old<<" "<<k;
        old<<" 100 50 75 50 75 0\n"; old.close();
        const auto p=Front(root).prefs;
        check(p.lighting==Mode7::dynamic && p.speed==2 && p.video==3 && p.size==125 &&
              !p.alwaysBars && p.gain[5]==0,"old lighting slot migrates without losing preferences");
        fs::remove(root/"front.ini");
    }
    Front f(root); choose(f,0); choose(f,3);
    check(f.prefs.lighting==Mode7::shadows,"new profiles enable the sun caster");
    {
        using O=lens::R2;
        auto& view=*f.field;
        const auto untouched=std::make_unique<b::World>(view.world);
        const auto tape=view.tape.size();
        const auto prefs=f.prefs;
        key(f,SDLK_F8,SDL_KMOD_CTRL);
        check(f.renderPanel && !f.rate(),"R2 modal input");
        key(f,SDLK_A);
        key(f,SDLK_RIGHT);key(f,SDLK_DOWN);key(f,SDLK_RETURN);
        check(!f.review.options.on(O::Sunlight),"R2 keyboard");
        key(f,SDLK_B);
        check(f.review.options.on(O::Sunlight),"R2 reference");
        click(f,1100,340);
        check(!f.review.options.on(O::NightFill),"R2 pointer");
        click(f,300,300);key(f,SDLK_ESCAPE);
        check(!f.renderPanel && !Front(root).review.options.on(O::NightFill) &&
              *untouched==view.world && tape==view.tape.size() && prefs==f.prefs,"R2 settings isolation");
        key(f,SDLK_F8,SDL_KMOD_CTRL);key(f,SDLK_D);key(f,SDLK_ESCAPE);
        check(!f.review.options.off && !Front(root).review.options.off && Front(root).prefs==prefs,"R2 reset");
        // Read back a damaged switch file, then remove only this trial's file.
        std::ofstream(root/"render.ini",std::ios::trunc)<<"WI-RENDER-1 18446744073709551615";
        check(!Front(root).review.options.off && Front(root).prefs==prefs,"R2 reject unknown flags");
        check(fs::remove(root/"render.ini"),"R2 trial cleanup");
        f.renderTab=0;f.renderRow=0;
        std::printf("R2 panel=ok reference=ok persistence=ok commands=unchanged\n");
    }
    f.prefs.lighting=Mode7::dynamic;
    for (int i=0;i<1140;++i) {
        const lens::GeneratorClock t(i*12.5/30);
        int d=std::min(i%60,60-i%60);
        const float warning=lens::GeneratorClock::beacon(t.blink);
        const float ice=lens::GeneratorClock::entrance(t.cool);
        check((warning>0)==(d<8) && (warning==1)==(d==0) && (ice>0)==(i%38<6),"independent lamp periods");
    }
    {
        const auto bank=root/"bank";
        fs::create_directory(bank);
        std::string bytes="WI7C 2 2 2 16 1 1 16 0 0 0\nCAST -1 2 512\n";
        bytes+=std::string(512,'\0');
        bytes+="RECT 1 0 1 1\n";
        bytes+=std::string(16,'\0');
        bytes[bytes.size()-13]='\xff';
        std::ofstream(bank/"frames.wi7c",std::ios::binary).write(bytes.data(),std::streamsize(bytes.size()));
        std::ofstream(bank/"frames.idx")<<"WI7C 2\nnormal/idle-0.wi7 normal/idle-0.wi7 0 "<<bytes.size()
            <<"\nnormal/work-0-0.wi7 normal/idle-0.wi7 0 "<<bytes.size()<<"\n";
        {
            lens::Materials::Bank data;
            std::map<std::string,std::string> refs;
            lens::SurfaceFrame surface;
            check(data.load(bank,"yard/",refs) && refs.size()==1 && data.read(refs.begin()->second,surface) &&
                  surface.atlas.size()==4 && surface.atlas[0].a==255 && surface.shiftY==2 &&
                  surface.columns.size()==256,"bank offsets, crop and aliases");
            const auto window=surface.window({10,20,32,32});
            check(window.x==26 && window.y==20 && window.w==16 && window.h==16,
                  "packed subwindow retains placement");
            auto strip=bytes.substr(0,bytes.find("RECT"))+"RECT 0 1 2 1\n"+std::string(32,'\0');
            strip[strip.size()-25]='\xff';
            strip[strip.size()-17]='\xff';
            std::istringstream row(strip);
            lens::SurfaceFrame fan;
            check(fan.parse(row,strip.size(),true) && fan.atlas.size()==8,"rectangular bank frame");
            lens::space::Site mount;
            mount.start(fan,4,30,30,1);
            mount.add(fan);
            check(mount.at(mount.left+10,mount.top+10)==16 &&
                  mount.at(mount.left+10,mount.top+2)<0 && mount.at(mount.left+2,mount.top+10)<0,
                  "cropped height channel retains its canvas offset");
            lens::Materials lru;
            auto cached=std::make_shared<lens::SurfaceFrame>();
            lru.cache.push_front(cached);
            const auto single=lru.bytes=lens::Materials::cost(cached);
            cached->pairBytes=32768;
            lru.accountPair(cached,0);
            check(lru.bytes==single+32768,"account paired texture once");
            cached->pairBytes=lens::Materials::budget;
            lru.accountPair(cached,32768);
            check(!lru.bytes && lru.cache.empty(),"evict paired texture at budget");
            cached->pairBytes=0;
            lru.accountPair(cached,lens::Materials::budget);
            check(!lru.bytes,"evicted scene references are not recharged");
            auto motion=bytes;
            const auto at=motion.find("RECT");
            const lens::SurfaceFrame::Interval column{3,6,9,12};
            motion.insert(at,std::string("MOVE 1 0.6 0 -0.8\n")+
                             std::string(reinterpret_cast<const char*>(&column),sizeof(column)));
            std::istringstream moving(motion);
            lens::SurfaceFrame tool;
            check(tool.parse(moving,motion.size(),true) && tool.moving.size()==1 &&
                  tool.moving[0].low==9 && tool.nozzle[2]<-.79f,"rigid layer ranges");
            motion[motion.find("RECT")-8]=33;
            std::istringstream bad(motion);
            lens::SurfaceFrame outside;
            check(!outside.parse(bad,motion.size(),true),"reject invalid moving cell");
            lens::space::Site movingSite;
            movingSite.start(tool,3,30,30,1);
            movingSite.moving=tool.moving;
            lens::space::SunMap shadow;
            shadow.reset(0,0,32,32,lens::solarDirection(.5));shadow.project(movingSite);
            check(std::any_of(shadow.data.begin(),shadow.data.end(),[](auto p){return p.z==12;}),
                  "moving caster without visible height");
            movingSite.moving.clear();
            shadow.reset(0,0,32,32,lens::solarDirection(.5));shadow.project(movingSite);
            check(std::none_of(shadow.data.begin(),shadow.data.end(),[](auto p){return p.z>0;}),
                  "no ghost copy of removed caster");
            // The 32x32 receiver must preserve neighbouring lit and shaded
            // cells, including the fourth sample in a packed float.
            lens::space::Site receiver;
            receiver.id=5;receiver.size=64;receiver.height.assign(4096,1);
            // A repeated tap on the same strand is still a quarter cell.
            // Filling the other three quadrants must recover the full umbra.
            lens::space::SunMap strands;
            lens::space::Site pin;
            pin.id=12;pin.size=2;pin.cx=pin.cy=1;pin.height.assign(4,0);
            pin.columns.resize(4);pin.columns[0]={2,2};
            strands.reset(0,0,8,8,{0,0,1,1});
            strands.project(pin);strands.project(pin);
            check(strands.ground(0,0)==.25f && strands.data[0].z==2,"thin shadow overdraw");
            pin.columns.assign(4,{2,2});
            strands.project(pin);
            check(strands.ground(0,0)==1.f,"opaque caster thinned");
            lens::space::SunMap testMap;
            testMap.reset(0,0,32,32,{0,0,1,1});
            for (int i=0;i<1024;++i) if (i%5!=0) testMap.data[i]={6,10,1};
            lens::LightArgs detailed{};
            testMap.receive(receiver,detailed,true);
            check(detailed.team[3]==2,"fine sun receiver not enabled");
            for (int i=0;i<1024;++i)
                check(std::abs(detailed.attenuation(i%32,i/32)-(i%5?.65f:0.f))<1e-5f,"packed sun coverage");
            auto broken=bytes.substr(0,bytes.size()-1);
            std::istringstream shortFrame(broken);
            lens::SurfaceFrame invalid;
            check(!invalid.parse(shortFrame,broken.size(),true),"truncated bank frame");
            lens::space::Site caster;
            surface.columns[136]={0,14};
            caster.start(surface,4,30,30,1);
            for (auto path:{lens::SunPath::original,lens::SunPath::northUp}) for (double phase:{0.,1.,2.}) {
                lens::space::SunMap map;
                map.reset(0,0,32,32,lens::daylightAt(phase,{},false,path).sun);map.project(caster);
                int left=0,right=0;
                for (int j=0;j<1024;++j) if (map.data[j].opacity) {
                    if (j%32<15) ++left;
                    if (j%32>15) ++right;
                }
                const bool west=phase==1 || (path==lens::SunPath::northUp?phase==2:phase==0);
                check(west?right>left:left>right,"project hidden column away from the moving sun");
            }
        }
        fs::remove(bank/"frames.idx");fs::remove(bank/"frames.wi7c");fs::remove(bank);
        std::printf("T07.18 lamp_samples=1140 bank=ok caster=ok motion=ok\n");
    }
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
    // Sandbox inspection uses neither an input record nor a world tick.
    const float oldX=v.x,oldY=v.y;
    v.x=98;v.y=148;
    render();
    const auto ambient=sample({90,140,16,16});
    key(f,SDLK_F10,SDL_KMOD_SHIFT);v.until=0;render();
    check(v.soilLamp==gpu && v.biome==lens::Biome::grass &&
          (gpu?sample({90,140,16,16})>ambient:sample({90,140,16,16})==ambient),"local ground response");
    key(f,SDLK_F10,SDL_KMOD_SHIFT);
    for (int i=1;i<=5;++i) {
        key(f,SDLK_F10,SDL_KMOD_CTRL);v.until=0;render();
        check(!v.soilLamp && v.soilChannel==(gpu?i%5:0) && v.biome==lens::Biome::grass &&
              w==*before && v.tape.empty(),"material preview affected simulation");
    }
    check(sample({90,140,16,16})==ambient,"restore terrain lighting");
    v.x=oldX;v.y=oldY;
    std::printf("GROUND channels=ok lamp=ok neutral=ok gpu=%d\n",int(gpu));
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
    check(fx.surfaces()==2 && fx.gpu()==gpu && f.prefs.lighting==Mode7::dynamic &&
          Front(root).prefs.lighting==Mode7::dynamic,"both settings retain T07");
    check(day==render() && shaded!=sample(field) && w==*before,"T07 mode round trip");
    w.light={3,0}; const auto dark=render();
    check(dark<day && dark>0,"T07 night response");
    // Solid swatch interior is already shaded. The surrounding terrain
    // responds to ambient light while the opaque material is untouched.
    const auto point=v.toScreen(v.point(*w.get(gen)));
    const SDL_Rect centre{int(point.x)+10,int(point.y)+10,12,12};
    const SDL_Rect terrain{90,140,16,16};
    const auto outside=sample(terrain);
    v.art.nightMasks.clear();
    v.art.nightMasks.push_back({{},SDL_FRect{float(centre.x-2),float(centre.y-2),16,16}});
    v.lighting.paint(r,v,lens::sky(3));
    check(sample(centre)==dark && sample(terrain)<outside,"no second ambient pass on shaded surface");
    v.art.nightMasks.clear();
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
    // Synthetic packed frames exercise the actual PNG loader, independent
    // age clock, directional fallback, custom gate and the front layer.
    std::vector<fs::path> created;
    auto packed=[&](const fs::path& file,int cells,int red,int emission,const std::string& parts,int n=32,int layers=1) {
        fs::create_directories(file.parent_path());
        const auto png=assets/"fixture.png";
        std::vector<SDL_Color> pixels(4*n*n);
        for (int y=0;y<n;++y) for (int x=0;x<n;++x) {
            const int index=2*n*y+x;
            pixels[index]={Uint8(red),25,25,255};
            pixels[index+n]={128,128,255,Uint8(cells==4?230:0)};
            pixels[index+2*n*n]={255,128,0,0};
            pixels[index+2*n*n+n]={Uint8(emission),0,0,8};
        }
        auto* img=SDL_CreateSurfaceFrom(2*n,2*n,SDL_PIXELFORMAT_RGBA32,pixels.data(),8*n);
        check(img && SDL_SavePNG(img,png.string().c_str()),"T07.1 encode atlas");
        SDL_DestroySurface(img);
        std::ofstream out(file,std::ios::binary);
        out<<"WI7B "<<n<<" "<<cells<<" "<<cells<<" 64 "<<n/2<<" "<<n/2<<" 32 0 1 "<<(parts.empty()?0:layers)<<"\n"
           <<"3 0 2 60 0 1 1\n"<<parts;
        std::ifstream input(png,std::ios::binary);
        out<<input.rdbuf();
        check(bool(out),"T07.1 fixture write");
        input.close(); fs::remove(png);
        created.push_back(file);
    };
    auto putRef=[&](const fs::path& file,const char* stem) {
        std::ofstream(file,std::ios::binary)<<"WI7R "<<stem<<"\n";
        created.push_back(file);
    };
    const auto yard=assets/"relight/yard/angle-90/normal";
    packed(yard/"idle-0.wi7",4,20,0,"fans 0 1 30 2 0\nSITE 4 2\n"
           "-32 -32\n32 -32\n32 32\n-32 32\n5 0 34 1 0 0 1 1\n4 0 0 32 0 0 1 1\n");
    packed(yard/"parts/fans/frame-0-0.wi7",4,24,0,"");
    packed(yard/"parts/fans/frame-1-0.wi7",4,235,0,"");
    putRef(yard/"work-0-0.wi7","idle-0");
    const auto door=assets/"relight/barracks/angle-270/normal";
    packed(door/"idle-0.wi7",3,15,0,"lintel 1 0 60 1 0\nEXIT 2 30 -26 28 -31\n");
    packed(door/"parts/lintel/idle-0.wi7",3,200,0,"");
    // Self-contained, direction-specific R5 samples. Use the normal WI7
    // decoder and verify both the chosen frame and its rendered output.
    auto timeline=[&](const fs::path& folder,const char* description) {
        std::ofstream(folder/"assembly.txt")<<description<<"\n";
        created.push_back(folder/"assembly.txt");
    };
    packed(yard/"build-0-0.wi7",4,18,0,"");
    packed(yard/"build-1-0.wi7",4,232,0,"");
    timeline(yard,"WI-R5 2 0");
    const auto rear=assets/"relight/generator/angle-180/damaged";
    packed(rear/"idle-0.wi7",2,10,255,"");
    packed(rear/"sell-0-0.wi7",2,210,0,"");
    packed(rear/"sell-1-0.wi7",2,12,0,"");
    timeline(rear,"WI-R5 0 2");
    timeline(door,"WI-R5 4 0"); // missing poses must fall back as a set
    {
        lens::Materials clips;
        clips.scan(assets);
        auto start=clips.assembly(b::hq,1,0,false,0.f);
        auto end=clips.assembly(b::hq,1,2,false,1.f);
        check(start && end && start!=end && clips.assembly(b::hq,1,0,true,1.f)==end &&
              clips.assembly(b::hq,1,0,true,.01f)==start,"R5 reverse at the same height");
        check(!clips.assembly(b::generator,2,0,true,1.f),"ignore a damaged-only sale track");
        check(!clips.assembly(b::hrc,3,0,false,.7f) && clips.errors==1 &&
              !clips.assembly(b::hrc,3,0,false,.3f) && clips.errors==1,"R5 incomplete clip rejected once");
    }
    const auto normalRear=rear.parent_path()/"normal";
    packed(normalRear/"idle-0.wi7",2,20,0,"");
    packed(normalRear/"sell-0-0.wi7",2,100,0,"");
    packed(normalRear/"sell-1-0.wi7",2,90,0,"");
    timeline(normalRear,"WI-R5 0 2");
    {
        lens::Materials clips;
        clips.scan(assets);
        const auto salePose=clips.assembly(b::generator,2,0,true,1.f);
        check(salePose && salePose->name.ends_with("normal/sell-0-0.wi7") &&
              !clips.assembly(b::generator,2,0,false,1.f) &&
              !clips.assembly(b::generator,3,0,true,1.f),"normal sale only, same direction");
    }
    w.fog=0;w.light={1,0};w.team[0].credits=0;
    const int id=w.spawn(0,b::hq,b::cell(3,3),1);
    check(id && !w.order(id,b::generator),"T07.1 stalled order");
    auto& crane=*w.get(id);
    // A fresh view re-scans the synthetic directory after reset.
    v.art.tried=true;v.art.audio=assets/"sounds";v.showArt=true;v.subTick=0;
    f.draw(r);
    check(fx.mapped(id) && fx.counts().contacts>0 && !fx.counts().shade,"T07.3 contact without long shadows");
    const auto snapshot=std::make_unique<b::World>(w);
    key(f,SDLK_F8,SDL_KMOD_SHIFT);
    f.draw(r);
    check(fx.counts().shade>0 && w==*snapshot,"T07.3 projected heights, visual only");
    b::Actor passing{};
    passing.kind=b::guard;passing.hp=1;passing.pos=b::cell(4,4);
    int spans=0;
    const bool clipped=SDL_RenderClipEnabled(r);
    fx.unit(r,v,passing,[&]{++spans;return true;});
    check(spans>0 && fx.counts().clipped==1 && SDL_RenderClipEnabled(r)==clipped,"T07.4 partial cover restores clip");
    key(f,SDLK_F8,SDL_KMOD_SHIFT);
    w.effects.push_back({b::hq,0,crane.pos,crane.pos,0,0,b::buildUp,0,b::placed,0,1});
    f.draw(r);
    const auto dust=fx.counts().particles;
    const auto pause=sample(field);
    f.draw(r);
    check(dust>0 && dust<=512 && fx.counts().particles==dust && sample(field)==pause,"T07.5 paused placement dust");
    w.effects.pop_back();
    f.draw(r);
    check(w==*snapshot,"T07.6 rendering leaves all collision state untouched");
    std::printf("T07.3-6 contacts=%d partial=%d dust=%d neutral=ok\n",fx.counts().contacts,spans,dust);
    auto swatch=[&](b::Actor& actor,float sub) {
        v.subTick=sub;
        check(fx.object(r,v,actor,160,160),"T07.1 packed material");
        int mid=160+actor.def().w*16;
        return sample({mid-4,mid-4,8,8});
    };
    auto fan0=swatch(crane,0),fan1=swatch(crane,.5f);
    check(fan1>fan0 && !crane.work && fan0==swatch(crane,0),"fan advances while crane is frozen");
    {
        crane.transition=1;
        v.subTick=0; f.draw(r);
        check(fx.mapped(id) && fx.counts().assemblyPoses==1,"R5 placement survey uses authored surface");
        const auto low=swatch(crane,0);
        w.ticks=35; f.draw(r);
        const auto high=swatch(crane,0);
        check(high>low,"R5 two distinct poses reach the window");
        crane.hp=1;
        f.draw(r);
        check(swatch(crane,0)==high,"R5 damage cannot switch the rising clip");
        crane.transition=-1; w.ticks=10; f.draw(r);
        check(swatch(crane,0)==high,"R5 sale starts near the operating pose");
        w.ticks=40; f.draw(r);
        check(swatch(crane,0)==low,"R5 sale retracts to the base");
        crane.hp=crane.def().hp; crane.transition=0; w.ticks=0; f.draw(r);
        check(fx.counts().assemblyPoses==0 && w==*snapshot,"R5 returns to the live material");
        std::printf("R5 material=ok reverse=ok sale=normal-only damaged-track=ignored fallback=ok\n");
    }
    // Paid tick 80 selects working pose 192. A loss of income suppresses
    // the arc, but particles already airborne finish their short trajectory.
    crane.work=8000;crane.paid=b::cost(b::generator)*80/b::duration(b::generator);
    w.ticks=80;w.team[0].credits=500;
    // Mount a moving arm with both a light and a measured emitter. Exercise
    // the same survey and verdict as an installed-art review, without art.
    auto weldProbe=[&](int points,bool directed,float light) {
        const auto folder=assets/"relight/yard";
        std::string data="WI7C 2 4 4 64 1 1 32 1 0 0\n4 0 0 12 16 1 1 1 "+std::to_string(light)+"\n";
        data+="SITE 0 "+std::to_string(points)+"\n";
        for (int i=0;i<points;++i) data+="4 2 1 12 0.6 0 -0.8 1\n";
        data+=directed?"MOVE 1 0 0 -1\n":"MOVE 1 0 0 0\n";
        const lens::SurfaceFrame::Interval column{3,6,9,12};
        data.append(reinterpret_cast<const char*>(&column),sizeof(column));
        data+="RECT 0 0 1 1\n";
        data+=std::string(16,'\0');
        data[data.size()-13]='\xff';
        std::ofstream(folder/"frames.wi7c",std::ios::binary).write(data.data(),std::streamsize(data.size()));
        const auto key="angle-90/normal/idle-0.wi7";
        std::ofstream(folder/"frames.idx")<<"WI7C 1\n"<<key<<" "<<key<<" 0 "<<data.size()<<"\n";
        fx.scene.reset();
        f.draw(r);
        const auto c=fx.counts();
        check(fx.mapped(id) && !fx.rejected() && c.intervals==1,"mounted moving weld probe");
        fx.scene.reset();
        fs::remove(folder/"frames.idx");fs::remove(folder/"frames.wi7c");
        return c;
    };
    // A private overlay must not replace the entire installed library.
    {
        const auto dir=assets/"r1/relight/yard";
        fs::create_directories(dir);
        std::string data="WI7C 2 4 4 64 1 1 32 1 0 0\n4 0 0 12 16 0.3 0.7 1 1\n"
                         "SITE 0 1\n4 0 0 12 0 0 -1 1\nRECT 0 0 2 2\n";
        data+=std::string(64,'\0');
        for (int i=0;i<4;++i) {
            data[data.size()-61+i*4]='\xff';
            data[data.size()-32+4*i-6]='\xff';
            data[data.size()-15+i*4]='\xb0';
            data[data.size()-13+i*4]=4;
        }
        std::ofstream(dir/"frames.wi7c",std::ios::binary).write(data.data(),std::streamsize(data.size()));
        const auto key="normal/work-384-0.wi7";
        std::ofstream(dir/"frames.idx")<<"WI7C 1\n"<<key<<" "<<key<<" 0 "<<data.size()<<"\n";
        lens::Relight::yardStudy=lens::YardStudy::hybrid;
        fx.scene.reset();
        f.draw(r);
        check(!fx.counts().studyYards,"R1 excludes rotated yard");
        crane.facing=0;
        for (auto trial:{lens::YardStudy::realtime,lens::YardStudy::hybrid}) {
            lens::Relight::yardStudy=trial;
            f.draw(r);
            check(fx.counts().studyYards==1 && fx.counts().studyHalos==1 &&
                  singleToolArc(fx.counts()),"R1 independent lens and single arc");
            w.team[0].credits=0;f.draw(r);
            check(!fx.counts().studyHalos && !fx.counts().arcs,"R1 funding gate");
            w.team[0].credits=500;
        }
        lens::Relight::yardStudy=lens::YardStudy::disabled;
        crane.facing=1;fx.scene.reset();
        fs::remove(dir/"frames.idx");fs::remove(dir/"frames.wi7c");
        fs::remove(dir);fs::remove(assets/"r1/relight");fs::remove(assets/"r1");
        std::printf("R1 study=ok orientation=ok lens=ok funding=ok\n");
    }
    const auto measured=weldProbe(1,true,1),fallback=weldProbe(0,true,1);
    check(singleToolArc(measured) && measured.explicitArcs==1 && !measured.steered,"measured weld takes precedence");
    check(singleToolArc(fallback) && fallback.steered==1 && !fallback.explicitArcs,"legacy weld follows nozzle");
    check(!singleToolArc(weldProbe(0,false,1)),"reject undirected light");
    check(!singleToolArc(weldProbe(0,true,0)),"reject missing weld");
    check(!singleToolArc(weldProbe(2,true,1)),"reject duplicate welds");
    std::printf("T07.18 weld measured=ok legacy=ok missing=refused duplicate=refused undirected=refused\n");
    f.draw(r);
    const int hot=fx.counts().particles;
    check(hot>0 && singleToolArc(fx.counts()) && fx.counts().explicitArcs==1,"T07.5 live weld");
    w.team[0].credits=0;++w.ticks;f.draw(r);
    check(fx.counts().particles>0,"T07.5 residual sparks");
    w.ticks+=8;f.draw(r);
    check(!fx.counts().particles && !fx.counts().arcs,"T07.5 no new sparks on stall");
    w.team[0].credits=500;w.fog=1;
    std::fill(w.sight.begin(),w.sight.end(),0);
    f.draw(r);
    check(!fx.counts().particles && !fx.counts().contacts,"T07.5 hidden sources");
    w.fog=0;crane.work=0;crane.paid=0;w.team[0].credits=0;w.ticks=0;f.draw(r);
    check(!fx.counts().particles,"T07.5 rewind clears tails");
    std::printf("T07.5 weld=%d stall=ok fog=ok rewind=ok\n",hot);
    b::Actor lamp{};lamp.id=100;lamp.kind=b::generator;lamp.hp=25;lamp.facing=2;
    w.ticks=1;
    const auto on=swatch(lamp,0);
    w.ticks=4;
    check(on>swatch(lamp,0),"damaged rear entry has a separate pulse");
    lamp.facing=1;
    check(!fx.object(r,v,lamp,160,160),"do not borrow another facing");
    b::Actor entry{};entry.id=101;entry.pos=b::cell(10,10);entry.kind=b::hrc;entry.hp=250;entry.facing=3;
    unsigned under=0;
    check(fx.object(r,v,entry,160,160,false,[&]{under=sample({204,204,8,8});}) &&
          under && sample({204,204,8,8})>under,"threshold precedes foreground");
    b::Actor recruit{};
    recruit.kind=b::guard;recruit.exitFrom=entry.pos;recruit.exitFacing=entry.facing;
    recruit.pos=b::apron(b::hrc,entry.pos,entry.facing).cells[1];
    const auto start=fx.display(recruit,0,0),land=fx.display(recruit,b::walkOut,0);
    check(start.x==396 && start.y==337 && land.x==400 && land.y==304,"far threshold interpolates to its lane");
    // The three largest layers must survive one trip through the cache.
    // Disk rereads would be catastrophic even for a completely static pose.
    packed(yard/"idle-2.wi7",4,24,0,"fans 0 1 30 1 0\narm 0 0 60 1 0\n",1024,2);
    packed(yard/"parts/fans/frame-0-2.wi7",4,70,0,"",1024);
    packed(yard/"parts/arm/idle-2.wi7",4,140,0,"",1024);
    putRef(yard/"work-0-2.wi7","idle-2");
    v.cam.zoom=3;
    fx.scene.reset();
    f.draw(r);
    check(fx.mapped(id) && fx.counts().decodes==3,"T07.3 full resolution loading");
    f.draw(r);
    check(fx.mapped(id) && fx.counts().decodes==0,"T07.3 no repeated decoding at 3x");
    std::printf("T07.3 tier2=3 layers warm_decodes=%d\n",fx.counts().decodes);
    // Sandbox damage must carry the placed facing through to the wreck,
    // just as combat does. Otherwise every ruined building turns to zero.
    v.tab=3;v.choose(lens::damage);
    const int site=crane.pos;
    crane.hp=51;
    check(w.sell(id),"sandbox sale starts");
    v.rules=b::Rules::structures;
    v.apply(site);
    check(crane.hp==51,"legacy damage brush ignores seller");
    v.rules=b::currentRules;
    v.apply(site);
    check(crane.hp==1 && crane.selling() && !crane.damagedAppearance(),"damage brush reaches seller");
    v.apply(site);v.clearTool();v.tab=0;
    check(!w.at(site) && !w.effects.empty() && w.effects.back().damage==b::destroyed &&
          w.effects.back().facing==1,"sandbox wreck orientation");
    for (const auto& path:created) fs::remove(path);
    for (const auto& folder:{yard/"parts/fans",yard/"parts/arm",door/"parts/lintel",rear,normalRear})
        for (auto dir=folder;dir!=assets/"relight" && fs::is_empty(dir);dir=dir.parent_path()) fs::remove(dir);
    std::printf("T07.1 WI7B packed=ok WI7R=ok mechanical=ok foreground=ok rear=ok\n");
    // Only the four known fixture files remain.
    for (const char* name:{"generator","yard","barracks","warfactory"}) {
        const auto folder=assets/"relight"/name;
        fs::remove(folder/"normal"/"idle-0.wi7");
        fs::remove(folder/"normal");fs::remove(folder);
    }
    fs::remove(assets/"relight");fs::remove(assets);
    std::printf("T07 swatches driver=%s dxil=%d accepted=2 rejected=2 day=%u night=%u\n",SDL_GetRendererName(r),int(gpu),day,dark);
}

// Exercise the same menu, placement, money, production and recording paths
// as a new match. No free placements, edits to the map or injected credits.
// This is a continuous one-frame-per-tick run, not a 60 Hz frame benchmark.
static void reviewBattle(SDL_Renderer* r,const std::filesystem::path& root,int map,int ticks,std::unique_ptr<FieldResources>& prepared) {
    namespace b=wi::basin;
    Front game(root);
    game.prepared=std::move(prepared);
    game.fit(r); game.fixedSeed=7;
    choose(game,0); choose(game,0); choose(game,1+map); choose(game,0);
    check(game.page==Page::field && game.field && game.field->match.setup.map==map,"review lobby");
    auto& v=*game.field;
    auto& w=v.world;
    const auto activeCount=[&] {
        return int(std::count_if(w.all.begin(),w.all.end(),[](const auto& a){return a.alive();}));
    };
    check(!v.match.free() && activeCount()==w.sides(),"review single bases");
    for (int side=0;side<w.sides();++side) check(w.first(side,b::hq)!=0,"missing starting base");
    const auto tab=[&](int i) {click(game,1100.f+86*i,103);};
    const auto item=[&](int i) {click(game,1135.f+172*(i%2),158.f+58*(i/2));};
    const int home=w.get(w.first(0,b::hq))->pos;
    const auto place=[&](int kind,int slot) {
        const int facing=b::rotatable(kind)?0:-1;
        int best=-1,score=100000;
        for (int p=0;p<b::tiles;++p) {
            const int dx=b::col(p)-b::col(home),dy=b::row(p)-b::row(home);
            const int d=dx*dx+dy*dy;
            if (d>144 || d>=score || !w.near(0,p,kind,facing) || !w.fits(kind,p,0,facing)) continue;
            const auto point=v.toScreen({v.px(p)+16.f,v.py(p)+16.f});
            if (v.locate(point.x,point.y)==p) {best=p;score=d;}
        }
        if (best<0) return;
        tab(0);item(slot);
        const auto point=v.toScreen({v.px(best)+16.f,v.py(best)+16.f});
        check(v.tool==kind,"battle select plan");
        click(game,point.x,point.y);
        check(w.at(best) && !w.finished(0),"battle place");
    };
    // Keep the camera on the natural route to the processor and exits.
    const int kinds[]{b::generator,b::processor,b::hrc,b::vts,b::generator};
    const int slots[]{0,1,2,3,0};
    int longest=0,blocked=0,observed=0,peak=0,frames=0,orders=0,skirmishes=0;
    std::vector<double> framesMs;
    key(game,SDLK_SPACE);
    const auto began=SDL_GetTicksNS();
    while (w.ticks<ticks && !w.result) {
        const int now=w.ticks;
        if (now%10==0) {
            const int i=w.team[0].builtCount;
            if (i<int(std::size(kinds)) && w.first(0,b::hq)) {
                if (w.finished(0)) place(kinds[i],slots[i]);
                else if (!w.building(0) && !w.requirement(0,kinds[i])) {tab(0);item(slots[i]);}
            }
            if (i>=4 && now%100==0 && w.team[0].credits>600 && orders<60) {
                const bool car=orders%3==1 && w.first(0,b::vts);
                if (const auto* factory=w.get(w.first(0,car?b::vts:b::hrc));factory && factory->n<2) {
                    tab(1);item(car?3:0);++orders;
                }
            }
        }
        const auto start=SDL_GetTicksNS();
        game.tick(24);
        check(w.ticks==now+1,"battle clock");
        game.draw(r);
        check(b::ui::YardSample::present(r) && !v.lighting7.rejected(),"battle present");
        framesMs.push_back((SDL_GetTicksNS()-start)/1e6);
        ++frames;
        peak=std::max(peak,activeCount());
        for (const auto& a:w.all) if (a.alive()) {
            if (a.exitFrom>=0) ++observed;
            if (a.exitBlocked()) ++blocked;
            if (b::portable(a.kind)) longest=std::max(longest,a.wait);
        }
        if (!w.effects.empty()) ++skirmishes;
        if (w.ticks==750 || w.ticks%3000==0) {
            check(w.safe() && game.save(0),"battle snapshot");
            Front restore(root);
            check(restore.load(0,false) && restore.field->match==v.match,"battle restore");
            std::printf("BATTLE CHECK map=%d tick=%d buildings=%d trained=%d delivered=%d actors=%d\n",
                map,w.ticks,w.team[0].builtCount,w.team[0].trained,w.team[0].delivered,activeCount());
        }
    }
    const auto elapsed=SDL_GetTicksNS()-began;
    check(w.safe() && frames==w.ticks && frames>=750 && v.beginReplay(),"battle end");
    for (int at:{w.ticks-1,w.ticks/3}) {
        v.jumpTo(at);
        while (v.seekGoal>=0) v.pumpSeek();
        check(v.playback && v.playback->world.ticks==at,"battle rewind");
    }
    while (v.playback) v.replayTick();
    check(v.replayOk,"battle replay mismatch");
    const auto peakFrame=std::max_element(framesMs.begin(),framesMs.end());
    std::printf("BATTLE COLD map=%d first=%.3f slowestTick=%d over33=%d\n",map,framesMs.front(),
        int(peakFrame-framesMs.begin())+1,int(std::count_if(framesMs.begin(),framesMs.end(),[](double ms){return ms>100./3;})));
    std::sort(framesMs.begin(),framesMs.end());
    const auto& team=w.team[0];
    std::printf("BATTLE RUN map=%d frames=%d seconds=%.3f result=%d built=%d trained=%d delivered=%d kills=%d lost=%d peak=%d exitTicks=%d blockedTicks=%d wait=%d fxFrames=%d p95=%.3f p99=%.3f max=%.3f replay=ok\n",
        map,frames,elapsed/1e9,w.result,team.builtCount,team.trained,team.delivered,team.kills,team.lost,peak,observed,blocked,longest,skirmishes,
        framesMs[(frames*95-1)/100],framesMs[(frames*99-1)/100],framesMs.back());
    check(team.builtCount>=3 && team.delivered>0 && team.trained>0 && observed>0,"battle economy or dispatch");
    game.leave();
    prepared=std::move(game.prepared);
}

// The real Sandbox and production queues, with a separate output folder
// per run. Capture and timing are intentionally disjoint.
void reviewStations(SDL_Renderer* r,bool gpu,std::unique_ptr<FieldResources> prepared) {
    namespace b=wi::basin;
    namespace lens=wi::basin::ui;
    const auto dir=std::filesystem::path("Stations-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(dir),"station folder");
    SDL_SetRenderVSync(r,0);
    if (SDL_getenv("WI_R5_LABELS")) {
        Front panel(dir);
        panel.window=SDL_GetRenderWindow(r);
        check(panel.window!=nullptr,"FOUR title window");
        const std::string first=SDL_GetWindowTitle(panel.window);
        check(first==lens::YardSample::windowTitle() && first.find("R5   ")!=std::string::npos &&
              first.find(lens::Relight::stationVersions)!=std::string::npos,"startup station title");
        panel.openPanel();
        SDL_Event enter{};enter.type=SDL_EVENT_KEY_DOWN;enter.key.key=SDLK_RETURN;
        for (const char* expected:{"R1-C Hybrid","R1-B Hybrid","R1-B Realtime","T07 R5","R5   "}) {
            panel.panelEvent(enter);
            const std::string caption=SDL_GetWindowTitle(panel.window);
            check(caption.find(expected)!=std::string::npos && caption==lens::YardSample::windowTitle(),
                  "building source title");
            std::printf("SITE TITLE %s\n",caption.c_str());
        }
        check(lens::Relight::specialists && SDL_GetWindowTitle(panel.window)==first,"FOUR title roundtrip");
    }
    if (SDL_getenv("WI_R5_BAKE")) {
        lens::YardSample::bakeProjections("poses");
        return;
    }
    if (const auto* request=SDL_getenv("WI_R5_BATTLE")) {
        for (int map=0;map<b::fields;++map) {
            const auto folder=dir/("battle-"+std::to_string(map));
            check(std::filesystem::create_directory(folder),"battle folder");
            reviewBattle(r,folder,map,std::clamp(SDL_atoi(request),3000,90000),prepared);
        }
        return;
    }
    Front f(dir);f.prepared=std::move(prepared);choose(f,0);choose(f,3);
    auto& v=*f.field;auto& w=v.world;auto& lighting=v.lighting7;
    v.art.load(r);v.reset(2);v.x=1050;v.y=99;w.fog=0;
    const auto camera=[&](int x,int y,float zoom) {
        v.cam.zoom=zoom;v.center(b::cell(x,y));
    };
    const auto four=[&] {camera(14,8,1.5f);};
    four();
    w.light={3,0};w.team[0].credits=20000;
    const int yard=w.spawn(0,b::hq,b::cell(10,4),0);
    const int power=w.spawn(0,b::generator,b::cell(16,5),0);
    const int bar=w.spawn(0,b::hrc,b::cell(10,9),0);
    const int works=w.spawn(0,b::vts,b::cell(15,9),0);
    check(yard && power && bar && works,"station footprint");
    const auto reset=std::make_unique<b::World>(w);
    auto restore=[&] {w=*reset;v.subTick=0;four();};
    auto snapshot=[&](const std::string& key) {
        const auto before=std::make_unique<b::World>(w);
        const auto tape=v.tape.size();
        v.until=0;
        if (key=="night") {
            const auto a=SDL_GetTicksNS();
            f.draw(r);
            const auto b0=SDL_GetTicksNS();
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
            const auto c0=SDL_GetTicksNS();
            check(image && image->w==1440 && SDL_SavePNG(image.get(),(dir/"night.png").string().c_str()),"first frame");
            const auto d0=SDL_GetTicksNS();
            check(wi::basin::ui::YardSample::present(r),"first present");
            const auto stats=lighting.counts();
            std::printf("COLD draw=%.3f readback=%.3f png=%.3f present=%.3f decode=%.3f upload=%.3f pose=%.3f cast=%.3f\n",
                (b0-a)/1e6,(c0-b0)/1e6,(d0-c0)/1e6,(SDL_GetTicksNS()-d0)/1e6,
                stats.decodeNS/1e6,stats.uploadNS/1e6,stats.poseNS/1e6,stats.castNS/1e6);
        } else frame(f,r,(dir/(key+".png")).string().c_str());
        const auto c=lighting.counts();
        std::printf("SITE %s y=%d g=%d b=%d w=%d rotor=%d warning=%.4f pilot=%.4f door=%d reader=%.4f room=%.3f gate=%d fan=%d sill=%.3f coldA=%.3f coldB=%.3f exhaust=%d clips=%d rejected=%d\n",
            key.c_str(),c.studyYards,c.station[0],c.station[1],c.station[2],c.turbine,c.warning,c.pilot,c.infantryDoor,
            c.reader,c.room,c.vehicleDoor,c.factoryFan,c.sill,c.headerA,c.headerB,c.exhaust,c.clipped,lighting.rejected());
        check(w==*before && tape==v.tape.size() && lighting.gpu()==gpu && !lighting.rejected(),"station state drift");
        return c;
    };
    auto shown=[](const auto& c) {
        return c.studyYards==1 && c.station[0]==1 && c.station[1]==1 && c.station[2]==1;
    };
    auto demand=[&] {
        for (int j=0;j<3;++j)
            check(w.spawn(0,b::hrc,b::cell(40+j*5,36),0)!=0,"extra demand");
        check(w.grid(0).brownout(),"test shortage");
    };
    const auto cold=SDL_GetTicksNS();
    const auto idle=snapshot("night");
    std::printf("FIRST sites_draw_and_capture=%.3f\n",(SDL_GetTicksNS()-cold)/1e6);
    check(shown(idle) && idle.warning>.99f && idle.reader>0 && !idle.room && !idle.sill,"night sample missing");
    if (lens::YardSample::expanded() && SDL_getenv("WI_R3_SWEEP")) {
        // Rendered twice from the same locked package: incremental path and
        // full uploads with every visibility ray re-traced. Frame names and
        // time samples deliberately do not depend on wall time or adapter.
        const bool direct=SDL_getenv("WI_R3_REFERENCE_CAST")!=nullptr;
        const auto repeat=snapshot("night-repeat");
        check(repeat.pools==idle.pools && repeat.blocked==idle.blocked &&
              (direct?!repeat.reusedRays:repeat.reusedRays>0),"ground ray reuse");
        w.fog=1;
        std::fill(w.sight.begin(),w.sight.end(),~0u);
        w.sight[b::cell(4,4)]=0;
        const auto edge=snapshot("fog-change");
        check(shown(edge) && !edge.reusedRays,"fog did not invalidate ground visibility");
        restore();
        check(!snapshot("fog-clear").reusedRays,"revealed ray was stale");
        auto& wall=*w.get(power);
        wall.facing=1;
        snapshot("turned");
        wall.hp=wall.def().hp/3;
        snapshot("damaged");
        restore();
        check(!w.order(yard,b::generator) && !w.order(bar,b::guard) && !w.order(works,b::eagle),"motion orders");
        int active=0,blends=0,seen=0,grouped=0;
        // Both welding segments, full-size and blended tiers, and a moving
        // camera. Leave the four sites in the view throughout the sweep.
        for (int i=0;i<180;++i) {
            const double time=(330+i)*12.5/60.;
            while (w.ticks<int(time)) v.step();
            v.subTick=float(time-w.ticks);
            const float u=1.f-std::abs(i-90)/90.f;
            camera(14,8,1.03f+1.48f*u);
            v.cam.x+=6.f*std::sin(i*.047f);
            v.cam.y+=4.f*std::cos(i*.047f);
            if (i==60) v.biome=lens::Biome::snow;
            if (i==120) v.biome=lens::Biome::grass;
            const auto row=snapshot("sweep-"+std::to_string(1000+i));
            check(shown(row) && row.arcs<=1,"sweep layer or duplicate arc");
            active+=row.arcs>0;
            blends+=row.blends>0;
            seen+=row.reusedRays>0;
            grouped+=row.grouped>1;
        }
        check(active && blends && (direct?!seen:seen>0),"incomplete motion coverage");
        if (SDL_getenv("WI_R3_EXPECT_GROUPS")) check(grouped>0,"no shared upload during sweep");
        std::printf("UPLOAD multi=%d\n",grouped);
        std::printf("SWEEP frames=180 arc=%d blend=%d reused=%d direct=%d\n",active,blends,seen,int(direct));
        return;
    }
    if (const auto* request=SDL_getenv("WI_R2_TRAFFIC")) {
        // Keep the real producers, renderers, routing and orders in one world.
        // Initial placements fit the 100% viewport, then march through both
        // sides of the base. No snapshot or file I/O inside timed calls.
        const bool soak=SDL_getenv("WI_R3_LONG")!=nullptr;
        const int frames=soak?1201:std::clamp(SDL_atoi(request),144,36000);
        for (int zoom:{100,150}) {
            if (soak && zoom!=100) continue;
            restore();
            v.cam={0,0,zoom/100.f};
            std::vector<int> cars;
            for (int j=0;j<21 && cars.size()<500;++j) for (int i=0;i<31 && cars.size()<500;++i) {
                if ((i+3*j)%7==0 || (i>=9 && i<=20 && j>=3 && j<=14)) continue;
                if (int id=w.spawn(0,b::eagle+int(cars.size()%5),b::cell(i,j))) cars.push_back(id);
            }
            // Fill the remaining open cells while keeping all exit pads clear.
            for (int j=0;j<21 && cars.size()<500;++j) for (int i=0;i<31 && cars.size()<500;++i) {
                if (i>=9 && i<=20 && j>=3 && j<=14) continue;
                if (int id=w.spawn(0,b::eagle+int(cars.size()%5),b::cell(i,j))) cars.push_back(id);
            }
            check(cars.size()==500 && !w.order(yard,b::generator) && !w.order(bar,b::guard) &&
                  !w.order(works,b::eagle),"R2 joint production");
            const auto send=[&](bool east) {
                for (int id:cars) {
                    const auto* car=w.get(id);
                    check(car && !w.direct(id,b::cell(east?31:0,b::row(car->pos))),"R2 joint order");
                }
            };
            send(true);
            std::vector<double> ms,simulation;
            const bool samples=SDL_getenv("WI_R3_PROFILE")!=nullptr;
            int visiblePeak=0;
            for (int n=0;n<frames;++n) {
                // Advance every game tick. Sample one rendering every six
                // simulated seconds, never report it as a real-time FPS test.
                const double tick=soak?n*75.:n*12.5/60;
                const auto start=SDL_GetTicksNS();
                while (w.ticks<int(tick)) {
                    v.step();
                    if (w.ticks%125==0) send((w.ticks/125)%2==0);
                }
                v.subTick=float(tick-w.ticks);
                const auto before=SDL_GetTicksNS();
                f.draw(r);
                const auto drawn=SDL_GetTicksNS();
                check(wi::basin::ui::YardSample::present(r),"R2 joint present");
                const auto end=SDL_GetTicksNS();
                const auto counts=lighting.counts();
                check(shown(counts) && !lighting.rejected(),"R2 joint fallback");
                if (n%60==0) {
                    int visible=0;
                    const auto lo=v.toMap(lens::ox,lens::oy),hi=v.toMap(lens::ox+v.mapW(),lens::oy+v.mapH());
                    for (int id:cars) {
                        const auto p=v.point(*w.get(id));
                        if (p.x>=lo.x && p.y>=lo.y && p.x<hi.x && p.y<hi.y) ++visible;
                    }
                    visiblePeak=std::max(visiblePeak,visible);
                    if (n%600==0) std::printf("DENSE zoom=%d frame=%d visible=%d legs=%d cache=%llu\n",
                        zoom,n,visible,int(w.legs),static_cast<unsigned long long>(counts.stampBytes));
                }
                if (soak) {
                    if (n%60==0) {
                        check(w.safe(),"unsafe sustained traffic");
                        std::printf("SOAK ticks=%d legs=%d cache=%llu\n",w.ticks,int(w.legs),
                            static_cast<unsigned long long>(counts.stampBytes));
                    }
                    continue;
                }
                if (n<24) continue;
                ms.push_back((end-before)/1e6);
                simulation.push_back((end-start)/1e6);
                if (samples) std::printf("JOINT_FRAME zoom=%d frame=%d sim=%.3f draw=%.3f present=%.3f pose=%.3f cast=%.3f upload=%.3f refresh=%.3f warm=%d\n",
                    zoom,n,(before-start)/1e6,(drawn-before)/1e6,(end-drawn)/1e6,counts.poseNS/1e6,counts.castNS/1e6,
                    counts.uploadNS/1e6,counts.updateNS/1e6,counts.reusedRays);
                if (ms.back()>16.67) std::printf("HITCH zoom=%d frame=%d draw=%.3f present=%.3f pose=%.3f cast=%.3f\n",
                    zoom,n,(drawn-before)/1e6,(end-drawn)/1e6,counts.poseNS/1e6,counts.castNS/1e6);
            }
            check(w.safe() && w.legs>0 && visiblePeak>0,"R2 joint traffic");
            if (soak) {
                check(w.ticks==90000,"short sustained run");
                std::printf("SOAK complete minutes=120 cars=500 ticks=%d\n",w.ticks);
                continue;
            }
            std::sort(ms.begin(),ms.end());std::sort(simulation.begin(),simulation.end());
            const auto p95=(95*ms.size()+99)/100-1,p99=(99*ms.size()+99)/100-1;
            std::printf("JOINT zoom=%d cars=500 visible=%d frames=%d ticks=%d legs=%d p95=%.3f p99=%.3f max=%.3f over33=%d all95=%.3f all99=%.3f allmax=%.3f\n",
                zoom,visiblePeak,int(ms.size()),w.ticks,int(w.legs),ms[p95],ms[p99],ms.back(),
                int(std::count_if(ms.begin(),ms.end(),[](double t){return t>33.3;})),simulation[p95],simulation[p99],simulation.back());
            frame(f,r,(dir/("joint-"+std::to_string(zoom)+".png")).string().c_str());
        }
        return;
    }
    if (SDL_getenv("WI_R2_REVIEW")) {
        using O=lens::R2;
        std::filesystem::create_directory(dir/"R2");
        auto render=[&](std::string name) {
            auto c=snapshot("R2/"+name);
            check(shown(c),"R2 must keep all four sites");
            std::printf("RECEIVERS %s pools=%d blocked=%d units=%d neighbors=%d plants=%d lit=%d shade=%d\n",
                name.c_str(),c.pools,c.blocked,c.litUnits,c.neighbors,c.plants,c.litPlants,c.shade);
            return c;
        };
        for (auto biome:lens::biomes) {
            v.biome=biome;
            const auto tag=std::string(lens::terrainName(biome))+"-";
            for (int d=0;d<4;++d) {
                w.light={d,0};render(tag+std::to_string(d));
            }
            f.review.options.toggle(O::Sunlight);render(tag+"moon-off");f.review.options={};
            f.review.options.toggle(O::Grade);render(tag+"grade-off");f.review.options={};
            f.review.options.toggle(O::GroundLight);
            check(!render(tag+"dry").pools,"R2 pool isolation");
            f.review.options.toggle(O::GroundLight);
            w.light={1,0};f.review.options.toggle(O::Landscape);
            render(tag+"prior");f.review.options={};
        }
        restore();v.biome=lens::Biome::grass;
        const auto placed=render("placement-clear");
        const auto oldX=v.x,oldY=v.y;
        v.x=720;v.y=350;
        for (int k:{b::hq,b::generator,b::hrc,b::vts}) {
            v.tool=k;v.rotation=0;
            const auto ghost=render("placement-"+std::to_string(k));
            check(ghost.previewKind==k && ghost.casters==placed.casters && ghost.pools==placed.pools &&
                  ghost.studyYards==placed.studyYards && ghost.arcs==placed.arcs &&
                  ghost.station[0]==placed.station[0] && ghost.station[1]==placed.station[1] &&
                  ghost.station[2]==placed.station[2],"R3 ghost missing or affected real sites");
            for (int direction:{1,2,3,0}) {
                v.rotation=direction;
                const auto tag=direction==1?std::string("placement-turn-"):
                    "placement-turn"+std::to_string(direction)+"-";
                const auto turned=render(tag+std::to_string(k));
                const bool supported=!direction || lens::YardSample::expanded();
                check(supported?turned.previewKind==k && turned.previewFacing==direction:
                      turned.previewKind<0,"R3 wrong facing ghost");
                check(turned.casters==placed.casters && turned.pools==placed.pools &&
                      turned.studyYards==placed.studyYards && turned.arcs==placed.arcs,
                      "turned ghost changed scene");
            }
        }
        v.rotation=0;v.tool=-1;v.x=oldX;v.y=oldY;
        check(render("placement-restored").previewKind<0,"R3 ghost persisted after cancel");
        std::printf("R3 placement four sites=ok rotation=guarded cancel=ok\n");
        key(f,SDLK_F8,SDL_KMOD_CTRL);
        for (int i=0;i<6;++i) {
            render("panel-"+std::to_string(i));key(f,SDLK_RIGHT);
        }
        key(f,SDLK_ESCAPE);
        f.review.options.guides=true;render("guides");f.review.options={};
        check(!w.order(bar,b::guard) && !w.order(works,b::eagle),"R2 active lanes");
        for (int i=0;i<9;++i) w.step();
        // Mobiles have no construction facing. Assert placement and actual
        // contribution, not just a successful frame with an empty lane.
        const int foot=w.spawn(0,b::guard,b::cell(16,7));
        const int truck=w.spawn(0,b::eagle,b::cell(11,12));
        check(foot && truck,"R2 receiver actors");
        for (int i=8;i<=20;i+=2) {
            w.spawn(0,b::guard,b::cell(i,8));
            w.spawn(0,b::eagle,b::cell(i,14));
        }
        auto active=render("full");
        check(active.pools && active.blocked && active.litUnits && active.litPlants,"R2 lit scene");
        for (const auto [flag,name]:std::initializer_list<std::pair<O::Item,const char*>>{
            {O::GroundLight,"ground"},{O::Units,"units"},{O::Neighbours,"neighbor"},{O::Plants,"plant"},
            {O::Bloom,"bloom"},{O::Emission,"cores"},{O::Local,"local"},
            {O::Lights,"sources"},{O::Grade,"grade"},{O::Normals,"normal"},{O::AO,"ao"},
            {O::Sky,"sky"},{O::Specular,"specular"},{O::Roughness,"roughness"},{O::Contact,"contact"}}) {
            f.review.options.toggle(flag);render(std::string("no-")+name);f.review.options={};
        }
        render("repeat");
        // Counts alone cannot detect the software backend clamping gains
        // above one. Compare a fixed crop containing the two actual units.
        auto unitPixels=[&]() {
            f.draw(r);
            const SDL_Rect crop{340,365,340,325};
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(
                SDL_RenderReadPixels(r,&crop),SDL_DestroySurface);
            check(image && image->w==crop.w && image->h==crop.h,"R2 receiver crop");
            std::vector<Uint8> pixels;
            for (int j=0;j<image->h;++j) {
                const auto* start=static_cast<const Uint8*>(image->pixels)+image->pitch*j;
                pixels.insert(pixels.end(),start,start+image->w*SDL_BYTESPERPIXEL(image->format));
            }
            check(wi::basin::ui::YardSample::present(r),"R2 receiver present");
            return pixels;
        };
        const auto reference=unitPixels();
        f.review.options.toggle(O::Units);
        check(unitPixels()!=reference,"unit light lost in final output");
        f.review.options={};
        check(unitPixels()==reference,"unit light failed to restore");
        std::printf("R2 receiver pixel roundtrip=ok gpu=%d\n",int(gpu));
        restore();
        check(render("lens").warning>.99f,"R2 beacon peak");
        f.review.options.toggle(O::Lens);render("no-lens");f.review.options={};
        // Put a receiving wall immediately south of the generator, clear
        // of the barracks' protected side lane.
        check(w.spawn(0,b::generator,b::cell(16,7),0)!=0,"R2 second generator");
        {
            auto lit=snapshot("R2/adjacent");
            f.review.options.toggle(O::Neighbours);
            auto off=snapshot("R2/adjacent-off");
            check(lit.neighbors && !off.neighbors && lit.station[0]==2 && !lighting.rejected(),"neighbor isolation");
            std::printf("R2 adjacent=%d blocked=%d\n",lit.neighbors,lit.blocked);
            f.review.options={};
        }
        for (auto biome:lens::biomes) {
            restore();v.biome=biome;
            for (int i=0;i<=32;++i) {
                w.light={0,1,0};w.ticks=i*750/32;
                render("clock-"+std::to_string(int(biome))+"-"+std::to_string(i));
            }
        }
        v.biome=lens::Biome::grass;restore();
        w.fog=1;std::fill(w.sight.begin(),w.sight.end(),0);
        const auto hidden=snapshot("R2/hidden");
        check(!hidden.pools && !hidden.litUnits && !hidden.litPlants,"R2 hidden receivers");
        f.review.options.toggle(O::Lights);snapshot("R2/hidden-off");f.review.options={};
        restore();
    }
    // Exercise adjacent samples as well as the handoff. Keep PNG readback
    // outside the timers. The starting yard never goes through BUILD.
    if (SDL_getenv("WI_R5_SEQUENCE") && lens::YardSample::expanded() &&
        std::string_view(lens::Relight::yardVersion)=="T10") {
        for (int mode=0;mode<3;++mode) {
            restore();
            const std::string name=mode==0?"single":mode==1?"build":"sell";
            w.light={mode==2?2:1,0};
            const int moving=mode==0?1:mode==1?3:4;
            for (int id:{yard,power,bar,works}) {
                if (mode==2) check(w.sell(id),"start simultaneous sales");
                else if (id==power || (mode==1 && id!=yard)) w.get(id)->transition=w.ticks+1;
            }
            std::vector<double> elapsed;
            int groupedFrames=0;
            // Opt-in readback for comparisons, never used for timing.
            const bool readback=SDL_getenv("WI_R5_PIXELS")!=nullptr;
            for (int n=0;n<=240;++n) {
                const int step=n*50/240;
                while (w.ticks<step) w.step();
                v.subTick=float(n*50%240)/240.f;
                const auto begin=SDL_GetTicksNS();
                f.draw(r);
                if (readback) {
                    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> pixels(
                        SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
                    check(pixels && pixels->w==1440 && pixels->h==900,"assembly readback");
                    Uint32 signature=0;
                    for (int row=0;row<pixels->h;++row)
                        signature=SDL_crc32(signature,static_cast<const Uint8*>(pixels->pixels)+row*pixels->pitch,
                                            pixels->w*SDL_BYTESPERPIXEL(pixels->format));
                    std::printf("R5 PIXEL %s %d %08x\n",name.c_str(),n,unsigned(signature));
                }
                check(lens::YardSample::present(r) && !lighting.rejected(),"continuous assembly present");
                const double ms=(SDL_GetTicksNS()-begin)/1e6;
                const auto c=lighting.counts();
                if (n<240 && c.grouped>=moving) ++groupedFrames;
                check(c.assemblyPoses==(n<240?moving:0),"continuous assembly handoff");
                if (n<240) {
                    elapsed.push_back(ms);
                    if (mode==2) check(!c.warning && !c.reader && !c.jamb && !c.beacon &&
                        !c.arcs && !c.vents && !c.exhaust && !c.pools,"active circuit during sale");
                }
                if (n==0 || n==48 || n==120 || n==192 || n==239 || n==240)
                    snapshot("sequence-"+name+"-"+std::to_string(n));
            }
            const auto grid=w.grid(0);
            check(grid.power==(mode==2?0:40) && grid.load==(mode==2?0:20),"assembly endpoint power");
            std::printf("R5 UPLOAD mode=%s grouped=%d\n",name.c_str(),groupedFrames);
            if (mode==2 && SDL_getenv("WI_R3_EXPECT_GROUPS")) check(groupedFrames>0,"no shared assembly upload");
            if (readback) continue;
            const double initialFrame=elapsed.front();
            std::sort(elapsed.begin(),elapsed.end());
            std::printf("R5 SEQUENCE mode=%s sites=%d frames=240 first=%.3f p95=%.3f p99=%.3f max=%.3f over33=%d\n",
                name.c_str(),moving,initialFrame,elapsed[227],elapsed[237],elapsed.back(),
                int(std::count_if(elapsed.begin(),elapsed.end(),[](double ms){return ms>100./3;})));
        }
        restore();
        return;
    }
    for (int phase=0;phase<4;++phase) {
        w.light={phase,0};
        const auto c=snapshot("period-"+std::to_string(phase));
        check(shown(c) && (phase!=1 || !c.warning),"day beacon");
    }
    for (int site=0;site<3;++site) {
        restore();
        auto* a=w.get(site==0?power:site==1?bar:works);
        a->facing=1;
        const auto side=snapshot("rotated-"+std::to_string(site));
        check(side.viewMask[site+1]==(lens::YardSample::expanded()?2:0),"wrong direction reused");
        a->facing=0;a->hp=a->def().hp/3;
        const auto hit=snapshot("damaged-"+std::to_string(site));
        check(hit.viewMask[site+1]==(lens::YardSample::expanded()?16:0),"intact reused for damage");
    }
    restore();
    if (lens::YardSample::expanded()) {
        // HQ deploys separately. Exercise the three buildable sites, then
        // sell all four while damaged. Compare actual material indices.
        for (int facing=0;facing<4;++facing) {
            restore();
            const auto suffix="-"+std::to_string(facing);
            for (int id:{yard,power,bar,works}) {
                auto& actor=*w.get(id);
                actor.facing=facing;
                actor.hp=actor.def().hp/3;
                if (id!=yard) actor.transition=1;
            }
            const bool articulated=std::string_view(lens::Relight::yardVersion)=="T10";
            for (int i=0;i<b::buildUp-1;++i) {
                w.step();
                if (articulated && (i==9 || i==24 || i==39)) {
                    const auto sample=snapshot("t10-build-"+std::to_string(i+1)+suffix);
                    check(sample.assemblyPoses==3,"three buildable sites must use structural tracks");
                }
            }
            const auto rising=snapshot("r5-rise"+suffix);
            if (articulated) check(!w.grid(0).load && !w.grid(0).power,"sites connected early");
            for (int i=0;i<4;++i)
                check(rising.viewMask[i]==(1<<(facing+(i?0:4))),"rising site borrowed damage material");
            w.step();
            const auto builtView=snapshot("r5-complete"+suffix);
            if (articulated) check(w.grid(0).load==20 && w.grid(0).power==40,"commissioning grid");
            for (int mask:builtView.viewMask) check(mask==(1<<(4+facing)),"completion did not read HP");
            for (int id:{yard,power,bar,works}) check(w.sell(id),"damaged sale command");
            w.step();
            const auto saleView=snapshot("r5-sale"+suffix);
            for (int mask:saleView.viewMask) check(mask==(1<<facing),"sale borrowed damage material");
            if (articulated) {
                check(!w.grid(0).load && !w.grid(0).power,"sale still on grid");
                check(saleView.assemblyPoses==4,"all four sales must use structural tracks");
                for (int i=2;i<=40;++i) {
                    w.step();
                    if (i==10 || i==25 || i==40) {
                        const auto snap=snapshot("t10-sale-"+std::to_string(i)+suffix);
                        check(snap.assemblyPoses==4 && !snap.arcs && !snap.vents && !snap.exhaust &&
                              !snap.warning && !snap.reader && !snap.beacon && !snap.jamb && !snap.pools,
                              "isolated sellers cannot run machinery");
                    }
                }
            }
            check(!saleView.liveSparks && !saleView.damageTails,"damage sources persisted into sale");
            for (int id:{yard,power,bar,works}) {
                auto& actor=*w.get(id);
                actor.hp=1;
                w.effects.push_back({b::cyclops,1,actor.pos,actor.pos,w.ticks,w.ticks+1,w.ticks+5,id,b::shot});
            }
            w.step();
            check(!w.get(power) && !w.get(yard) && !w.get(bar) && !w.get(works) &&
                  w.team[1].kills==4 && w.team[0].credits==20000,"four sales interrupted");
            for (int i=0;i<36;++i) w.step();
            const auto debris=snapshot("r5-wreck"+suffix);
            for (int mask:debris.viewMask) check(mask==(1<<(8+facing)),"missing ordinary rotated wreck");
        }
        restore();
        std::printf("R5 views=4 directions=4 rise=intact completed=damaged sale=intact wreck=normal\n");
    }
    if (lens::YardSample::expanded() && SDL_getenv("WI_R3_MATRIX")) {
        const int actors[]{yard,power,bar,works};
        // Use the actual map damage command. An invalid turn or an old
        // snapshot remaining on screen must fail even if it looks plausible.
        for (int a=0;a<4;++a) for (int s=0;s<3;++s) {
            restore();
            for (auto id:actors) {
                auto* actor=w.get(id);
                actor->facing=a;
                if (s==1) actor->hp=actor->def().hp/3;
                if (s==2) {
                    const int pos=actor->pos;
                    actor->hp=1;v.tab=3;v.choose(lens::damage);v.apply(pos);v.clearTool();v.tab=0;
                    check(!w.at(pos) && w.effects.back().facing==a,"wreck rotation");
                }
            }
            // Do not let the original blast hide all four wrecks in the proof.
            if (s==2) for (int j=0;j<36;++j) w.step();
            for (int tier=1;tier<=3;++tier) {
                f.review.options.tier=tier;
                w.light={tier==2?3:1,0};
                const auto tag="matrix-"+std::to_string(a)+"-"+std::to_string(s)+"-"+std::to_string(tier);
                const int colors=SDL_getenv("WI_R3_PALETTE")?8:1;
                for (int color=0;color<colors;++color) {
                    if (colors>1) w.banner[0]=b::paintBase+color;
                    const auto c=snapshot(tag+"-"+std::to_string(color));
                    for (int mask:c.viewMask) check(mask==(1<<(4*s+a)),"wrong building view");
                    for (int mask:c.tierMask) check(mask==(1<<(tier-1)),"wrong building tier");
                    if (s==2) check(!c.arcs && !c.exhaust && !c.pools,"powered debris");
                }
            }
        }
        f.review.options={};
        restore();
        check(shown(snapshot("restored-views")),"lost front view");
        std::printf("R3 matrix all four sites x 12 views x 3 tiers OK\n");
    }
    if (lens::YardSample::expanded() && SDL_getenv("WI_R3_AUDIT")) {
        const int actors[]{yard,power,bar,works};
        for (int facing=0;facing<4;++facing) for (int damaged=0;damaged<2;++damaged) {
            restore();
            for (int id:actors) {
                auto& a=*w.get(id);
                a.facing=facing;
                if (damaged) a.hp=a.def().hp/3;
            }
            const auto suffix=std::to_string(facing)+"-"+std::to_string(damaged)+"-";
            check(!w.order(yard,b::generator),"directional yard queue");
            for (int n:{361,367,409,410,427,447,475,476}) {
                const double at=n*12.5/60.;
                while (w.ticks<int(at)) w.step();
                v.subTick=float(at-w.ticks);
                const bool live=(n>=362 && n<=409) || (n>=428 && n<=475);
                w.light={3,0};
                const auto c=snapshot("seam-"+suffix+std::to_string(n));
                check(c.work==n && c.explicitArcs==int(live) && c.arcs==c.explicitArcs &&
                      c.rotor==n%60 && c.turbine==n%60,"directional work clocks");
                if (n==367 || n==447) {
                    const int credits=w.team[0].credits;
                    w.team[0].credits=0;
                    const auto held=snapshot("held-"+suffix+std::to_string(n));
                    check(!held.arcs && held.rotor==c.rotor,"unfunded arc");
                    w.team[0].credits=credits;
                    // The welder has backup power. Loss of funding must still
                    // quench the arc, even when the primary grid is also down.
                    const auto funded=std::make_unique<b::World>(w);
                    demand();
                    const auto cut=snapshot("weld-cut-"+suffix+std::to_string(n));
                    check(cut.arcs==1 && cut.explicitArcs==1 && !cut.entrance &&
                          cut.work==n && cut.rotor==c.rotor,"backup welder");
                    w.team[0].credits=0;
                    const auto both=snapshot("weld-held-cut-"+suffix+std::to_string(n));
                    check(!both.arcs && !both.explicitArcs && both.rotor==c.rotor,
                          "unfunded backup welder");
                    w=*funded;
                }
                if (n==447) for (int slot=0;slot<4;++slot) {
                    w.light={slot,0};
                    const auto d=snapshot("solar-"+suffix+std::to_string(slot));
                    for (int bits:d.viewMask) check(bits==(1<<(damaged*4+facing)),"wrong lit view");
                    check(d.arcs==1 && d.vents==3,"arc or vent dropped");
                }
            }
            for (int id:actors) w.get(id)->hp=w.get(id)->def().hp;
            const auto back=snapshot("repair-"+suffix+"full");
            for (int bits:back.viewMask) check(bits==(1<<facing),"stale view on repair");
        }
        for (int edge=6;edge<=21;++edge) {
            restore();
            w.fog=1;
            std::fill(w.sight.begin(),w.sight.end(),0);
            for (int x=0;x<edge;++x) for (int y=0;y<b::height;++y)
                w.sight[b::cell(x,y)]=w.sightBits(v.side);
            const auto tag="sight-"+std::to_string(edge);
            snapshot(tag);
            f.review.options.toggle(lens::R2::Lights);
            snapshot(tag+"-off");
            f.review.options={};
        }
        restore();
        std::printf("R3 seams=64 times=32 fog=16 repaired=8\n");
        std::printf("R3 welder backup=16 unfunded_backup=16 OK\n");
    }
    for (int n:{2,18,27,60,76,120}) {
        const double t=n/4.8;
        w.ticks=int(t);v.subTick=float(t-w.ticks);
        auto c=snapshot("age-"+std::to_string(n));
        check(c.turbine==n%60 && c.factoryFan==n%60,"independent rotors");
        check(!c.damageTails,"damage from discarded paused state");
        if (n==2) check(c.pilot==1,"pilot pulse");
        if (n==60) check(c.warning==0,"half beacon period");
        if (n==76) check(std::abs(c.pilot-.16f)<.001f,"pilot period");
        if (n==120) check(c.warning>.99f,"beacon period");
    }
    // Positive control: unlike a discarded pause edit, damage seen on
    // the preceding simulated tick must retain a short-lived trail.
    if (lens::Relight::integratedCircuits) {
        restore();
        auto& generator=*w.get(power);
        generator.hp=generator.def().hp/3;
        const auto hurt=snapshot("trail-damage");
        check(hurt.liveSparks>0,"damage trail source");
        generator.hp=generator.def().hp;
        ++w.ticks;
        check(snapshot("trail-repair").damageTails>0,"real damage tail lost");
        check(snapshot("trail-paused").damageTails>0,"paused real tail lost");
        w.ticks+=27;
        check(!snapshot("trail-cleared").damageTails,"expired damage trail");
        std::printf("R3 damage trails same_tick=clean next_tick=kept pause=kept expired=clean\n");
    }
    restore();demand();
    const auto dark=snapshot("outage");
    check(!dark.pilot && dark.warning>.99f && !dark.room && dark.reader>0 && dark.exhaust>=3,"backup supply");
    restore();
    check(!w.order(bar,b::guard) && !w.order(works,b::eagle),"start orders");
    for (int n=0;n<9;++n) w.step();
    check(snapshot("producing").room>0,"dormitory");
    w.team[0].credits=0;
    const auto held=snapshot("broke");
    for (int n=0;n<5;++n) w.step();
    const auto later=snapshot("broke-5");
    check(held.reader==later.reader && held.headerA==later.headerA && held.factoryFan!=later.factoryFan,"funding clocks");
    demand();
    const auto low=snapshot("broke-outage");
    check(!low.room && low.reader>0 && !low.headerA && !low.headerB,"working power");
    check(w.cancel(bar) && w.cancel(works),"cancel orders");
    const auto cancelled=snapshot("cancel");
    check(!cancelled.room && std::abs(cancelled.reader-.09f)<.001f,"cancel reader");
    if (lens::Relight::integratedCircuits) {
        for (int angle=0;angle<4;++angle) for (int damage=0;damage<2;++damage) {
            restore();
            for (const int id:{yard,power,bar,works}) {
                auto& actor=*w.get(id);
                actor.facing=angle;
                if (damage) actor.hp=actor.def().hp/3;
            }
            const auto label="handoff-"+std::to_string(angle)+"-"+std::to_string(damage);
            auto steady=snapshot(label+"-idle");
            check(!steady.room && !steady.roof && !steady.sill && steady.feet && steady.jamb>0,"standby circuits");
            if (damage) check(steady.liveSparks==8,"damaged sparks not bound to all four sites");
            check(!w.order(bar,b::guard) && !w.order(works,b::eagle),"handoff order");
            auto start=snapshot(label+"-start");
            check(!start.room && !start.roof && !start.sill,"first order flash");
            w.step();w.step();
            auto mid=snapshot(label+"-rise");
            check(mid.room>0 && mid.roof>0 && mid.roof<.6f && !mid.sill,"smooth rise");
            check(w.cancel(bar) && w.cancel(works),"partial order cancel");
            w.step();
            auto fall=snapshot(label+"-fall");
            check(fall.room>0 && fall.room<mid.room && fall.roof>0 && fall.roof<mid.roof,"cancel from live light");
            for (int i=0;i<3;++i) w.step();
            auto end=snapshot(label+"-end");
            check(!end.room && !end.roof && !end.sill && end.feet,"end of cancellation");
            demand();
            auto outage=snapshot(label+"-cut");
            check(!outage.liveSparks && !outage.feet && outage.jamb>0 && !outage.sill && outage.exhaust>0,
                  "independent emergency supplies");
        }
        restore();
        std::printf("%s production, cancel, damage and emergency circuits OK\n",lens::Relight::yardVersion);
    }
    const int configurations=lens::YardSample::expanded() && SDL_getenv("WI_R3_DOORS")?8:1;
    for (int config=0;config<configurations;++config) for (int kind:{b::hrc,b::vts}) {
        const bool infantry=kind==b::hrc;
        const int id=infantry?bar:works,unit=infantry?b::guard:b::eagle;
        const auto prefix=std::string(infantry?"infantry-":"vehicle-")+
                          (config?std::to_string(config)+"-":"");
        restore();
        w.get(id)->facing=config%4;
        if (config>=4) w.get(id)->hp=w.get(id)->def().hp/3;
        check(!w.order(id,unit) && !w.order(id,unit),"dispatch queue");
        w.team[0].credits=b::cost(unit);
        for (int k=0;k<b::duration(unit);++k) w.step();
        check(w.get(id)->recruit==unit && !w.team[0].credits,"paid order");
        const auto pads=b::apron(kind,w.get(id)->pos,config%4);
        auto roundtrip=[&](const char* phase) {
            auto loaded=std::make_unique<b::World>();
            const auto bytes=b::encode(w);
            check(b::decode(bytes,*loaded) && b::encode(*loaded)==bytes,"door load mismatch");
            auto resumed=std::make_unique<b::World>(w);
            for (int tick=0;tick<=w.get(id)->cycleTicks();++tick) {
                check(b::encode(*resumed)==b::encode(*loaded),"door playback drift");
                resumed->step();loaded->step();
            }
            std::printf("DOOR kind=%d stage=%s dispatch=%d trained=%d cash=%d restore=ok\n",
                int(kind),phase,w.get(id)->dispatch,w.team[0].trained,w.team[0].credits);
        };
        roundtrip("paid");
        auto block=[&](int pos) {
            const int wall=w.spawn(0,b::guard,pos);
            check(wall!=0,"block pad");w.get(wall)->action=b::guarding;
            return wall;
        };
        const int nearBlock=block(pads.cells[0]);
        const int remove=infantry?block(pads.cells[1]):nearBlock;
        for (int n=0;n<=w.get(id)->openAt();++n) w.step();
        check(w.get(id)->exitBlocked() && !w.team[0].trained,"paid gate hold");
        camera(infantry?11:17,11,3);
        roundtrip("blocked");
        const auto stuck=snapshot(prefix+"blocked");
        for (int k=0;k<4;++k) w.step();
        const auto waiting=snapshot(prefix+"still");
        check(w.get(id)->exitBlocked() && !w.team[0].trained && (infantry?
              (stuck.infantryDoor==waiting.infantryDoor && stuck.infantryDoor>=30):
              (stuck.vehicleDoor==waiting.vehicleDoor && stuck.vehicleDoor>=76 && waiting.factoryFan!=stuck.factoryFan)),
              "blocked pose drift");
        demand();
        const auto backup=snapshot(prefix+"outage");
        check(infantry?(!backup.room && backup.reader>0):(!backup.headerA && backup.sill>0),"door backup");
        check(w.erase(remove),"unblock");
        w.step();
        const auto* recruit=w.get(w.at(pads.cells[infantry?1:0]));
        check(recruit && recruit->kind==unit && recruit->exitFrom==w.get(id)->pos &&
              w.team[0].trained==1 && !w.team[0].credits,"paid release");
        const auto strips=lens::factoryStrips(*w.get(id));
        const float middle=16.f*w.get(id)->def().h;
        const bool topExit=b::row(pads.cells[0])<b::row(w.get(id)->pos)+w.get(id)->def().h/2;
        check((strips.training>middle)==topExit && (strips.health>middle)==topExit &&
              std::abs(strips.training-strips.health)>=5.f,"meter crosses exit or health");
        roundtrip("release");
        const auto leaving=snapshot(prefix+"release");
        if (configurations>1) check(leaving.viewMask[infantry?2:3]==(1<<config) &&
                                  recruit->exitFacing==config%4,"release orientation");
        if (infantry) check(leaving.infantryDoor>=126,"wrong wing");
        const int departing=recruit->id;
        const auto checkSignal=[&] {
            if (infantry) return;
            const auto* actor=w.get(departing);
            check(actor!=nullptr,"lost departing vehicle");
            const float y=v.point(*actor).y;
            const float top=v.toMap(lens::ox,lens::oy).y;
            const auto text=lens::readyTextY(v.py(actor->pos)+16,y,float(w.ticks-actor->born),top);
            check(text>=top && (text+8<=y-29+.001f || text>=y+19),"vehicle label crossed moving bar");
            const float bx=v.px(w.get(id)->pos),end=bx+w.get(id)->def().w*32.f;
            const float left=v.toMap(lens::ox,lens::oy).x,right=v.toMap(lens::ox+v.mapW(),lens::oy).x;
            const float pad=v.px(actor->pos)+16;
            const float x=lens::readyTextX(pad,true,bx,end,left,right);
            check(x>=left && x+40<=right && (x+40<=bx || x>=end),"vehicle label on factory roof");
        };
        checkSignal();
        check(leaving.ambientCrossings==1,"departure was not shaded independently");
        for (int k=0;k<w.get(id)->cycleTicks();++k) {
            w.step();
            if (k==2 || k==6 || k==9) {
                snapshot(prefix+"cross-"+std::to_string(k));
                checkSignal();
            }
            if (k==3) roundtrip("crossing");
            if (k==w.get(id)->cycleTicks()-w.get(id)->openAt()-3) {
                roundtrip("closing");
                const auto bytes=b::encode(w);
                check(b::decode(bytes,w),"closing seek");
                f.draw(r);
                const auto closing=lighting.counts();
                check(wi::basin::ui::YardSample::present(r) && (infantry?closing.infantryDoor>=126:closing.vehicleDoor>0),
                      "wrong lane after closing seek");
            }
        }
        check(w.team[0].trained==1 && !w.get(id)->dispatch && w.get(id)->n==1,"queued hold");
        snapshot(prefix+"closed");
    }
    restore();
    for (int index=0;index<3;++index) for (int mode:{1,3}) {
        camera(index==1?11:17,index==0?6:11,3);w.light={mode,0};
        const auto c=snapshot("close-"+std::to_string(index)+"-"+std::to_string(mode));
        check(c.station[index]==1,"missing close-up");
    }
    restore();
    check(!w.order(yard,b::generator) && !w.order(bar,b::guard) && !w.order(works,b::eagle),"parallel orders");
    for (int n=0;n<b::duration(b::guard)-5;++n) w.step();
    const auto base=std::make_unique<b::World>(w);
    auto advance=[&](int n) {
        const double t=base->ticks+n/4.8;
        while (w.ticks<int(t)) w.step();
        v.subTick=float(t-w.ticks);
    };
    if (SDL_getenv("WI_SITES_FILM")) {
        check(std::filesystem::create_directory(dir/"film"),"film directory");
        for (int n=0;n<240;++n) {
            advance(n);
            if (n>=144) {
                camera(14,11,1.5f+(n-144)*.009f);
                w.light={1,0};
            }
            snapshot("film/"+std::to_string(n));
        }
    } else if (gpu || SDL_getenv("WI_SITES_TIMING")) for (int z:{100,150,200}) {
        struct Cost { int index;double total,draw; lens::Relight::Counts sample; };
        std::vector<Cost> profile;
        profile.reserve(144);
        w=*base;v.subTick=0;camera(14,8,z/100.f);
        std::vector<double> frames;
        for (int n=0;n<144;++n) {
            advance(n);
            auto start=SDL_GetTicksNS();
            f.draw(r);
            const auto submit=SDL_GetTicksNS();
            check(wi::basin::ui::YardSample::present(r),"present sites");
            auto end=SDL_GetTicksNS();
            const auto c=lighting.counts();
            check(shown(c) && !lighting.rejected(),"station benchmark fallback");
            profile.push_back({n,(end-start)/1e6,(submit-start)/1e6,c});
            if (n>=24) frames.push_back((end-start)/1e6);
        }
        std::sort(frames.begin(),frames.end());
        for (const auto& line:profile) {
            const auto& c=line.sample;
            const auto* sites=c.siteNS;
            std::printf("COST zoom=%d n=%d total=%.3f draw=%.3f present=%.3f yard=%.3f gen=%.3f bar=%.3f works=%.3f project=%.3f proxy=%.3f raster=%.3f stamp=%.3f refresh=%.3f upload=%.3f cast=%.3f particles=%.3f cache=%llu grouped=%d groupMs=%.3f\n",
                z,line.index,line.total,line.draw,line.total-line.draw,(c.poseNS-sites[0]-sites[1]-sites[2]-c.groupNS)/1e6,
                sites[0]/1e6,sites[1]/1e6,sites[2]/1e6,c.projectNS/1e6,c.proxyNS/1e6,c.rasterNS/1e6,c.stampNS/1e6,
                c.updateNS/1e6,c.uploadNS/1e6,c.castNS/1e6,c.particleNS/1e6,
                static_cast<unsigned long long>(c.siteBytes[0]+c.siteBytes[1]+c.siteBytes[2]),c.grouped,c.groupNS/1e6);
        }
        std::printf("STATIONS zoom=%d p50=%.3f p95=%.3f p99=%.3f max=%.3f over33=%d\n",
            z,frames[59],frames[113],frames[118],frames.back(),
            int(std::count_if(frames.begin(),frames.end(),[](double x){return x>100./3;})));
    }
    if (SDL_getenv("WI_VERIFY_SITES")) {
        using Study=lens::YardSample;
        int tested=0;
        for (int slot=0;slot<3;++slot) for (int tier=0;tier<3;++tier) {
            Study sample;
            sample.site=slot;
            const int length=slot==0?60:slot==1?252:204;
            for (int i=0;i<length;++i) {
                const int pose=slot==0?0:i,rotor=slot==1?0:i%60;
                const auto response=slot==2 && i%3?Study::Response::coldHeader:Study::Response::realtime;
                const auto live=sample.frame(tier,pose,rotor,response,i%2!=0);
                check(sample.last.cacheBytes<=32u*1024*1024,"site geometry budget");
                const auto serial=sample.frame(tier,pose,rotor,response,i%2!=0,true);
                check(live->atlas.size()==serial->atlas.size() &&
                      !std::memcmp(live->atlas.data(),serial->atlas.data(),serial->atlas.size()*sizeof(SDL_Color)),
                      "cached doors or fans differ");
                check(live->moving.size()==serial->moving.size() &&
                      std::equal(live->moving.begin(),live->moving.end(),serial->moving.begin(),
                          [](const auto& x,const auto& y) {
                              return x.x==y.x && x.y==y.y && x.low==y.low && x.high==y.high;
                          }),"site caster differs");
                ++tested;
            }
        }
        std::printf("SERIAL sites=%d\n",tested);
        // Compare the live camera's projection with the replay interpreter
        // while the zoom passes through both material transitions.
        const auto oldCamera=v.cam;
        const auto oldScreen=v.screen;
        for (int step=0;step<=200;++step) {
            camera(25,21,1.f+step*.01f);
            const int tile=v.locate(655.3f,339.7f);
            const auto origin=v.base();
            const auto z=v.scale();
            v.screen.density=v.gridDensity();v.recordedGrid=true;
            check(tile==v.locate(655.3f,339.7f) && z==v.scale() &&
                  origin.x==v.base().x && origin.y==v.base().y,"recorded camera mismatch");
            v.recordedGrid=false;v.screen=oldScreen;
        }
        v.cam=oldCamera;
        std::printf("CAMERA projection=201\n");
    }
    std::printf("STATIONS verified independent_power=ok stall=ok lanes=ok blocked=ok paid=ok\n");
}

// Run the actual sandbox twice, at the historical exhibit's coordinates.
// Keep readback and PNG encoding out of the timed pass.
void reviewYard(SDL_Renderer* r,bool gpu) {
    namespace b=wi::basin;
    namespace lens=wi::basin::ui;
    const bool current=lens::Relight::yardB;
    const auto root=std::filesystem::path((lens::Relight::yardC?"R1C-":current?"R1B-":"R1-")+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"R1 review folder");
    SDL_SetRenderVSync(r,0);
    for (auto mode:{lens::YardStudy::realtime,lens::YardStudy::hybrid}) {
        if (lens::Relight::yardC && mode!=lens::YardStudy::hybrid) continue;
        const char* label=mode==lens::YardStudy::hybrid?"hybrid":"realtime";
        const auto dir=root/label;
        check(std::filesystem::create_directory(dir),"R1 comparison folder");
        lens::Relight::yardStudy=mode;
        Front f(dir);choose(f,0);choose(f,3);
        auto& v=*f.field;auto& w=v.world;auto& lighting=v.lighting7;
        v.art.load(r);v.reset(2);v.cam.zoom=3;v.center(b::cell(10,7));v.x=1050;v.y=99;
        w.fog=0;
        for (int side:{0,1})
            check(w.spawn(side,b::hq,b::cell(6+side*5,6),0) &&
                  w.spawn(side,b::generator,b::cell(7+side*5,11)),"R1 exhibit");
        const int id=w.first(0,b::hq);
        const auto sample=[&](const std::string& key,int expected=-1) {
            auto frozen=std::make_unique<b::World>(w);
            v.until=0;frame(f,r,(dir/(key+".png")).string().c_str());
            const auto c=lighting.counts();
            const auto yc=lens::YardClock::at(w,*w.get(id),v.subTick);
            std::printf("R1 %s %s pose=%d yards=%d arcs=%d halos=%d decodes=%d rejected=%d\n",
                        label,key.c_str(),yc.work*2+yc.half,c.studyYards,c.arcs,c.studyHalos,c.decodes,lighting.rejected());
            check(*frozen==w && c.studyYards==2 && !lighting.rejected(),"R1 missing sample or changed world");
            if (expected>=0) check(c.arcs==expected,"R1 unexpected source count");
            if (current) {
                std::printf("%s %s %s work=%d rotor=%d vents=%d beacon=%.5f entrance=%.5f explicit=%d moving=%d\n",
                            lens::Relight::yardVersion,label,key.c_str(),c.work,c.rotor,c.vents,c.beacon,c.entrance,c.explicitArcs,c.intervals);
                check(c.vents==6 && c.explicitArcs==c.arcs && c.casters>=2 && c.intervals>0,"T69 incomplete site");
                if (key=="day") check(c.beacon==0,"T69 day beacon");
                if (key=="pulse-2") check(c.entrance==1 && c.rotor==2,"T69 age");
                if (key=="pulse-76") check(std::abs(c.entrance-.16f)<.001f,"T69 entrance period");
                if (key=="pulse-120") check(c.beacon>.99f && !c.rotor,"T69 beacon period");
                if (key=="outage") check(!c.entrance,"T69 entrance backup");
            }
        };
        w.light={1,0};
        const auto start=SDL_GetTicksNS();
        f.draw(r);check(wi::basin::ui::YardSample::present(r),"R1 first present");
        const double cold=(SDL_GetTicksNS()-start)/1e6;
        check(!gpu || lighting.gpu(),"R1 expected hardware material path");
        std::printf("R1 %s driver=%s first_ms=%.3f\n",label,SDL_GetRendererName(r),cold);
        sample("day",0);
        w.light={0,0};sample("dawn",0);
        w.light={2,0};sample("dusk",0);
        w.light={3,0};sample("night",0);
        for (int n:{2,8,16,38,54,60,76,120}) {
            const double at=n*12.5/60;
            w.ticks=int(at);v.subTick=float(at-w.ticks);
            sample("pulse-"+std::to_string(n),0);
        }
        w.ticks=0;v.subTick=0;
        for (int side:{0,1}) check(!w.order(w.first(side,b::hq),b::generator),"R1 start");
        auto advance=[&](int n) {
            const double at=n*12.5/60;
            while (w.ticks<int(at)) v.step();
            v.subTick=float(at-w.ticks);
        };
        advance(354);
        const auto startMotion=std::make_unique<b::World>(w);
        for (int n=354;n<=498;++n) {
            advance(n);
            const auto yc=lens::YardClock::at(w,*w.get(id),v.subTick);
            check(yc.work*2+yc.half==n,"R1 clock drift");
            if (current) {
                const bool live=(n>=362 && n<=409) || (n>=428 && n<=475);
                if (!(n%2) || n==361 || n==367 || n==409 || n==427 || n==447 || n==475 || n==477) sample("motion-"+std::to_string(n),live?2:0);
                else if (lens::Relight::yardC && n>=379 && n<=383)
                    frame(f,r,(dir/("motion-"+std::to_string(n)+".png")).string().c_str());
                else f.draw(r);
                const auto c=lighting.counts();
                check(c.work==n && c.rotor==n%60 && c.explicitArcs==(live?2:0) &&
                      c.arcs==c.explicitArcs && c.vents==6,"T69 track drift");
            } else if (!(n%2) || n==375 || n==425 || n==427)
                sample("motion-"+std::to_string(n));
            if (n==384) {
                sample("work",2);
                const int funds=w.team[1].credits;
                w.team[1].credits=0;sample("no-funds",1);
                if (current) {
                    const auto held=lighting.counts();
                    const auto position=v.subTick;
                    v.subTick+=.5f;sample("no-funds-fans",1);
                    const auto next=lighting.counts();
                    check(next.work==held.work && next.rotor!=held.rotor,"T69 stalled fan");
                    v.subTick=position;
                    sample("no-funds-repeat",1);
                }
                w.team[1].credits=funds;sample("resumed",2);
                std::vector<int> loads;
                for (int side:{1,0}) {
                    for (int i=0;i<5;++i) loads.push_back(w.spawn(side,b::gatling,b::cell(30+i*2,8+side*8)));
                    check(w.grid(side).brownout(),"R1 blackout");
                    sample(side?"mixed":"outage",2);
                }
                for (int tower:loads) check(w.erase(tower),"R1 restore");
            }
        }
        if (current) {
            // Reuse an older surface after the emitter vanishes. Catch
            // stale material, mask and pose changes across funding gates.
            sample("post-weld",0);
            const auto copy=std::make_unique<b::World>(w);
            const float sub=v.subTick;
            const int other=w.first(1,b::hq);
            w.get(other)->facing=1;
            f.draw(r);
            check(lighting.counts().studyYards==1 && lighting.painted(other),"T69 rotated fallback");
            w.get(other)->facing=0;
            w.get(other)->hp=1;
            f.draw(r);
            check(lighting.counts().studyYards==1 && lighting.painted(other),"T69 damaged fallback");
            w=*startMotion;
            advance(384);
            w.fog=1;
            std::fill(w.sight.begin(),w.sight.end(),0);
            for (int x=0;x<=9;++x) for (int y=3;y<14;++y)
                w.sight[b::cell(x,y)]=w.sightBits(v.side);
            check(w.known(v.side,w.get(id)->pos) && !w.visible(v.side,w.get(other)->pos),"T69 fog fixture");
            frame(f,r,(dir/"fog-edge.png").string().c_str());
            check(!lighting.painted(other) && lighting.painted(id) && lighting.counts().explicitArcs==1 &&
                  lighting.counts().studyYards==1,"T69 fog exposure");
            w=*copy;v.subTick=sub;
            advance(540);sample("loop",0);
            advance(624);sample("return");
            advance(960);sample("idle-again",0);
            w=*copy;v.subTick=sub;
        }
        w.fog=1;std::fill(w.sight.begin(),w.sight.end(),0);
        f.draw(r);
        check(!lighting.counts().studyHalos,"R1 hidden lamp leak");
        w.fog=0;
        struct Detail {
            Uint64 project,shadow,raster,stamps,light,update,bytes;
            explicit Detail(const lens::Relight::Counts& row):
                project(row.projectNS),shadow(row.proxyNS),raster(row.rasterNS),stamps(row.stampNS),
                light(row.localNS),update(row.updateNS),bytes(row.stampBytes) {}
            void report(int zoom,int tick,int yards,int spacing) const {
                std::printf("BREAKDOWN zoom=%d tick=%d yards=%d spacing=%d project=%.3f proxy=%.3f raster=%.3f cached=%.3f lights=%.3f refresh=%.3f bytes=%llu\n",
                    zoom,tick,yards,spacing,project/1e6,shadow/1e6,raster/1e6,stamps/1e6,light/1e6,update/1e6,
                    static_cast<unsigned long long>(bytes));
            }
        };
        for (int zoom:{100,150,300}) {
            w=*startMotion;
            std::vector<Detail> detail;
            detail.reserve(120);
            v.cam.zoom=zoom*.01f;v.center(b::cell(10,7));
            std::vector<double> times,poses;
            int loads=0;
            struct Timing {Uint64 total,present,pose,decode,upload,cast,particles;};
            std::array<Timing,120> samples{};
            for (int n=0;n<144;++n) {
                advance(354+n);
                const auto begin=SDL_GetTicksNS();
                f.draw(r);
                const auto drawn=SDL_GetTicksNS();
                check(wi::basin::ui::YardSample::present(r),"R1 timing");
                const auto end=SDL_GetTicksNS();
                const auto c=lighting.counts();
                check(c.studyYards==2 && !lighting.rejected(),"R1 benchmark fallback");
                if (n>=24) {
                    times.push_back((end-begin)/1e6);
                    poses.push_back(c.poseNS/1e6);
                    samples[n-24]={end-begin,end-drawn,c.poseNS,c.decodeNS,c.uploadNS,c.castNS,c.particleNS};
                    detail.emplace_back(c);
                    loads+=c.decodes;
                }
            }
            std::sort(times.begin(),times.end());
            std::sort(poses.begin(),poses.end());
            if (lens::Relight::yardC) for (int i=0;i<120;++i) {
                detail[i].report(zoom,378+i,2,-1);
                const auto& t=samples[i];
                std::printf("TIMING zoom=%d tick=%d total=%.3f pose=%.3f decode=%.3f upload=%.3f cast=%.3f particles=%.3f present=%.3f\n",
                    zoom,378+i,t.total/1e6,t.pose/1e6,t.decode/1e6,t.upload/1e6,t.cast/1e6,t.particles/1e6,t.present/1e6);
            }
            if (current) std::printf("%s tail %s zoom=%d pose95=%.3f over33=%d\n",lens::Relight::yardVersion,label,zoom,poses[113],
                                    int(std::count_if(times.begin(),times.end(),[](double x){return x>100./3;})));
            std::printf("R1 PERF %s zoom=%d frames=120 p50=%.3f p95=%.3f p99=%.3f max=%.3f decodes=%d\n",
                        label,zoom,times[59],times[113],times[118],times.back(),loads);
        }
        if (lens::Relight::yardC) {
            // Outside the timed pass. Keep the same two factories, camera and
            // production clock for each comparison. No synthetic material.
            const auto checks=root/"checks";
            check(std::filesystem::create_directory(checks),"T69 comparison folder");
            auto& probe=lighting.yardProbe;
            const auto poseAt=[&](int n) {
                w=*startMotion;
                advance(n);
                v.cam.zoom=3;v.center(b::cell(10,7));
                w.light={3,0};w.fog=0;
                probe={};
            };
            const auto capture=[&](const std::string& name) {
                const auto before=std::make_unique<b::World>(w);
                frame(f,r,(checks/(name+".png")).string().c_str());
                const auto c=lighting.counts();
                check(*before==w && c.studyYards==2 && !lighting.rejected(),"T69 probe state");
                std::printf("PROBE %s work=%d rotor=%d arcs=%d shadow=%d moving=%d beacon=%.4f entrance=%.4f\n",
                    name.c_str(),c.work,c.rotor,c.explicitArcs,c.shade,c.intervals,c.beacon,c.entrance);
            };
            for (int n:{367,394,447}) {
                poseAt(n);
                capture("anchor-"+std::to_string(n));
                probe.nearest=true;
                capture("nearest-"+std::to_string(n));
            }
            for (int zoom:{100,150,300}) {
                poseAt(384);
                v.cam.zoom=.01f*zoom;v.center(b::cell(10,7));
                const auto prefix="stall-"+std::to_string(zoom)+"-";
                const int credits=w.team[1].credits;
                capture(prefix+"working");
                w.team[1].credits=0;
                capture(prefix+"off");
                check(lighting.counts().explicitArcs==1,"T69 funded neighbour stopped");
                probe.oldFilter=true;
                capture(prefix+"old");
                probe.omitStalled=true;
                capture(prefix+"old-empty");
                probe.oldFilter=false;
                capture(prefix+"empty");
                probe={};
                capture(prefix+"repeat");
                w.team[1].credits=credits;
                capture(prefix+"resumed");
            }
            for (int n:{362,384}) {
                poseAt(n);
                const auto prefix="lamp-"+std::to_string(n)+"-";
                for (unsigned mask:{0u,1u,2u,4u,8u,16u,31u}) {
                    probe.circuits=mask;
                    capture(prefix+std::to_string(mask));
                    check(lighting.counts().explicitArcs==((mask&16u)?2:0),"T69 isolated arc");
                }
            }
            for (int n:{362,447}) {
                poseAt(n);
                // Fixed dawn/dusk exercise the outer ground strips. Keep
                // the intermediate slots for moving geometry and receivers.
                for (int slot:{0,1,2,3,4,6}) {
                    const auto prefix="sun-"+std::to_string(n)+"-"+std::to_string(slot)+"-";
                    w.light={0,4,w.ticks-375*slot};
                    f.prefs.lighting=lens::LightMode::shadows;
                    capture(prefix+"fine");
                    probe.oldShadow=true;
                    capture(prefix+"coarse");
                    probe.oldShadow=false;
                    f.prefs.lighting=lens::LightMode::dynamic;
                    capture(prefix+"contact");
                    f.prefs.lighting=lens::LightMode::shadows;
                }
            }
            // Reuse consecutive poses across a stroke, stationary fans and
            // changes in sunlight. The oracle has no previous atlas or strips.
            using Study=lens::YardSample;
            using Response=Study::Response;
            for (int tier:{0,1,2}) {
                Study study;
                int live=0,compared=0;
                const auto equivalent=[&](const auto& actual,int tick,int fan,bool solid) {
                    auto ref=study.frame(tier,tick,fan,Response::continuous,solid,true);
                    check(actual->atlas.size()==ref->atlas.size() &&
                          !std::memcmp(actual->atlas.data(),ref->atlas.data(),ref->atlas.size()*sizeof(SDL_Color)),
                          "R1-C strip or recycled texel drift");
                    check(actual->moving.size()==ref->moving.size() &&
                          std::equal(actual->moving.begin(),actual->moving.end(),ref->moving.begin(),
                            [](const auto& x,const auto& y) {
                                return x.x==y.x && x.y==y.y && x.low==y.low && x.high==y.high;
                            }),"R1-C caster drift");
                };
                // Enter and leave the invariant interval from both directions.
                // Keep rotor time independent of construction and toggle sunlight.
                for (int tick:{0,299,300,301,455,456,457,539,540,719,300,0}) {
                    for (bool solid:{false,true}) {
                        const int rotor=(tick*7+19)%60;
                        const auto actual=study.frame(tier,tick,rotor,Response::continuous,solid);
                        const auto bytes=study.last.cacheBytes;
                        check(bytes>0 && bytes<=16u*1024*1024,"R1-D missing or unbounded cache");
                        equivalent(actual,tick,rotor,solid);
                    }
                }
                for (int tick=354;tick<=482;++tick) {
                    const bool solid=(tick%5)<2;
                    const auto actual=study.frame(tier,tick,tick%60,Response::continuous,solid);
                    if (tick%11==0 || tick==362 || tick==409 || tick==428 || tick==475) {
                        equivalent(actual,tick,tick%60,solid);
                        ++compared;
                    }
                    const bool arc=(tick>=362 && tick<=409) || (tick>=428 && tick<=475);
                    check((actual->sockets.back().group==4)==arc,"R1-C torch schedule");
                    if (!arc) continue;
                    ++live;
                    const auto off=study.frame(tier,tick,tick%60,Response::noWeld,solid);
                    const int n=actual->n;
                    const auto& lamp=actual->sockets.back();
                    int area=0,peak=0;
                    long long energy=0;
                    for (int y=0;y<n;++y) for (int x=0;x<n;++x) {
                        const int j=y*2*n+x,i=j+2*n*n+n;
                        const auto a=actual->atlas[i],z=off->atlas[i];
                        if (a.r==z.r && a.g==z.g && a.b==z.b) continue;
                        check(a.a==4 && actual->atlas[j].a &&
                              actual->atlas[j+n].a*64.f/255<=lamp.z+7,"R1-C torch above occluder");
                        ++area;
                        const int sum=a.r*a.r+a.g*a.g+a.b*a.b;
                        energy+=sum;
                        peak=std::max(peak,sum);
                    }
                    check(area>0 && peak>0,"R1-C lost weld footprint");
                    std::printf("ARC n=%d tick=%d area=%d energy=%lld peak=%d\n",n,tick,area,energy,peak);
                }
                check(live==96 && compared>=12,"R1-C incomplete serial audit");
                std::printf("MATCH tier=%d compared=%d live=%d\n",tier,compared,live);
            }
            const auto rc=root/"acceptance";
            check(std::filesystem::create_directory(rc),"R1-C acceptance folder");
            const auto snap=[&](const std::string& key) {
                const auto before=std::make_unique<b::World>(w);
                const auto tape=v.tape.size();
                frame(f,r,(rc/(key+".png")).string().c_str());
                check(*before==w && tape==v.tape.size() && !lighting.rejected() && lighting.gpu()==gpu,
                      "R1-C changed simulation, tape or renderer");
            };
            const int enemy=w.first(1,b::hq);
            for (int edge=4;edge<=17;++edge) {
                poseAt(384);
                w.fog=1;
                std::fill(w.sight.begin(),w.sight.end(),0);
                for (int x=0;x<=edge;++x) for (int y=2;y<16;++y)
                    w.sight[b::cell(x,y)]=w.sightBits(v.side);
                const auto prefix="fog-"+std::to_string(edge);
                snap(prefix);
                const auto halos=lighting.counts().studyHalos;
                if (edge<11) check(!lighting.painted(enemy),"R1-C hidden enemy");
                probe.omitLens=true;
                snap(prefix+"-off");
                check(!lighting.counts().studyHalos,"R1-C disabled halo");
                probe.omitLens=false;
                std::printf("EDGE x=%d enemy=%d halos=%d\n",edge,int(lighting.painted(enemy)),halos);
                if (edge<11) {
                    w.team[1].credits=0;
                    snap(prefix+"-hidden");
                }
            }
            const auto biome0=v.biome;
            int ground=0;
            for (auto biome:lens::biomes) {
                v.biome=biome;
                for (int pair=0;pair<4;++pair) for (int slot:{1,2,3,6}) {
                    poseAt(447);
                    w.banner[0]=b::paintBase+2*pair;
                    w.banner[1]=b::paintBase+2*pair+1;
                    w.light={0,4,w.ticks-375*slot};
                    snap("team-"+std::to_string(ground)+"-"+std::to_string(pair)+"-"+std::to_string(slot));
                    check(lighting.counts().studyYards==2,"R1-C colour fallback");
                }
                ++ground;
            }
            v.biome=biome0;
            for (int step=0;step<=20;++step) {
                poseAt(394);
                v.cam.zoom=1+step*.1f;v.center(b::cell(10,7));
                snap("scale-"+std::to_string(step));
                check(lighting.counts().studyYards==2,"R1-C zoom fallback");
            }
            probe={};
            // Opt in only for a separate visual run. Never include capture I/O
            // in performance measurements or reuse it as wall-clock evidence.
            if (gpu && SDL_getenv("WI_YARD_FILM")) {
                const auto film=root/"film";
                check(std::filesystem::create_directory(film),"R1-D clip directory");
                for (int take=0;take<2;++take) for (int n=354;n<=498;++n) {
                    poseAt(n);
                    if (take) {
                        w.light={0,4,w.ticks-375};
                        v.cam.zoom=1.5f+(n-354)/96.f;
                        v.center(b::cell(10,7));
                    }
                    const auto frozen=std::make_unique<b::World>(w);
                    const auto tape=v.tape.size();
                    const int index=take*145+n-354;
                    frame(f,r,(film/(std::to_string(index)+".png")).string().c_str());
                    const auto c=lighting.counts();
                    check(*frozen==w && tape==v.tape.size() && !lighting.rejected() &&
                          lighting.gpu() && c.studyYards==2 && c.work==n &&
                          c.arcs==(((n>=362 && n<=409) || (n>=428 && n<=475))?2:0),
                          "R1-D capture clock, emitter, simulation or fallback");
                }
                return;
            }
            // Separate simultaneous and staggered starts: one build queue per side.
            // Keep simulation outside the timed draw, exactly as above.
            if (gpu || SDL_getenv("WI_SITES_TIMING")) for (int spacing:{0,7}) for (int count:{2,4}) {
                v.reset(2);v.cam={0,0,1.5f};v.subTick=0;w.fog=0;
                f.prefs.lighting=lens::LightMode::shadows;
                w.light={0,4,-300};
                w.team.resize(count);
                for (int i=0;i<count;++i) {
                    w.team[i].credits=10000;
                    const int yard=w.spawn(i,b::hq,b::cell(1+i%2*5,1+i/2*5),0);
                    check(yard && !w.order(yard,b::generator),"R1-C real building queues");
                    for (int j=0;j<spacing;++j) v.step();
                }
                std::vector<double> ms,poses;
                std::vector<Detail> detail;
                detail.reserve(120);
                const int first=w.ticks+52;
                Uint64 wait=0;
                for (int j=0;j<144;++j) {
                    const double tick=first+j*12.5/60;
                    while (w.ticks<int(tick)) v.step();
                    v.subTick=float(tick-int(tick));
                    const auto loadStart=SDL_GetTicksNS();
                    f.draw(r);
                    const auto drawn=SDL_GetTicksNS();
                    check(wi::basin::ui::YardSample::present(r),"R1-C load present");
                    const auto end=SDL_GetTicksNS();
                    const auto c=lighting.counts();
                    check(c.studyYards==count && !lighting.rejected(),"R1-C stress fallback");
                    if (j<24) continue;
                    wait+=end-drawn;
                    ms.push_back((end-loadStart)/1e6);
                    poses.push_back(c.poseNS/1e6);
                    detail.emplace_back(c);
                }
                for (int i=0;i<120;++i) detail[i].report(150,24+i,count,spacing);
                std::sort(ms.begin(),ms.end());
                std::sort(poses.begin(),poses.end());
                std::printf("YARDS count=%d spacing=%d frames=120 p50=%.3f p95=%.3f p99=%.3f max=%.3f pose95=%.3f presentMean=%.3f over33=%d\n",
                    count,spacing,ms[59],ms[113],ms[118],ms.back(),poses[113],wait/120e6,
                    int(std::count_if(ms.begin(),ms.end(),[](double x){return x>100./3;})));
            }
            // Fixed arm and shell. Only the fans move, all 60 rotor poses.
            // Inspect the actual input fed to the ground-shadow projector.
            Study survey;
            const auto fixed=survey.frame(0,384,0,Response::continuous,true);
            int fanDelta=0,bladeDelta=0;
            for (int rotor=1;rotor<60;++rotor) {
                const auto next=survey.frame(0,384,rotor,Response::continuous,true);
                if (fixed->moving.size()!=next->moving.size() ||
                    !std::equal(fixed->moving.begin(),fixed->moving.end(),next->moving.begin(),
                    [](const auto& x,const auto& y) {
                        return x.x==y.x && x.y==y.y && x.low==y.low && x.high==y.high;
                    })) ++fanDelta;
                if (std::memcmp(fixed->atlas.data(),next->atlas.data(),fixed->atlas.size()*sizeof(SDL_Color))) ++bladeDelta;
            }
            check(bladeDelta>0,"R1-C stationary fans");
            std::printf("FANS poses=60 casterDiff=%d atlasDiff=%d\n",fanDelta,bladeDelta);
        }
    }
    lens::Relight::yardStudy=lens::YardStudy::disabled;
}

// The same real field, actors and sun clock for every material. No extra
// maps, art or orders required. The packaged study yard is optional.
void reviewGround(SDL_Renderer* r,bool gpu) {
    namespace b=wi::basin;
    namespace lens=wi::basin::ui;
    const auto root=std::filesystem::path("Terrain-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"terrain folder");
    SDL_SetRenderVSync(r,0);
    lens::Relight::yardStudy=lens::YardStudy::hybrid;
    Front f(root);choose(f,0);choose(f,3);
    auto& v=*f.field;auto& w=v.world;
    v.art.load(r);v.reset(2);v.cam={};v.x=1050;v.y=99;
    f.prefs.lighting=lens::LightMode::shadows;
    w.fog=0;
    check(w.spawn(0,b::hq,b::cell(7,5),0) && w.spawn(0,b::generator,b::cell(12,7),0),"terrain pair");
    for (int y=0;y<25;++y) for (int i=0;i<2;++i)
        check(w.landscape(b::cell(3+i+y/8,y),'~'),"terrain river");
    for (int x=0;x<22;++x) {
        const int pos=b::cell(x,10);
        check(w.landscape(pos,w.surface(pos)=='~'?'=':'+'),"terrain crossing");
    }
    for (int j=0;j<4;++j) for (int i=j/2;i<4-j/2;++i)
        check(w.landscape(b::cell(14+i,3+j),'#'),"terrain cliff");
    const auto tape=v.tape.size();
    for (auto biome:lens::biomes) {
        const std::string label=lens::terrainName(biome);
        check(v.biome==biome,"biome cycle");
        auto photo=[&](const std::string& name) {
            auto old=std::make_unique<b::World>(w);
            v.until=0;
            frame(f,r,(root/(label+"-"+name+".png")).string().c_str());
            check(w==*old && v.tape.size()==tape && v.lighting7.gpu()==gpu,"terrain changed world, tape or driver");
        };
        v.cam.zoom=2;v.center(b::cell(9,7));w.light={1,0};
        v.x=1050;v.y=99;
        const auto t=SDL_GetTicksNS();
        f.draw(r);check(wi::basin::ui::YardSample::present(r),"terrain start");
        std::printf("GROUND %s gpu=%d yards=%d ms=%.3f\n",label.c_str(),int(v.lighting7.gpu()),
                    v.lighting7.counts().studyYards,(SDL_GetTicksNS()-t)/1e6);
        photo("noon");
        w.light={0,4,-375};photo("morning");
        w.light={1,4,-375};photo("afternoon");
        w.light={2,0};photo("sunset");
        w.light={3,0};photo("night");
        w.light={1,0};
        v.cam.zoom=3;v.center(b::cell(8,9));
        photo("near");
        if (gpu) {
            for (int i=1;i<=5;++i) {
                key(f,SDLK_F10,SDL_KMOD_CTRL);
                check(v.soilChannel==i%5,"inspection channel");
                photo("channel-"+std::to_string(i%5));
            }
            const auto point=v.toScreen({v.px(b::cell(8,9))+16,v.py(b::cell(8,9))+16});
            v.x=point.x;v.y=point.y;
            photo("unlit");
            key(f,SDLK_F10,SDL_KMOD_SHIFT);
            check(v.soilLamp,"inspection lamp on");photo("lit");
            v.x+=210;photo("moved");v.x-=210;
            const auto sight=w.sight;w.fog=2;std::fill(w.sight.begin(),w.sight.end(),0);photo("fog-on");
            key(f,SDLK_F10,SDL_KMOD_SHIFT);photo("fog-off");
            check(!v.soilLamp,"inspection lamp off");w.fog=0;w.sight=sight;
            v.x=1050;v.y=99;
        }
        const auto p=b::cell(8,9);
        check(w.landscape(p,'#'),"relief edit");photo("edit");
        check(w.landscape(p,'.'),"relief restore");photo("restored");
        for (int zoom:{100,150,300}) {
            v.cam.zoom=zoom*.01f;v.center(b::cell(9,7));
            photo("zoom-"+std::to_string(zoom));
            if (!gpu) continue;
            std::vector<double> times;
            for (int i=0;i<110;++i) {
                w.light={0,4,-300-i*10};
                const auto start=SDL_GetTicksNS();
                f.draw(r);check(wi::basin::ui::YardSample::present(r),"terrain timed frame");
                if (i>=10) times.push_back((SDL_GetTicksNS()-start)*.000001);
            }
            std::sort(times.begin(),times.end());
            std::printf("GROUND PERF %s zoom=%d p50=%.3f p95=%.3f p99=%.3f max=%.3f\n",label.c_str(),
                        zoom,times[49],times[94],times[98],times.back());
        }
        key(f,SDLK_F10);
    }
    lens::Relight::yardStudy=lens::YardStudy::disabled;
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
    std::printf("T07 barracks=%d bad=%d\n",int(v.art.barracks.ready()),v.art.badFiles());
    v.reset(2);v.cam={};w.fog=0;
    check(w.spawn(0,b::generator,b::cell(8,9)) && w.spawn(0,b::generator,b::cell(8,12)) &&
          w.spawn(0,b::hq,b::cell(11,8)) && w.spawn(0,b::hrc,b::cell(16,9)),"T07 mixed scene");
    for (int j=1;j<20;++j) check(w.landscape(b::cell(3+j/5,j),'~'),"T07 river");
    for (auto biome:lens::biomes) {
        v.biome=biome;
        for (int i=0;i<4;++i) {
            w.light={i,0};f.prefs.lighting=lens::LightMode::shadows;
            const auto file=root/(std::string(lens::terrainName(biome))+"-"+std::to_string(i)+".png");
            frame(f,r,file.string().c_str());
        }
    }
    // Optional installed-art review, always outside the portable folder.
    // Exercise the game clocks, not a separate animation preview.
    if (!v.art.audio.empty() && std::filesystem::is_directory(v.art.audio.parent_path()/"relight"/"yard")) {
        v.biome=lens::Biome::grass;
        f.prefs.alwaysBars=false;
        for (int face=0;face<4;++face) {
            v.reset(2);v.cam={0,0,3};v.subTick=0;w.fog=0;
            v.selected.clear();v.x=1050;v.y=99;
            const int yard=w.spawn(0,b::hq,b::cell(2,2),face);
            const int gen=w.spawn(0,b::generator,b::cell(7,3),face);
            check(yard && gen,"review pair");
            auto capture=[&](const std::string& state) {
                const auto tag="pair-"+std::to_string(90*face)+"-"+state;
                v.until=0;
                frame(f,r,(root/(tag+".png")).string().c_str());
                const auto& fx=v.lighting7;
                const auto c=fx.counts();
                const auto clock=lens::YardClock::at(w,*w.get(yard),v.subTick);
                std::printf("PAIR %s surfaces=%d rejected=%d contacts=%d shadow=%d particles=%d clipped=%d "
                            "work=%d weld=%d stalled=%d shortage=%d gpu=%d casters=%d arcs=%d\n",tag.c_str(),
                            fx.surfaces(),fx.rejected(),c.contacts,c.shade,c.particles,c.clipped,
                            clock.work,int(clock.welding()),int(clock.stalled),int(w.grid(0).brownout()),int(fx.gpu()),c.casters,c.arcs);
                std::printf("DETAIL %s intervals=%d steered=%d bounces=%d blends=%d explicitArcs=%d\n",tag.c_str(),
                            c.intervals,c.steered,c.bounces,c.blends,c.explicitArcs);
                check(fx.painted(gen) && fx.painted(yard) && !fx.rejected(),"T07 pair used fallback");
                if (state=="weld" || state=="weld-outage" || state=="resumed") {
                    check(clock.welding(),"expected active weld");
                    check(c.arcs==1,"expected exactly one weld arc");
                    if (c.intervals || c.explicitArcs)
                        check(singleToolArc(c),"expected one measured or nozzle-directed weld");
                }
            };
            w.light={1,0}; capture("day");
            w.light={3,0}; capture("night");
            if (!face) {
                for (int slot:{0,1,3,4,5,7}) {
                    w.light={0,4,w.ticks-375*slot};
                    capture("sky-"+std::to_string(slot));
                    if (slot==1 || slot==3) {
                        f.prefs.lighting=lens::LightMode::dynamic;
                        capture("flat-"+std::to_string(slot));
                        f.prefs.lighting=lens::LightMode::shadows;
                    }
                }
                w.light={3,0};
                for (int sample:{1,5,8,13,24,38,53,59,60}) {
                    const double ticks=sample*12.5/30;
                    w.ticks=int(ticks);v.subTick=float(ticks-w.ticks);
                    capture("pulse-"+std::to_string(sample));
                }
                w.ticks=0;v.subTick=0;
                for (int scale:{1,2,3}) {
                    v.cam.zoom=float(scale);
                    capture("scale-"+std::to_string(scale));
                }
                std::vector<int> loads;
                for (int i=0;i<5;++i) loads.push_back(w.spawn(0,b::gatling,b::cell(30+2*i,10)));
                check(w.grid(0).brownout(),"review blackout");
                capture("outage");
                for (int id:loads) check(w.erase(id),"review grid restore");
                check(!w.grid(0).brownout(),"review power");
                capture("restored");
            }
            check(!w.order(yard,b::generator),"review construction");
            for (int i=0;i<80;++i) v.step();
            w.light={3,0};
            check(lens::YardClock::at(w,*w.get(yard),0).welding(),"review active weld");
            capture("weld");
            if (v.lighting7.counts().intervals) {
                w.light={0,4,w.ticks-375};
                capture("rig");
                if (!face) {
                    const auto frozen=std::make_unique<b::World>(w);
                    capture("rig-repeat");
                    for (int scale:{120,128,134,135,136,142,150,210,218,224,225,226,232,240,300}) {
                        v.cam.zoom=scale*.01f;
                        capture("lod-"+std::to_string(scale));
                        if (scale==135 || scale==225) check(v.lighting7.counts().blends>0,"tiers blended");
                    }
                    v.cam.zoom=3;
                    for (int dx=1;dx<=8;++dx) {
                        v.cam.x=dx/3.f;capture("pan-"+std::to_string(dx));
                    }
                    v.cam.x=0;capture("pan-reset");
                    check(*frozen==w,"zoom is visual only");
                    for (auto biome:lens::biomes) {
                        v.biome=biome;capture("floor-"+std::string(lens::terrainName(biome)));
                    }
                    v.biome=lens::Biome::grass;
                }
                w.light={3,0};
            }
            if (!face) {
                std::vector<int> loads;
                for (int i=0;i<5;++i) loads.push_back(w.spawn(0,b::gatling,b::cell(30+2*i,10)));
                check(w.grid(0).brownout(),"working outage");
                capture("weld-outage");
                for (int id:loads) check(w.erase(id),"working power restored");
            }
            const int credits=w.team[0].credits;
            w.team[0].credits=0;
            for (int i=0;i<9;++i) v.step();
            check(lens::YardClock::at(w,*w.get(yard),0).stalled,"review stalled");
            capture("stalled");
            check(!v.lighting7.counts().arcs,"no emission during credit stall");
            w.team[0].credits=credits;
            capture("resumed");
            if (v.lighting7.counts().intervals) {
                for (int i=0;i<7;++i) {
                    v.step();
                    capture("spark-"+std::to_string(i));
                }
            }
            w.get(gen)->hp=w.get(gen)->def().hp/3;
            w.get(yard)->hp=w.get(yard)->def().hp/3;
            capture("damaged");
            if (v.lighting7.counts().intervals) {
                for (int scale:{135,225}) {
                    v.cam.zoom=scale*.01f;
                    capture("damaged-lod-"+std::to_string(scale));
                    check(v.lighting7.counts().blends>=3,"damaged mechanics and base transition");
                }
                v.cam.zoom=3;
            }
            if (!face) {
                w.light={1,0};
                capture("damage-day");
                v.showArt=false;
                frame(f,r,(root/"temporary.png").string().c_str());
                check(!v.lighting7.surfaces(),"temporary graphics");
                v.showArt=true;
            }
            w.light={1,0};
            v.tab=3;v.choose(lens::damage);
            for (const int id:{gen,yard}) {
                auto* actor=w.get(id);
                actor->hp=1;v.apply(actor->pos);
                check(!w.get(id) && !w.effects.empty() && w.effects.back().damage==b::destroyed &&
                      w.effects.back().facing==face,"T07 wreck direction");
            }
            v.clearTool();v.tab=0;
            for (int tick=0;tick<15;++tick) v.step();
            frame(f,r,(root/("wreck-"+std::to_string(face*90)+".png")).string().c_str());
            check(!v.lighting7.rejected(),"T07 wreck material");
        }
        f.prefs.alwaysBars=true;
        // Time one actual generator and one working yard through the weld
        // interval. Separate warm frames from frames loading new layers.
        for (int pass=0;pass<5;++pass) {
            const int zoom=std::min(pass+1,3);
            const bool sunlit=pass>=3;
            f.prefs.lighting=pass==3?lens::LightMode::dynamic:lens::LightMode::shadows;
            v.reset(2);v.cam={0,0,float(zoom)};v.subTick=0;w.fog=0;
            w.light=sunlit?b::Daylight{0,4,-300}:b::Daylight{3,0};
            const int yard=w.spawn(0,b::hq,b::cell(2,2),0);
            check(yard && w.spawn(0,b::generator,b::cell(7,3),0) && !w.order(yard,b::generator),"pair load");
            std::vector<double> ms,decoding,warm;
            int decodes=0,preload=0;
            for (int i=0;i<144;++i) {
                const double tick=64+i*12.5/60;
                while (w.ticks<int(tick)) v.step();
                v.subTick=float(tick-int(tick));
                const auto start=SDL_GetTicksNS();
                f.draw(r);check(wi::basin::ui::YardSample::present(r),"pair present");
                const auto elapsed=(SDL_GetTicksNS()-start)/1e6;
                check(v.lighting7.surfaces()==2 && !v.lighting7.rejected(),"pair layers");
                if (sunlit) check((v.lighting7.counts().shade>0)==(pass==4),"moving sun mode");
                if (i<24) continue;
                const int n=v.lighting7.counts().decodes;
                ms.push_back(elapsed);decodes+=n;
                preload+=v.lighting7.counts().prefetched;
                (n?decoding:warm).push_back(elapsed);
            }
            auto median=[](std::vector<double>& samples) {
                std::sort(samples.begin(),samples.end());
                return samples.empty()?0.:samples[(samples.size()-1)/2];
            };
            const auto middle=median(ms);
            std::printf("TIMING pass=%d p99_ms=%.3f\n",pass,ms[118]);
            std::printf("%s zoom=%d frames=120 median_ms=%.2f p95_ms=%.2f max_ms=%.2f "
                        "decodes=%d loading=%d loading_ms=%.2f warm=%d warm_ms=%.2f preload=%d\n",
                        !sunlit?"DUO":pass==3?"MORNING":"CAST",zoom,middle,ms[113],ms.back(),decodes,int(decoding.size()),median(decoding),
                        int(warm.size()),median(warm),preload);
            if (pass==2) {
                f.prefs.alwaysBars=false;
                for (int sample:{475,476,477,478,479}) {
                    const double tick=sample*12.5/60;
                    while (w.ticks<int(tick)) v.step();
                    v.subTick=float(tick-int(tick));
                    const auto clock=lens::YardClock::at(w,*w.get(yard),v.subTick);
                    check(clock.work*2+clock.half==sample,"arc timing");
                    frame(f,r,(root/("pair-0-end-"+std::to_string(sample)+".png")).string().c_str());
                    std::printf("END sample=%d enabled=%d emitters=%d\n",sample,int(clock.welding()),
                                v.lighting7.counts().arcs);
                }
                f.prefs.alwaysBars=true;
            }
        }
    }
    // Keep all four footprints on screen at 150% and stagger queue starts.
    // This prevents cache-friendly lockstep from hiding animation load.
    if (gpu && !v.art.audio.empty() && std::filesystem::is_directory(v.art.audio.parent_path()/"relight"/"yard")) {
        v.reset(2);v.cam={0,0,1.5f};v.subTick=0;w.fog=0;
        f.prefs.lighting=lens::LightMode::shadows;
        w.light={0,4,-300};
        // The game allows one building order per side.
        w.team.resize(4);
        std::array<int,4> yards{};
        for (int i=0;i<4;++i) {
            w.team[i].credits=10000;
            yards[i]=w.spawn(i,b::hq,b::cell(1+i%2*5,1+i/2*5),i);
            check(yards[i]!=0,"staggered yard");
        }
        for (int id:yards) {
            check(!w.order(id,b::generator),"staggered production");
            for (int j=0;j<7;++j) v.step();
        }
        std::vector<double> ms;
        const int first=w.ticks;
        Uint64 sim=0,decode=0,upload=0,cast=0,particles=0,present=0;
        int layers=0;
        for (int i=0;i<264;++i) {
            const auto before=SDL_GetTicksNS();
            const double tick=first+i*12.5/60;
            while (w.ticks<int(tick)) v.step();
            v.subTick=float(tick-int(tick));
            const auto start=SDL_GetTicksNS();
            f.draw(r);
            const auto drawn=SDL_GetTicksNS();
            check(wi::basin::ui::YardSample::present(r),"staggered present");
            const auto end=SDL_GetTicksNS();
            if (i>=24) {
                ms.push_back((end-start)/1e6);
                const auto c=v.lighting7.counts();
                sim+=start-before;present+=end-drawn;decode+=c.decodeNS;layers+=c.decodes;
                upload+=c.uploadNS;cast+=c.castNS;particles+=c.particleNS;
            }
            if (i==263) frame(f,r,(root/"four-working.png").string().c_str());
            check(v.lighting7.surfaces()>=4 && !v.lighting7.rejected(),"staggered artwork");
        }
        std::sort(ms.begin(),ms.end());
        const double ns=ms.size()*1e6;
        std::printf("PROFILE mean_ms sim=%.3f read=%.3f upload=%.3f cast=%.3f particles=%.3f present=%.3f layers=%d\n",
                    sim/ns,decode/ns,upload/ns,cast/ns,particles/ns,present/ns,layers);
        std::printf("STAGGERED yards=4 zoom=150 frames=240 median_ms=%.2f p95_ms=%.2f p99_ms=%.2f max_ms=%.2f\n",
                    ms[119],ms[227],ms[237],ms.back());
    }
    for (int n:{0,500}) for (int mode:{1,2}) {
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
            f.draw(r);check(wi::basin::ui::YardSample::present(r),"T07 present");
            if (i>=24) ms.push_back((SDL_GetTicksNS()-start)/1e6);
        }
        std::sort(ms.begin(),ms.end());
        check(w.safe() && (!n || w.legs),"T07 safe field");
        std::printf("T07 scene=%s mode=%d frames=120 median_ms=%.2f p95_ms=%.2f max_ms=%.2f\n",
                    n?"convoy500":"yards4",mode,ms[59],ms[113],ms.back());
    }
}
