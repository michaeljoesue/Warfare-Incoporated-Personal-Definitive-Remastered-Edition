#include "front_audio.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cstdio>
#include <cstring>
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
void advance(Front& f,Word tick) {
    while (f.rate() && f.game.world.tick<tick) f.tick();
    check(f.game.world.tick==tick,"unexpected end");
}
}
// Synthetic pixels exercise the file contract without packaging personal art.
static void classicArtTest(SDL_Renderer* r,SDL_Texture* t,const std::filesystem::path& root) {
    namespace fs=std::filesystem;
    const auto dir=root/"art fixtures";
    check(fs::create_directory(dir),"art directory");
    const auto link=root/"classic-path.txt";
    const auto path=fs::absolute(dir).u8string();
    { std::ofstream out(link); out<<std::string(path.begin(),path.end())<<"\n"; }
    std::vector<fs::path> files;
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> png(
        SDL_CreateSurface(14,12,SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
    check(bool(png),"fixture surface");
    for (std::string name:{"ltank","HQ"}) {
        const bool tank=name=="ltank";
        const auto stem=name+".anir";
        files.push_back(dir/(stem+".txt"));
        std::ofstream out(files.back());
        for (int strip=0;strip<(tank?24:3);++strip) {
            const int n=tank?(strip<8?1:3):(strip<2?8:1);
            out<<"strip "<<strip<<" 'test' frames "<<n<<" delay 0\n";
            for (int i=0;i<n;++i) {
                out<<"  frame "<<i<<" bounds -7 -6 7 6 hold "<<i<<" special 0 0\n";
                files.push_back(dir/(stem+"_"+std::to_string(strip)+"_"+std::to_string(i)+".png"));
                const auto file=files.back().u8string();
                check(SDL_FillSurfaceRect(png.get(),nullptr,SDL_MapSurfaceRGB(png.get(),Uint8(40+strip),Uint8(200-i),100))
                      && SDL_SavePNG(png.get(),std::string(file.begin(),file.end()).c_str()),"fixture PNG");
            }
        }
    }
    Front app(root); choose(app,0); choose(app,0); app.draw(r,t);
    check(app.art.active() && app.menu().labels[3].find("73 FRAMES")!=std::string::npos,"frame set");
    choose(app,0); app.draw(r,t);
    auto pixel=[&] {
        const SDL_Rect area{int(x({4,4})),int(y({4,4})),1,1};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> sample(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
        Uint8 red=0,green=0,blue=0,alpha=0;
        check(sample && SDL_ReadSurfacePixel(sample.get(),0,0,&red,&green,&blue,&alpha),"read turret");
        return int(red);
    };
    check(pixel()==52,"east turret orientation");
    auto& w=app.game.world;
    w.units[0].aim={4,3}; w.units[0].fired=w.tick=4;
    w.base[0].hp=100; w.base[1].hp=0;
    app.draw(r,t);
    check(pixel()==48,"north turret orientation");
    namespace b=wi::basin;
    const auto icons=dir/"icons";
    check(fs::create_directory(icons),"fixture icons");
    const auto icon=icons/"ShortRangeInfantry.png";
    const auto iconName=icon.u8string();
    check(SDL_SavePNG(png.get(),std::string(iconName.begin(),iconName.end()).c_str()),"editor PNG");
    const auto smokeStrip=dir/"proc.anir.txt";
    { std::ofstream out(smokeStrip);
      out<<"strip 0 'test' frames 2 delay 0\n"
         <<"  frame 0 bounds 0 0 14 12 hold 0 special 0 0\n"
         <<"  frame 1 bounds 0 0 0 0 hold 5 special 0 0\n";
    }
    const auto firstPuff=dir/"proc.anir_0_0.png";
    std::filesystem::copy_file(icon,firstPuff);
    b::ui::Art fieldArt;
    fieldArt.load(r,root);
    check(fieldArt.types==4 && fieldArt.loaded==75 && fieldArt.blanks==1,"sandbox frame inventory");
    auto puffPixel=[&](int tick) {
        check(SDL_SetRenderDrawColor(r,7,8,9,255) && SDL_RenderClear(r),"clear timed fixture");
        check(fieldArt.show(r,b::processor,0,0,103,102,false,false,tick),"timed fixture");
        const SDL_Rect rect{105,105,1,1};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> sample(SDL_RenderReadPixels(r,&rect),SDL_DestroySurface);
        Uint8 red=0,green=0,blue=0,alpha=0;
        check(sample && SDL_ReadSurfacePixel(sample.get(),0,0,&red,&green,&blue,&alpha),"blank sample");
        return red;
    };
    check(puffPixel(0)!=7 && puffPixel(1)==7 && puffPixel(6)==7 && puffPixel(7)!=7,"timed blank");
    auto fieldWorld=b::World::start(1);
    const auto* tank=fieldWorld.get(fieldWorld.first(0,b::broadsword));
    check(tank && fieldArt.draw(r,*tank,fieldWorld,80,80) &&
          fieldArt.show(r,b::guard,40,0,115,115,false,true),"sandbox sprite draw");
    const auto docs=dir/"sequences",parts=docs/"sri",bitmap=parts/"piece.png";
    check(fs::create_directories(parts),"sequence directory");
    const SDL_Rect paint{0,0,6,12},neutral{6,0,6,12};
    const auto sequenceName=bitmap.u8string();
    check(SDL_FillSurfaceRect(png.get(),nullptr,SDL_MapSurfaceRGB(png.get(),255,0,255)) &&
          SDL_FillSurfaceRect(png.get(),&paint,SDL_MapSurfaceRGB(png.get(),0,116,232)) &&
          SDL_FillSurfaceRect(png.get(),&neutral,SDL_MapSurfaceRGB(png.get(),125,125,125)) &&
          SDL_SavePNG(png.get(),std::string(sequenceName.begin(),sequenceName.end()).c_str()),"team paint fixture");
    const auto doc=docs/"sri.amx";
    auto fixture=[&](const char* name) {
        std::ofstream out(doc);
        out<<R"(<a1:StripSet id="ref-1"><_x0030_ href="#ref-2"/></a1:StripSet>
<a1:Strip id="ref-2"><Name id="ref-9">jog 2</Name><DefHoldCount>1</DefHoldCount><FrameCount>1</FrameCount><_x0030_ href="#ref-3"/></a1:Strip>
<a1:Frame id="ref-3"><BitmapPlacers href="#ref-4"/><HoldCount>2</HoldCount></a1:Frame>
<a1:BitmapPlacerList id="ref-4"><_x0030_ href="#ref-5"/><_x0031_ href="#ref-6"/></a1:BitmapPlacerList>
<a1:BitmapPlacer id="ref-5"><Point><x>7</x><y>6</y></Point><XBitmap href="#ref-7"/></a1:BitmapPlacer>
<a1:BitmapPlacer id="ref-6"><Point><x>-9</x><y>6</y></Point><XBitmap href="#ref-7"/></a1:BitmapPlacer>
<a1:XBitmap id="ref-7"><FileName id="ref-8">sri\)"<<name<<"</FileName></a1:XBitmap>";
    };
    fixture("piece.png");
    b::ui::Art multi;
    multi.sequences(r,docs);
    check(multi.documents==1 && multi.images==1 && multi.frames==1 && multi.has(b::guard,18),"sequence references");
    const auto& layers=multi.strips.at(18).front();
    check(layers.x==-7 && layers.hold==4 && layers.overlays.size()==1 && layers.overlays.front().x==9,"layers and timing");
    check(SDL_SetRenderDrawColor(r,7,8,9,255) && SDL_RenderClear(r) &&
          multi.show(r,b::guard,18,0,120,116,false,false,3),"composed image");
    // Drawn four thirds up: 12 painted pixels cover 16 on the map.
    for (int sx:{115,135}) {
        const SDL_Rect rect{sx,112,1,1};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> snap(SDL_RenderReadPixels(r,&rect),SDL_DestroySurface);
        Uint8 red=0,g=0,b0=0,alpha=0;
        check(snap && SDL_ReadSurfacePixel(snap.get(),0,0,&red,&g,&b0,&alpha) && red!=7,"layer pixels");
    }
    check(multi.show(r,b::guard,18,0,120,150,true,false,3),"east paint composition");
    auto color=[&](int sx,int sy) {
        const SDL_Rect rect{sx,sy,1,1};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> snap(SDL_RenderReadPixels(r,&rect),SDL_DestroySurface);
        Uint8 r0=0,g=0,b0=0,alpha=0;
        check(snap && SDL_ReadSurfacePixel(snap.get(),0,0,&r0,&g,&b0,&alpha),"read team color");
        return int(r0)*65536+int(g)*256+b0;
    };
    for (int x0:{111,132}) {
        check(color(x0+2,112)==0x0074e8 && color(x0+2,146)==0xe82000,"team swatch");
        check(color(x0+10,112)==0x7d7d7d && color(x0+10,146)==0x7d7d7d,"neutral paint");
        check(color(x0+17,112)==0x070809 && color(x0+17,146)==0x070809,"transparent key");
    }
    fixture("../piece.png"); multi.sequences(r,docs);
    fixture("missing.png"); multi.sequences(r,docs);
    check(multi.documents==1 && multi.rejected==2 && multi.has(b::guard,18),"keep last complete sequence");
    {
        // One 2 x 2 picture, half of it team paint, drawn at two to one.
        const auto hd=dir/"hd"; check(fs::create_directory(hd),"HD directory");
        auto word=[](unsigned v,bool big){ std::string out;
            for (int i=0;i<4;++i) out+=char(v>>(big?24-8*i:8*i)&255); return out; };
        auto real=[&](float v){ unsigned n; std::memcpy(&n,&v,4); return word(n,false); };
        auto qoi=[&](std::initializer_list<std::array<int,4>> pixels) {
            std::string out="qoif"+word(2,true)+word(2,true)+std::string("\4\0",2);
            for (const auto& q:pixels) { out+='\xff'; for (int v:q) out+=char(v); }
            return out+std::string("\0\0\0\0\0\0\0\1",8);
        };
        const auto image=qoi({{0,116,232,255},{90,90,90,255},{0,116,232,255},{90,90,90,255}});
        const auto mask=qoi({{255,255,255,255},{0,0,0,255},{255,255,255,255},{0,0,0,255}});
        const auto pack="HDP1"+word(1,false)+"\4"+"a000"+real(0)+real(0)+real(.125f)+
            word(unsigned(image.size()),false)+image+word(unsigned(mask.size()),false)+mask;
        auto put=[&](const char* name,const std::string& data){ std::ofstream(hd/name,std::ios::binary)<<data; };
        put("demo.hdp",pack);
        put("manifest.txt","# note\nstrip\tsri.anir\tjog 2\tpics=demo/a\tn=1\nstrip\tsri.anir\tjog 3\tpics=demo/b\tn=1\nstrip\tsri.anir\tjog 4\tpics=../demo/a\tn=1\n");
        auto number=[](const std::string& doc,const std::string& strip){
            return doc=="sri.anir" && strip.starts_with("jog ")?16+strip.back()-'0':-1; };
        multi.hd.load(hd,number);
        check(multi.hd.packsRead==1 && multi.hd.pictures==1 && multi.hd.broken==2 && multi.hd.has(18) && !multi.hd.has(19),"HD manifest");
        check(multi.show(r,b::guard,18,0,200,200,0,false,0) && color(203,207)==0x0074e8 && color(212,207)==0x5a5a5a,"HD west");
        check(multi.show(r,b::guard,18,0,200,220,1,false,0) && color(203,227)==0xe82000 && color(212,227)==0x5a5a5a,"HD east");
        multi.sharp=false;
        check(multi.show(r,b::guard,18,0,200,240,0,false,0) && color(194,236)==0x0074e8 && color(202,236)==0x7d7d7d,"classic switch");
        multi.sharp=true;
        put("demo.hdp",pack.substr(0,pack.size()-9));
        multi.hd.load(hd,number);
        check(multi.hd.empty() && multi.show(r,b::guard,18,0,200,260,0,false,0),"truncated pack falls back");
        fs::remove_all(hd);
        std::printf("HD manifest=ok paint=ok mode=ok truncated=fallback\n");
    }
    {
        constexpr unsigned char packed[]{205, 200, 87, 14, 131, 32, 0, 0, 208, 171, 208, 88, 5, 71, 36, 109, 52, 90, 193, 133, 35, 16, 21, 112, 212, 81, 189, 255, 57, 218, 99, 244, 235, 37, 143, 149, 179, 144, 96, 86, 111, 89, 3, 86, 202, 14, 224, 31, 255, 89, 0, 82, 99, 89, 29, 30, 133, 197, 81, 83, 182, 81, 252, 40, 64, 207, 39, 127, 233, 70, 200, 9, 17, 246, 44, 247, 231, 38, 39, 200, 95, 113, 123, 31, 184, 182, 101, 213, 238, 137, 99, 135, 138, 4, 100, 140, 92, 63, 187, 122, 177, 60, 118, 189, 249, 186, 110, 150, 208, 184, 28, 230, 26, 136, 0, 165, 110, 169, 99, 225, 22, 155, 54, 189, 134, 225, 19, 155, 23, 204, 204, 237, 196, 50, 79, 5, 84, 92, 163, 174, 96, 83, 96, 0, 175, 193, 200, 103, 104, 63, 60, 17, 5, 217, 90, 68, 84, 7, 22, 12, 199, 60, 169, 206, 47};
        std::string text;
        for (int i=0;i<9;++i) text+="BASIN SOUND BANK / ";
        for (int i=0;i<160;++i) text+=char((i*i*7+i/3)%61+32);
        const std::string raw(reinterpret_cast<const char*>(packed),sizeof packed);
        check(inflate(raw,text.size())==text,"dynamic deflate");
        int refused=0;
        for (std::size_t n=0;n<raw.size();n+=7) {
            auto cut=raw; cut.resize(n);
            try { inflate(cut,text.size()); } catch (const std::exception&) { ++refused; }
            cut=raw; cut[n]^=0x55;
            try { if (inflate(cut,text.size())!=text) ++refused; } catch (const std::exception&) { ++refused; }
        }
        check(refused>=40,"damaged archive");
        std::printf("SOUND deflate=ok damaged=refused\n");
    }
    fs::remove(bitmap); fs::remove(parts); fs::remove(doc); fs::remove(docs);
    std::printf("PLAY sequences=ok layers=2 hold=4 pixels=ok partial=ok invalid=ok teams=ok alpha=ok\n");
    fs::remove(icon); fs::remove(icons); fs::remove(firstPuff); fs::remove(smokeStrip);
    const auto before=app.game;
    app.art.reset();
    fs::remove(files.back());
    app.draw(r,t);
    check(!app.art.active() && std::string(app.art.status())=="CHECK FILES" && app.game==before,"missing last frame");
    { std::ofstream out(files.back()); out<<"invalid"; }
    app.art.reset(); app.draw(r,t);
    check(!app.art.active() && app.game==before,"invalid PNG");
    fieldArt={}; fieldArt.load(r,root);
    check(fieldArt.loaded==72 && fieldArt.missing && fieldArt.draw(r,*tank,fieldWorld,65,65),"sandbox per-frame fallback");
    std::printf("BASIN art synthetic=75 blank=ok editor=ok partial=72 recovery=ok\n");
    for (const auto& file:files) fs::remove(file);
    fs::remove(dir); fs::remove(link);
    std::printf("SPRITES synthetic=73 anchor=ok east=ok north=ok missing=ok invalid=ok state=ok\n");
}
static void profilesUI(SDL_Renderer* r,SDL_Texture* t,const std::filesystem::path& root) {
    namespace fs=std::filesystem;
    for (const auto rule:{Rule::classic,Rule::modern}) {
        Front app(root);
        choose(app,0); choose(app,0);
        check(app.page==Page::setup && app.rule==Rule::classic,"default profile");
        if (rule==Rule::modern) choose(app,1);
        if (rule==Rule::classic) frame(app,r,t,"front-profiles.png");
        choose(app,3); check(!app.art.enabled,"disable art"); choose(app,3);
        choose(app,0);
        check(app.game.world.rule==rule && app.paused,"profile selection");
        key(app,SDLK_C);
        click(app,x(pump[0]),y(pump[0]),true);
        key(app,SDLK_SPACE);
        advance(app,473);
        frame(app,r,t,rule==Rule::classic?"front-classic.png":"front-modern.png");
        app.writeSlot(2);
        Front resume(root);
        choose(resume,1);
        check(resume.slots[2].find(rulesFor(rule).name)!=std::string::npos,"V3 profile preview");
        choose(resume,2);
        check(resume.rule==rule && resume.paused && resume.game==app.game,"profile load");
        key(resume,SDLK_SPACE);
        advance(resume,1080); advance(app,1080);
        check(app.game==resume.game && resume.game.world.base[0].built==1,"profile resume");
        const auto end=resume.game;
        key(resume,SDLK_F5);
        for (int i=0;i<1200 && resume.tape;++i) resume.tick();
        check(!resume.tape && resume.note=="REPLAY VERIFIED" && resume.game==end,"profile tape");
        key(resume,SDLK_ESCAPE); choose(resume,5); choose(resume,0);
        check(resume.game.world.rule==rule && !resume.game.world.tick && resume.paused,"profile restart");
        fs::remove(root/"crossing-3.sav");
        std::printf("PROFILES UI %s saved=473 continued=1080 replay=ok restart=ok\n",rulesFor(rule).name);
    }
    classicArtTest(r,t,root);
}
static void sandboxCheck(SDL_Renderer* r,SDL_Texture* t,const std::filesystem::path& root,
                         const wi::basin::ui::Art* library=nullptr) {
    namespace b=wi::basin;
    Front f(root);
    choose(f,0); choose(f,2);
    check(f.page==Page::sandbox && f.field && !f.rate(),"sandbox menu");
    auto& v=*f.field;
    if (library) v.art=*library;
    auto& w=v.world;
    auto panelTab=[&](int n){ click(f,1090.f+n*69,103); };
    auto item=[&](int n){ click(f,1135.f+172*(n%2),158.f+58*(n/2)); };
    auto point=[&](int x,int y,bool right=false){ click(f,40.f+x*32,108.f+y*32,right); };
    auto image=[&](const char* path){
        const auto before=w; v.until=0;
        const auto output=library?(root/path).string():std::string(path);
        frame(f,r,t,output.c_str()); check(w==before,"basin render");
    };
    image("front-basin.png");
    check(w.ore[b::cell(8,3)] && w.ore[b::cell(55,60)] && w.rock[b::cell(15,5)],"map resources");
    check(w.grid(0).storage==8000 && w.grid(1).storage==8000 && w.first(0,b::replicator),"outposts");
    panelTab(1); item(1);
    check(!w.get(w.first(0,b::hrc))->n,"tech lock");
    item(0); check(v.focus() && v.focus()->kind==b::hrc && v.focus()->n==1,"queue guard");
    point(12,12,true); check(v.focus()->rally==b::cell(12,12),"rally");
    panelTab(2); item(0);
    check(v.focus()->kind==b::lab && v.focus()->n==1,"research");
    key(f,SDLK_PERIOD); check(w.ticks==1,"single step");
    key(f,SDLK_SPACE); for (int i=0;i<600;++i) f.tick();
    key(f,SDLK_SPACE);
    check(w.ticks==126 && v.focus()->paid==378 && !w.get(w.first(0,b::hrc))->work,"research clock");
    image("front-research.png");
    key(f,SDLK_F6); const auto saved=w;
    key(f,SDLK_SPACE); for (int i=0;i<1800;++i) f.tick();
    check(w.team[0].tech==1 && w.first(0,b::guard),"upgrade complete");
    key(f,SDLK_F6); const auto later=w;
    key(f,SDLK_F5);
    check(bool(v.playback),"replay starts");
    for (int i=0;i<3600 && v.playback;++i) f.tick();
    check(v.paused && v.replayOk && !v.playback && w==later,"non-destructive replay");
    std::printf("FIELD replay=ok unchanged=ok clock=%d\n",w.ticks);
    key(f,SDLK_F9,SDL_KMOD_SHIFT); check(w==saved && v.paused,"sandbox backup");
    key(f,SDLK_F9); check(w==later && v.paused,"sandbox load");
    {
        // Exercise filename precedence in the private test folder. The model
        // tests separately cover decoding actual V1, V2 and V3 data.
        namespace fs=std::filesystem;
        const auto current=root/"basin-v5.sav",backup=root/"basin-v5.sav.bak";
        const auto first=root/"basin-v1.sav",second=root/"basin-v2.sav.bak",third=root/"basin-v3.sav";
        fs::rename(current,first);
        fs::rename(backup,second);
        fs::copy_file(second,third);
        key(f,SDLK_F9); check(w==saved,"prefer V3 over V1 filename");
        fs::remove(third);
        key(f,SDLK_F9); check(w==later,"old primary filename");
        key(f,SDLK_F9,SDL_KMOD_SHIFT); check(w==saved,"independent backup lookup");
        std::ofstream(current)<<"broken";
        key(f,SDLK_F9);
        check(w==saved && v.message=="SLOT MISSING OR INVALID","never mask corrupt current save");
        fs::remove(current);
        fs::rename(first,current);
        fs::rename(second,backup);
        key(f,SDLK_F9); check(w==later && v.paused,"restore current slot");
        std::printf("SLOTS precedence=ok backup=ok damaged=preserved\n");
    }
    key(f,SDLK_F4); check(w.fog==2 && !w.visible(0,b::cell(58,51)),"original fog");
    key(f,SDLK_F4); check(w.fog==1 && !w.visible(0,b::cell(58,51)),"modern fog");
    key(f,SDLK_F4); check(!w.fog,"reveal switch");
    key(f,SDLK_F2); check(v.side==1,"swap side");
    check(v.leftCol==32 && v.topRow==40,"east base camera");
    click(f,1082,449);
    check(v.leftCol==0 && v.topRow==0,"minimap pan");
    panelTab(3); item(7); point(20,16); point(20,16,true);
    check(w.at(b::cell(20,16)) && w.get(w.at(b::cell(20,16)))->kind==b::hydra,"lab unit");
    key(f,SDLK_1,SDL_KMOD_CTRL); key(f,SDLK_A); key(f,SDLK_1);
    check(v.selected.size()==1 && v.focus()->kind==b::hydra,"lab group");
    point(19,16,true);
    check(v.focus()->action==b::travel,"lab move");
    click(f,1350,556); click(f,1350,556); item(3); point(20,13); point(20,13,true);
    check(w.first(1,b::gatling)!=0,"spawn page three");
    image("front-spawn.png");
    panelTab(4); item(7); key(f,SDLK_RETURN);
    check(w.first(0,b::hq) && !w.first(0,b::generator) && !v.side,"HQ reset");
    panelTab(0); item(0); point(1,6); check(w.get(w.first(0,b::hq))->site,"reserve");
    key(f,SDLK_SPACE); for (int i=0;i<610;++i) f.tick(); key(f,SDLK_SPACE);
    check(w.first(0,b::generator)!=0,"finish generator");
    item(1); point(4,6); key(f,SDLK_SPACE); for (int i=0;i<1620;++i) f.tick(); key(f,SDLK_SPACE);
    check(w.first(0,b::bullpup)!=0,"built miner");
    panelTab(4); item(0); point(10,10); point(10,10,true);
    check(w.ore[b::cell(10,10)]==50,"place ore");
    key(f,SDLK_TAB); key(f,SDLK_TAB);
    key(f,SDLK_SPACE);
    for (int i=0;i<3200 && !w.receipts;++i) f.tick();
    key(f,SDLK_SPACE);
    const auto* miner=w.get(w.first(0,b::bullpup));
    check(miner && miner->service==b::dockIn && w.docked(miner->home)==miner->id && w.receipts,"dock event");
    image("front-unload.png");
    std::printf("FIELD dock=unloading cash=credited live=ok\n");
    key(f,SDLK_F1); image("front-basin-guide.png"); key(f,SDLK_F1);
    item(9); key(f,SDLK_RETURN);
    check(!w.first(0,b::hq) && !w.grid(1).mobiles,"empty reset");
    panelTab(3); item(6); point(4,8); point(4,8,true); point(27,8,true);
    const int runner=w.first(0,b::broadsword);
    check(runner && w.get(runner)->goal==b::cell(27,8),"straight drive");
    key(f,SDLK_SPACE);
    float previous=0;
    int samples=0,pixels=0;
    // Deliberately offset frames from the simulation by half a 60 Hz tick.
    Uint64 debt=500000000;
    for (int frameNo=1;frameNo<=215;++frameNo) {
        debt+=1000000000;
        while (f.consumeTime(debt)) {}
        if (!w.ticks) continue;
        f.fraction=float(debt)/1000000000.f;
        const auto* unit=w.get(runner);
        if (!(frameNo%12)) f.draw(r,t); else v.present(f.fraction);
        const auto pos=v.point(*unit);
        if (previous) {
            check(pos.x>previous && pos.x-previous<.46f,"frame stall or jump");
            if (frameNo>=16)
                check(std::abs((pos.x-previous)-5.f/12)<.0001f,"uneven frame pacing");
            ++samples;
        }
        previous=pos.x;
        if (!(frameNo%12)) {
            // The left edge of the actual health bar follows the sprite.
            const SDL_Rect rect{int(pos.x)-14,int(pos.y)-18,2,1};
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> strip(SDL_RenderReadPixels(r,&rect),SDL_DestroySurface);
            auto teal=[&](int i) {
                Uint8 red=0,green=0,blue=0,alpha=0;
                check(strip && SDL_ReadSurfacePixel(strip.get(),i,0,&red,&green,&blue,&alpha),"health pixels");
                return red==0x63 && green==0xe4 && blue==0xc6;
            };
            check(!teal(0) && teal(1),"rendered vehicle position");
            ++pixels;
        }
    }
    check(samples==210 && pixels==17,"frame sample coverage");
    key(f,SDLK_SPACE);
    const auto* car=w.get(runner);
    const auto here=v.point(*car);
    const int oldX=b::col(car->pos);
    f.fraction=.99f; f.draw(r,t);
    check(v.point(*car).x==here.x && here.x>40+oldX*32+16,"paused between cells");
    point(oldX,8); check(!v.focus(),"ghost at reserved cell");
    click(f,here.x,here.y); check(v.focus()==car,"moving pick");
    point(24,10,true); check(car->goal==b::cell(24,10),"retarget picked car");
    key(f,SDLK_F5);
    for (int i=0;i<300 && v.playback;++i) f.tick();
    check(!v.playback && v.replayOk,"sub-tick pick in replay");
    std::printf("CRUISE UI frames=%d pixels=%d pause=ok pick=ok replay=ok\n",samples,pixels);
    key(f,SDLK_G); point(13,8);
    check(car->action==b::defend,"guard tool");
    key(f,SDLK_P); point(19,8);
    check(car->action==b::patrol,"patrol tool");
    key(f,SDLK_SPACE); key(f,SDLK_F7);
    const auto frozen=w.ticks;
    f.draw(r,t); f.tick();
    check(v.report && !v.rate() && w.ticks==frozen,"report frozen");
    key(f,SDLK_F7); check(!v.report && v.rate(),"return from report");
    key(f,SDLK_SPACE);
    std::printf("PLAY UI guard=ok patrol=ok report=ok\n");
    // Start again from the menu. No simulation edits, free placement,
    // resources, vision toggles, direct commands or developer hotkeys.
    panelTab(4); item(7); key(f,SDLK_RETURN);
    auto advanceBy=[&](int ticks) {
        const int target=w.ticks+ticks;
        check(v.paused,"match expected pause");
        key(f,SDLK_SPACE);
        for (int i=0;i<ticks*5+10 && w.ticks<target && f.rate();++i) f.tick();
        if (f.rate()) key(f,SDLK_SPACE);
        check(w.ticks==target || w.result,"clock in match");
    };
    auto afford=[&](int kind) {
        for (int k=0;k<110 && w.team[0].credits<b::cost(kind);++k) advanceBy(25);
        check(w.team[0].credits>=b::cost(kind),"mining income in match");
    };
    auto build=[&](int pageIndex,int kind,int x0,int y0) {
        afford(kind); panelTab(0); item(pageIndex); point(x0,y0);
        const int site=w.at(b::cell(x0,y0));
        check(site && w.get(site)->builder && w.get(site)->kind==kind,"site in match");
        advanceBy(b::duration(kind));
        check(w.get(site)->ready(),"complete in match");
    };
    build(0,b::generator,1,6);
    build(1,b::processor,4,6);
    build(2,b::hrc,8,8);
    panelTab(1); item(0); point(13,10,true); advanceBy(500);
    check(w.first(0,b::guard) && w.get(w.first(0,b::guard))->pos==b::cell(13,10) &&
          w.receipts && w.fog && !w.visible(0,b::cell(58,51)),"earned and rallied");
    build(3,b::vts,4,12);
    build(0,b::generator,1,13);
    build(5,b::lab,9,12);
    afford(b::count+1); panelTab(2); item(1); advanceBy(b::duration(b::count+1));
    check(w.team[0].tech==2,"upgrade in match");
    afford(b::cyclops); panelTab(1); item(7); advanceBy(b::duration(b::cyclops));
    check(w.first(0,b::cyclops)!=0,"artillery in match");
    const int gun=w.get(w.first(0,b::cyclops))->pos;
    point(b::col(gun),b::row(gun)); key(f,SDLK_F);
    click(f,1082+56*2,449+51*2,true);
    check(v.focus() && v.focus()->action==b::sweep,"minimap advance in match");
    advanceBy(125);
    click(f,1082+57*2,449+51*2);
    // Advancing artillery leaves buildings alone until told otherwise.
    for (int i=0;i<200 && !w.seen(0,*w.get(w.first(1,b::hq)));++i) advanceBy(25);
    check(!w.result && w.seen(0,*w.get(w.first(1,b::hq))),"HQ sighted in match");
    click(f,1082+59*2,449+52*2,true);
    check(v.focus() && v.focus()->action==b::attack,"siege order in match");
    if (library) {
        for (int i=0;i<900 && !w.get(w.first(0,b::cyclops))->delay;++i) advanceBy(1);
        advanceBy(3); image("front-siege.png");
    }
    advanceBy(5000);
    check(w.result==1 && !w.first(1,b::hq) && w.team[0].trained==2 && w.team[0].builtCount==6 &&
          w.team[0].kills==1 && w.safe(),"victory in match");
    image("front-field-win.png");
    key(f,SDLK_F7); image("front-field-report.png"); key(f,SDLK_F7);
    const auto victory=w;
    key(f,SDLK_F5);
    check(bool(v.playback),"full match replay start");
    for (int n=0;n<(w.ticks+2)*5 && v.playback;++n) f.tick();
    check(v.replayOk && !v.playback && w==victory,"full match replay");
    key(f,SDLK_F6); key(f,SDLK_F9);
    check(w==victory && v.paused,"save victory and stats");
    std::printf("PLAY match=west buildings=6 trained=2 credits=%d ticks=%d replay=ok restore=ok\n",
                w.team[0].delivered,w.ticks);
    key(f,SDLK_ESCAPE); key(f,SDLK_RETURN);
    check(f.page==Page::play && !f.field,"exit");
    for (auto name:{"basin-v5.sav","basin-v5.sav.bak"}) std::filesystem::remove(root/name);
    std::printf("BASIN UI menu=ok layouts=3 queue=ok tech=ok sides=ok groups=ok terrain=ok save=ok backup=ok exit=ok\n");
}
// Set pieces with every unit, building and effect, in both picture sets.
static void gallery(SDL_Renderer* r,SDL_Texture* t,const std::filesystem::path& root,const wi::basin::ui::Art& art) {
    namespace b=wi::basin;
    Front f(root);
    choose(f,0); choose(f,2);
    auto& v=*f.field; v.art=art; v.art.sharp=true;
    auto& w=v.world;
    auto shot=[&](const std::string& name,int left,int top) {
        v.leftCol=left; v.topRow=top; v.until=0;
        for (bool hd:{true,false}) {
            v.art.sharp=hd;
            frame(f,r,t,(root/(name+(hd?"-hd.png":"-classic.png"))).string().c_str());
        }
        v.art.sharp=true;
    };
    // A parade of everything, west in the upper half and east below.
    w=b::World::start(2); w.fog=0;
    for (int s=0;s<2;++s) {
        const int top=1+s*12;
        int x=1,y=top,tall=0;
        for (int k=0;k<b::count;++k) {
            if (b::portable(k)) continue;
            if (x+b::spec[k].w>31) { x=1; y+=tall+1; tall=0; }
            check(w.spawn(s,k,b::cell(x,y)),"gallery building");
            x+=b::spec[k].w+1; tall=std::max<int>(tall,b::spec[k].h);
        }
        x=1;
        for (int k=0;k<b::count;++k) if (b::portable(k)) {
            check(w.spawn(s,k,b::cell(x,top+10)),"gallery unit"); x+=2;
        }
    }
    shot("gallery-parade",0,0);
    // A pitched battle of two mixed groups.
    w=b::World::start(2); w.fog=0;
    const int mixed[]{b::guard,b::trooper,b::raider,b::eagle,b::broadsword,b::hydra,b::liberator,b::cyclops};
    for (int s=0;s<2;++s) for (int i=0;i<24;++i) {
        const int id=w.spawn(s,mixed[i%8],b::cell(s?26-i/8*2:4+i/8*2,4+(i%8)*2));
        if (id) w.direct(id,b::cell(s?4:26,4+(i%8)*2),false,true);
    }
    for (int n:{70,130,170,230}) {
        while (w.ticks<n) w.step();
        shot("gallery-battle-"+std::to_string(n),0,0);
    }
    // Docking, a site under way and a damaged base.
    w=b::World::start(1); w.fog=2;
    for (int n=0;n<700;++n) {
        const auto* m=w.get(w.first(0,b::bullpup));
        if (m && m->service==b::dockIn) break;
        w.step();
    }
    shot("gallery-dock-in",0,0);
    for (int n=0;n<30;++n) w.step();
    if (auto* a=w.get(w.first(0,b::hrc))) a->hp=a->def().hp/4;
    check(!w.order(w.first(0,b::hq),b::generator,b::cell(1,9)),"gallery site");
    for (int n=0;n<40;++n) w.step();
    shot("gallery-base",0,0);
}
void reviewField(SDL_Renderer* r,SDL_Texture* t,const wi::basin::ui::Art& art) {
    const auto root=std::filesystem::path("Field-review-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"new isolated review folder");
    sandboxCheck(r,t,root,&art);
    gallery(r,t,root,art);
    std::printf("LIBRARY review=%s\n",root.string().c_str());
}
void smoke(SDL_Renderer* r,SDL_Texture* t) {
    const auto root=std::filesystem::path("copper-trial-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"isolated data");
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
    choose(f,0); choose(f,1); choose(f,1); choose(f,0);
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
    choose(modern,0); choose(modern,0); choose(modern,1); choose(modern,1); choose(modern,1); choose(modern,0);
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
    choose(full,0); choose(full,0); choose(full,1); choose(full,1); choose(full,1); choose(full,0);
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
    choose(loaded,1); choose(loaded,2);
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
    std::printf("COPPER drive window restored=87 win=%u replay=ok restart=ok\n",end.world.tick);
    std::printf("COPPER display mapping=ok damaged=preserved reloads=10 selection=ok\n");
    std::printf("COPPER devices remap=ok groups=ok video=ok rollback=ok mixer=ok pan=ok drive=ok\n");
    for (auto file:{"crossing-2.sav","front.ini","crossing-1.sav","crossing-1.sav.bak"}) std::filesystem::remove(root/file);
    profilesUI(r,t,root);
    sandboxCheck(r,t,root);
    std::filesystem::remove(root);
    std::printf("COPPER UI play=ok prefs=ok groups=ok backup=ok reload=ok win=%u replay=ok loss=ok quit=ok\n",victory.world.tick);
}
}
