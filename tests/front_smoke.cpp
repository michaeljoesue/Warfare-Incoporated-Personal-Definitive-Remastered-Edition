#include "front_audio.hpp"
#include "yard.hpp"
#include <chrono>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
namespace wi::ui {
namespace {
void check(bool ok,const char* reason) { if (!ok) throw std::runtime_error(reason); }
void key(Front& f,SDL_Keycode k,SDL_Keymod mod=SDL_KMOD_NONE) {
    SDL_Event e{}; e.type=SDL_EVENT_KEY_DOWN; e.key.key=k; e.key.mod=mod; f.event(e);
}
void turnWheel(Front& f,float steps,bool flipped=false) {
    SDL_Event e{}; e.type=SDL_EVENT_MOUSE_WHEEL; e.wheel.y=steps;
    e.wheel.direction=flipped?SDL_MOUSEWHEEL_FLIPPED:SDL_MOUSEWHEEL_NORMAL;
    f.event(e);
}
void click(Front& f,float u,float v,bool right=false) {
    SDL_Event e{}; e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button=right?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT;
    e.button.x=u; e.button.y=v; e.button.clicks=1; f.event(e);
    e.type=SDL_EVENT_MOUSE_BUTTON_UP; f.event(e);
}
void choose(Front& f,int i) {
    if (f.page==Page::skirmish) {
        const auto b=f.lobbyRect(i);
        click(f,b.x+b.w/2+std::floor((f.screen.w-1440)/2),b.y+b.h/2+std::floor((f.screen.h-900)/2));
    } else click(f,mx+32,my+i*pitch+20);
}
void frame(Front& f,SDL_Renderer* r,const char* name) {
    f.until=0;
    f.draw(r);
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> img(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
    check(img && img->w==1440 && SDL_SavePNG(img.get(),name) && SDL_RenderPresent(r),"front screenshot");
}
}
// Exercise the same three landscapes in the asset-free cloud build.
// Each building answers with its own name from the original sound list, and
// stays silent where the original is.
static void structureSoundTest() {
    using namespace wi::basin; using wi::basin::ui::structureSound;
    check(structureSound(hq,"Select")=="HeadquartersSelect" && structureSound(hrc,"Damaged")=="HumanResourceCenterDamaged" &&
          structureSound(processor,"Repair")=="GalaxiteProcessorRepair" && structureSound(generator,"AbortRepair")=="ReactorAbortRepair" &&
          structureSound(gatling,"Destroyed")=="MachineGunTowerDestroyed" &&
          structureSound(vts,"Repair")=="VehicleTransportStationRepair" &&
          structureSound(warehouse,"Destroyed")=="GalaxiteWarehouseDestroyed" && structureSound(gatling,"Select")=="MachineGunTowerSelect" &&
          structureSound(rocket,"Damaged")=="RocketTowerDamaged","building sound names");
    check(structureSound(wall,"Destroyed")=="MachineGunTowerDestroyed" && structureSound(wall,"Select").empty() &&
          structureSound(wall,"Damaged").empty() && structureSound(eagle,"Select").empty(),"silent building sounds");
}
static void terrainTest(SDL_Renderer* r) {
    namespace b=wi::basin;
    b::World field;
    b::ui::Terrain surface;
    const SDL_FRect area{0,0,512,512};
    const int p=b::cell(10,10),q=b::cell(11,10);
    check(field.landscape(q,'~'),"river setup");
    auto probe=[&](auto biome,SDL_FRect view=SDL_FRect{}) {
        check(SDL_SetRenderDrawColor(r,0,0,0,255) && SDL_RenderClear(r),"clear ground");
        check(surface.draw(r,field,area,biome,view),"terrain draw");
        SDL_Rect box{80,80,8,8};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> sample(SDL_RenderReadPixels(r,&box),SDL_DestroySurface);
        check(bool(sample),"terrain readback");
        Uint32 sum=0;
        for (int j=0;j<8;++j) for (int i=0;i<8;++i) {
            Uint8 red,g,blue,a;
            check(SDL_ReadSurfacePixel(sample.get(),i,j,&red,&g,&blue,&a),"terrain pixel");
            sum=sum*31+red*65536u+g*256u+blue;
        }
        return sum;
    };
    Uint32 values[3]{};
    for (auto biome:b::ui::biomes) {
        const auto before=field;
        const auto base=probe(biome);
        check(probe(biome,{79.5f,79.5f,9,9})==base,"visible tiles match the complete map");
        values[int(biome)]=base;
        const auto plain=surface.color(biome,p);
        check(field==before && plain && surface.color(biome,q)!=plain,"terrain touched field");
        check(field.landscape(p,'#') && probe(biome)!=base && surface.color(biome,p)!=plain,"cliff edit");
        check(field.landscape(p,'+') && probe(biome)!=base && surface.color(biome,p)!=plain,"road edit");
        const int bend=b::offset(p,-1,-1);
        const auto disconnected=probe(biome);
        check(field.landscape(bend,'+') && probe(biome)!=disconnected,"join diagonal road across corner");
        check(field.landscape(bend,'.') && probe(biome)==disconnected,"remove diagonal road");
        check(field.landscape(p,'.') && probe(biome)==base,"restore terrain");
        check(field.landscape(q,'=') && probe(biome) && surface.color(biome,q)==0xe1be78,"bridge deck");
        check(field.landscape(q,'~') && probe(biome)==base,"restore riverbank");
    }
    check(values[0]!=values[1] && values[0]!=values[2] && values[1]!=values[2],"distinct ground pixels");
    // Keep the same texture alive through an off-centre scaled draw, a
    // map swap and a small edit. Exercise the actual software update path.
    const auto outposts=b::World::start(1);
    for (auto biome:b::ui::biomes) {
        const auto index=int(biome);
        for (int pass=0;pass<2;++pass) {
            check(SDL_SetRenderScale(r,2,2),"terrain scale");
            const SDL_Rect clip{12,46,514,354};
            check(SDL_SetRenderClipRect(r,&clip),"terrain viewport");
            check(surface.draw(r,outposts,{12,-82,2048,2048},biome,{12,46,512,352}) &&
                  SDL_RenderPresent(r),"draw cropped base");
            check(SDL_SetRenderClipRect(r,nullptr) && SDL_SetRenderScale(r,1,1),"restore presentation");
            check(probe(biome)==values[index],"restore empty map");
            check(field.landscape(p,'#') && probe(biome)!=values[index] &&
                  field.landscape(p,'.') && probe(biome)==values[index],"subregion after clipped draw");
        }
    }
    std::printf("TERRAIN redraw=outposts+empty+edit clipped=ok biomes=3\n");
    std::printf("TERRAIN procedural=grass+snow+desert pixels=distinct brush=ok world=unchanged\n");
}
// Synthetic pixels exercise the file contract without packaging personal art.
static void artTest(SDL_Renderer* r,const std::filesystem::path& root) {
    namespace fs=std::filesystem;
    const auto dir=fs::absolute(root/"art fixtures"/"assets");
    const auto classic=dir/"classic";
    check(fs::create_directories(classic),"art directory");
    std::vector<fs::path> files;
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> png(
        SDL_CreateSurface(14,12,SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
    check(bool(png),"fixture surface");
    for (std::string name:{"ltank","Warehouse"}) {
        const bool tank=name=="ltank";
        const auto stem=name+".anir";
        files.push_back(classic/(stem+".txt"));
        std::ofstream out(files.back());
        for (int strip=0;strip<(tank?24:3);++strip) {
            const int n=tank?(strip<8?1:3):(strip<2?8:1);
            out<<"strip "<<strip<<" 'test' frames "<<n<<" delay 0\n";
            for (int i=0;i<n;++i) {
                out<<"  frame "<<i<<" bounds -7 -6 7 6 hold "<<i<<" special 0 0\n";
                files.push_back(classic/(stem+"_"+std::to_string(strip)+"_"+std::to_string(i)+".png"));
                const auto file=files.back().u8string();
                check(SDL_FillSurfaceRect(png.get(),nullptr,SDL_MapSurfaceRGB(png.get(),Uint8(40+strip),Uint8(200-i),100))
                      && SDL_SavePNG(png.get(),std::string(file.begin(),file.end()).c_str()),"fixture PNG");
            }
        }
    }
    namespace b=wi::basin;
    const auto icons=dir/"icons";
    check(fs::create_directory(icons),"fixture icons");
    const auto icon=icons/"ShortRangeInfantry.png";
    const auto iconName=icon.u8string();
    check(SDL_SavePNG(png.get(),std::string(iconName.begin(),iconName.end()).c_str()),"editor PNG");
    const auto smokeStrip=classic/"proc.anir.txt";
    { std::ofstream out(smokeStrip);
      out<<"strip 0 'test' frames 2 delay 0\n"
         <<"  frame 0 bounds 0 0 14 12 hold 0 special 0 0\n"
         <<"  frame 1 bounds 0 0 0 0 hold 5 special 0 0\n";
    }
    const auto firstPuff=classic/"proc.anir_0_0.png";
    std::filesystem::copy_file(icon,firstPuff);
    // Even a legacy directory containing ore images must not install them.
    for (auto name:{"Galaxite1a.png","Galaxite2b.png","Galaxite3c.png"})
        fs::copy_file(icon,icons/name);
    // A stale installation must never resurrect a retired portrait or strip.
    for (auto old:{"HQ","HRC","Reactor"}) {
        auto path=classic/(std::string(old)+".anir.txt");
        fs::copy_file(smokeStrip,path);
        fs::copy_file(icon,classic/(std::string(old)+".anir_0_0.png"));
    }
    b::ui::Art fieldArt;
    fieldArt.loadFrom(r,dir);
    for (int tier=0;tier<3;++tier) for (int variant=0;variant<3;++variant)
        check(!fieldArt.has(b::count+tier,40+variant),"legacy ore sprite imported");
    for (auto name:{"Galaxite1a.png","Galaxite2b.png","Galaxite3c.png"}) fs::remove(icons/name);
    // The three temporary menu entries are distinct even in an asset-free build.
    std::vector<Uint32> portraits;
    for (int k:{b::hq,b::hrc,b::generator}) for (int side=0;side<b::maxSides;++side) {
        check(SDL_SetRenderDrawColor(r,0,0,0,255) && SDL_RenderClear(r) &&
              !fieldArt.has(k,0) && fieldArt.portrait(r,k,35,35,side),"temporary structure portrait");
        const SDL_Rect box{20,20,30,30};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> iconPixels(SDL_RenderReadPixels(r,&box),SDL_DestroySurface);
        Uint32 sum=0;
        for (int j=0;j<30;++j) for (int i=0;i<30;++i) {
            Uint8 red{},green{},blue{},alpha{};
            check(iconPixels && SDL_ReadSurfacePixel(iconPixels.get(),i,j,&red,&green,&blue,&alpha),"menu pixel");
            sum=sum*31+red*65536u+green*256u+blue;
        }
        check(sum && std::find(portraits.begin(),portraits.end(),sum)==portraits.end(),"missing or duplicate menu art");
        portraits.push_back(sum);
    }
    for (auto old:{"HQ","HRC","Reactor"}) {
        fs::remove(classic/(std::string(old)+".anir.txt"));
        fs::remove(classic/(std::string(old)+".anir_0_0.png"));
    }
    check(fieldArt.audio==dir/"sounds" && fieldArt.cues==dir/"all.sfx","bundled sound paths");
    {
        std::ofstream cues(fieldArt.cues);
        cues<<"ksfxGood\nOk.WAV\nksfxOutside\n../external.wav\nksfxDrive\nF:\\other.wav\n";
        cues.close();
        SoundBank bank;
        bank.open(fieldArt.audio,fieldArt.cues);
        check(bank.names()==1,"sound cues must name a bundled file");
        fs::remove(fieldArt.cues);
    }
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
    const SDL_Rect darkTrim{0,6,12,3},shadowKey{0,9,12,3};
    const auto sequenceName=bitmap.u8string();
    check(SDL_FillSurfaceRect(png.get(),nullptr,SDL_MapSurfaceRGB(png.get(),255,0,255)) &&
          SDL_FillSurfaceRect(png.get(),&paint,SDL_MapSurfaceRGB(png.get(),0,116,232)) &&
          SDL_FillSurfaceRect(png.get(),&neutral,SDL_MapSurfaceRGB(png.get(),125,125,125)) &&
          SDL_FillSurfaceRect(png.get(),&darkTrim,SDL_MapSurfaceRGB(png.get(),12,16,20)) &&
          SDL_FillSurfaceRect(png.get(),&shadowKey,SDL_MapSurfaceRGB(png.get(),156,212,248)) &&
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
    check(multi.documents==1 && !multi.completeSequences() && multi.images==1 && multi.frames==1 &&
          multi.has(b::guard,18),"sequence references");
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
    check(multi.show(r,b::guard,18,0,120,184,2,false,3) &&
          multi.show(r,b::guard,18,0,120,218,3,false,3),"gold and violet paint composition");
    auto color=[&](int sx,int sy) {
        const SDL_Rect rect{sx,sy,1,1};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> snap(SDL_RenderReadPixels(r,&rect),SDL_DestroySurface);
        Uint8 r0=0,g=0,b0=0,alpha=0;
        check(snap && SDL_ReadSurfacePixel(snap.get(),0,0,&r0,&g,&b0,&alpha),"read team color");
        return int(r0)*65536+int(g)*256+b0;
    };
    for (int x0:{111,132}) {
        check(color(x0+2,112)==0x0074e8 && color(x0+2,146)==0xe82000,"team swatch");
        check(color(x0+2,180)==0xf6b612 && color(x0+2,214)==0xbb62ff,"four team swatches");
        check(color(x0+10,112)==0x7d7d7d && color(x0+10,146)==0x7d7d7d,"neutral paint");
        check(color(x0+17,112)==0x070809 && color(x0+17,146)==0x070809,"transparent key");
        check(color(x0+3,117)==0x0c1014 && color(x0+3,151)==0x0c1014,"dark sprite detail");
        check(color(x0+3,121)==0x070809 && color(x0+3,155)==0x070809,"legacy cast shadow");
    }
    fixture("../piece.png"); multi.sequences(r,docs);
    fixture("missing.png"); multi.sequences(r,docs);
    check(multi.documents==1 && multi.rejected==2 && multi.has(b::guard,18),"keep last complete sequence");
    {
        // One 2 x 2 picture, half of it team paint, drawn at two to one.
        const auto hd=dir/"hd"; check(fs::create_directory(hd),"HD directory");
        auto word=[](unsigned v,bool big){ std::string out;
            for (int i=0;i<4;++i) out+=char(v>>(big?24-8*i:8*i)&255);
            return out; };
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
        auto number=[](const std::string& sheet,const std::string& strip){
            return sheet=="sri.anir" && strip.starts_with("jog ")?16+strip.back()-'0':-1; };
        multi.hd.load(hd,number);
        check(multi.hd.packsRead==1 && multi.hd.pictures==1 && multi.hd.broken==2 && multi.hd.has(18) && !multi.hd.has(19),"HD manifest");
        check(multi.show(r,b::guard,18,0,200,200,0,false,0) && color(203,207)==0x0074e8 && color(212,207)==0x5a5a5a,"HD west");
        check(multi.show(r,b::guard,18,0,200,220,1,false,0) && color(203,227)==0xe82000 && color(212,227)==0x5a5a5a,"HD east");
        check(multi.show(r,b::guard,18,0,200,280,2,false,0) && color(203,287)==0xf6b612,"HD gold");
        check(multi.show(r,b::guard,18,0,200,300,3,false,0) && color(203,307)==0xbb62ff,"HD violet");
        check(color(194,205)==0x070809 && color(194,225)==0x070809,"classic shadow under HD sprite");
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
    { std::ofstream out(files.back()); out<<"invalid"; }
    fieldArt={}; fieldArt.loadFrom(r,dir);
    check(fieldArt.loaded==72 && fieldArt.missing && fieldArt.draw(r,*tank,fieldWorld,65,65),"sandbox per-frame fallback");
    std::printf("BASIN art synthetic=75 blank=ok editor=ok partial=72 recovery=ok\n");
    for (const auto& file:files) fs::remove(file);
    fs::remove(classic);
    fs::remove(dir);
    fs::remove(dir.parent_path());
    fieldArt={}; fieldArt.loadFrom(r,dir);
    check(fieldArt.tried && !fieldArt.types && fieldArt.audio.empty(),"missing assets use built-in art");
    std::printf("SPRITES synthetic=73 anchor=ok east=ok north=ok missing=ok invalid=ok state=ok\n");
}
static void sandboxCheck(SDL_Renderer* r,const std::filesystem::path& root,
                         const wi::basin::ui::Art* library=nullptr) {
    namespace b=wi::basin;
    Front f(root);
    choose(f,0); choose(f,3);
    check(f.page==Page::field && f.field && f.field->match.free() && !f.rate(),"sandbox menu");
    auto& v=*f.field;
    if (library) v.art=*library;
    auto& w=v.world;
    auto panelTab=[&](int n){ click(f,1100.f+n*86,103); };
    auto item=[&](int n){ click(f,1135.f+172*(n%2),158.f+58*(n/2)); };
    auto point=[&](int x,int y,bool right=false){ click(f,40.f+x*32,108.f+y*32,right); };
    auto image=[&](const char* path){
        const auto before=w; v.until=0;
        const auto output=library?(root/path).string():std::string(path);
        frame(f,r,output.c_str()); check(w==before,"basin render");
    };
    image("front-basin.png");
    check(w.ore[b::cell(8,3)] && w.ore[b::cell(55,60)] && w.rock[b::cell(15,5)],"map resources");
    check(w.grid(0).storage==8000 && w.grid(1).storage==8000,"outposts");
    panelTab(1); item(1);
    check(v.focus() && v.focus()->kind==b::hrc && v.focus()->n==1,"every unit from the start");
    item(0); check(v.focus()->n==2,"queue guard");
    point(12,12,true); check(v.focus()->rally==b::cell(12,12),"rally");
    // A second VTS comes out of the yard finished and is placed afterwards.
    panelTab(0); item(3);
    const int yard=w.building(0);
    check(yard && v.focus()->id==yard && w.get(yard)->queue[0]==b::vts,"yard builds");
    item(4); check(v.message=="YARD BUSY","one building at a time");
    key(f,SDLK_PERIOD); check(w.ticks==1,"single step");
    key(f,SDLK_SPACE); for (int i=0;i<600;++i) f.tick();
    key(f,SDLK_SPACE);
    check(w.ticks==126 && w.get(yard)->work==12600 && w.get(yard)->paid==1250*12600/18700 && !w.finished(0),"construction clock");
    image("front-yard-progress.png");
    key(f,SDLK_F6); const auto saved=w;
    key(f,SDLK_SPACE); for (int i=0;i<1800;++i) f.tick();
    check(w.finished(0) && w.first(0,b::guard),"building ready");
    item(3); check(v.tool==b::vts && !v.brush,"placing");
    int spot=-1;
    const auto zoomBefore=v.cam.zoom;
    key(f,SDLK_R); check(v.placementFacing()==0 && !w.get(yard)->repair,"R ignored during placement");
    key(f,SDLK_R,SDL_KMOD_SHIFT); check(v.placementFacing()==0,"shift R ignored during placement");
    turnWheel(f,.25f); check(v.placementFacing()==0,"partial wheel");
    turnWheel(f,.75f); check(v.placementFacing()==1,"accumulated quarter turn");
    turnWheel(f,1,true); check(v.placementFacing()==0,"flipped wheel");
    turnWheel(f,-1); check(v.placementFacing()==3,"counterclockwise");
    turnWheel(f,-3); check(v.placementFacing()==0,"coalesced steps");
    for (int quarter=1;quarter<=4;++quarter) {
        turnWheel(f,1);
        check(v.placementFacing()==quarter%4 && v.cam.zoom==zoomBefore,"turn without zoom");
    }
    for (int p=0;p<b::tiles && spot<0;++p)
        if (w.fits(b::vts,p,0,v.placementFacing()) && w.near(0,p,b::vts,v.placementFacing())) spot=p;
    check(spot>=0,"room for the VTS");
    point(25,5); check(w.finished(0) && v.tool==b::vts,"far from base refused");
    point(b::col(spot),b::row(spot)); check(!w.building(0) && w.at(spot) && w.get(w.at(spot))->kind==b::vts &&
        w.get(w.at(spot))->def().w==4 && w.get(w.at(spot))->facing==0 && v.tool<0,"placed");
    {
        auto scene=w;
        auto& placed=*scene.get(scene.at(spot));
        check(b::ui::placement(scene,placed,0)==0,"new building starts transparent");
        scene.ticks+=b::buildUp/2;
        check(std::abs(b::ui::placement(scene,placed,.5f)-.5f)<.0001f,"halfway through placement");
        ++placed.born;
        check(b::ui::placement(scene,placed,0)==1,"replacement does not inherit fade");
        --placed.born;
        scene.ticks+=b::buildUp-b::buildUp/2;
        check(b::ui::placement(scene,placed,0)==1,"finished building is opaque");
    }
    key(f,SDLK_F6); const auto later=w;
    key(f,SDLK_F5);
    check(bool(v.playback),"replay starts");
    for (int i=0;i<3600 && v.playback;++i) f.tick();
    check(v.paused && v.replayOk && !v.playback && w==later,"non-destructive replay");
    std::printf("FIELD replay=ok unchanged=ok clock=%d\n",w.ticks);
    key(f,SDLK_F9,SDL_KMOD_SHIFT); check(w==saved && v.paused,"sandbox backup");
    key(f,SDLK_F9); check(w==later && v.paused,"sandbox load");
    {
        const auto current=root/"basin-v6.sav";
        std::ofstream(current)<<"broken";
        key(f,SDLK_F9);
        check(w==later && v.message=="SAVE FILE DAMAGED","damaged save refused");
        key(f,SDLK_F9,SDL_KMOD_SHIFT); check(w==saved,"backup outlives a damaged save");
        std::filesystem::remove(current);
        key(f,SDLK_F9); check(w==saved && v.message=="NO SANDBOX SAVE","missing save refused");
        std::ofstream(root/"basin-v6.sav.bak")<<"broken";
        key(f,SDLK_F9,SDL_KMOD_SHIFT);
        check(w==saved && v.message=="SAVE FILE DAMAGED","sandbox damaged backup refused");
        w=later;
        std::printf("SLOTS backup=ok damaged=refused missing=refused\n");
    }
    {
        // TRAIN works like BUILD: a fill bar, right click holds, then cancels one.
        auto rightItem=[&](int n){ click(f,1135.f+172*(n%2),158.f+58*(n/2),true); };
        panelTab(1); const int bar=w.first(0,b::hrc);
        w.team[0].credits=5000; item(0); item(0); check(w.get(bar)->n>=2 && v.items()[0].detail.find("   X")!=std::string::npos,"queued count");
        key(f,SDLK_SPACE); for (int i=0;i<30;++i) f.tick(); key(f,SDLK_SPACE);
        check(v.items()[0].progress>0,"train list progress");
        const int queued=w.get(bar)->n;
        rightItem(0); check(!w.get(bar)->enabled && v.items()[0].held,"right click holds training");
        rightItem(0); check(w.get(bar)->n==queued-1,"right click cancels one");
        item(0); check(w.get(bar)->enabled && w.get(bar)->n==queued-1,"left click resumes");
        rightItem(1); check(v.message=="NOT IN PRODUCTION","nothing to hold");
        // A held truck can be resumed after its processor is lost.
        item(8); const int truckShop=w.first(0,b::vts);
        key(f,SDLK_SPACE); for (int i=0;i<10;++i) f.tick(); key(f,SDLK_SPACE);
        rightItem(8);
        bool truckHeld=false;
        for (const auto& a:w.all) if (a.ready() && a.side==0 && a.kind==b::vts && a.n && a.queue[0]==b::bullpup) truckHeld|=!a.enabled;
        check(truckShop && truckHeld,"truck on hold");
        while (const int plant=w.first(0,b::processor)) w.erase(plant);
        item(8);
        for (const auto& a:w.all) if (a.ready() && a.side==0 && a.kind==b::vts && a.n && a.queue[0]==b::bullpup) check(a.enabled,"held truck resumes without a processor");
        w=later; panelTab(0);
    }
    key(f,SDLK_F4); check(w.fog==2 && !w.visible(0,b::cell(58,51)),"original fog");
    key(f,SDLK_F4); check(w.fog==1 && !w.visible(0,b::cell(58,51)),"modern fog");
    key(f,SDLK_F4); check(!w.fog,"reveal switch");
    key(f,SDLK_F2); check(v.side==1,"swap side");
    check(v.cam.x==1024 && v.cam.y==51*32+16-352,"east base camera");
    click(f,1082,449);
    check(v.cam.x==0 && v.cam.y==0,"minimap pan");
    panelTab(2); item(5); point(20,16); point(20,16,true);
    check(w.at(b::cell(20,16)) && w.get(w.at(b::cell(20,16)))->kind==b::hydra,"spawned unit");
    key(f,SDLK_1,SDL_KMOD_CTRL); key(f,SDLK_A); key(f,SDLK_1);
    check(v.selected.size()==1 && v.focus()->kind==b::hydra,"spawned group");
    point(19,16,true);
    check(v.focus()->action==b::travel,"spawned move");
    click(f,1350,556); item(7); point(20,13); point(20,13,true);
    check(w.first(1,b::gatling)!=0,"spawn page two");
    image("front-spawn.png");
    panelTab(3); item(7); key(f,SDLK_RETURN);
    check(w.first(0,b::hq) && !w.first(0,b::generator) && !v.side,"HQ reset");
    panelTab(0); item(0); check(w.building(0),"start generator");
    {
        // Right clicking the building in the yard holds it, then refunds it.
        auto rightItem=[&](int n){ click(f,1135.f+172*(n%2),158.f+58*(n/2),true); };
        const int funds=w.team[0].credits;
        key(f,SDLK_SPACE); for (int i=0;i<60;++i) f.tick(); key(f,SDLK_SPACE);
        const auto list=v.items();
        check(list[0].progress>0 && list[0].progress<1 && list[1].progress<0,"build list progress");
        rightItem(1); check(w.get(w.building(0))->enabled,"right click elsewhere");
        rightItem(0); check(w.get(w.building(0))->enabled==0 && v.items()[0].held,"right click holds");
        rightItem(0); check(!w.building(0) && w.team[0].credits==funds,"right click refunds");
        item(0); check(w.building(0),"restart generator");
    }
    key(f,SDLK_SPACE); for (int i=0;i<610;++i) f.tick(); key(f,SDLK_SPACE);
    check(w.finished(0) && !w.first(0,b::generator),"generator waits to be placed");
    item(0); point(1,6); check(w.first(0,b::generator)!=0,"place generator");
    {
        // A placed building fades in over buildUp ticks with no READY box.
        const int g=w.first(0,b::generator);
        const bool ready=std::any_of(w.effects.begin(),w.effects.end(),[](const auto& e) { return e.damage==b::built && e.kind==b::generator; });
        const auto start=w.ticks;
        check(!ready && wi::basin::ui::placement(w,*w.get(g),0)==0.f,"placement starts clear");
        key(f,SDLK_SPACE); for (int i=0;i<600 && w.ticks<start+b::buildUp;++i) f.tick(); key(f,SDLK_SPACE);
        check(w.ticks-start>=b::buildUp && wi::basin::ui::placement(w,*w.get(g),0)==1.f,"placement fades in");
    }
    item(1); key(f,SDLK_SPACE); for (int i=0;i<1620 && !w.finished(0);++i) f.tick(); key(f,SDLK_SPACE);
    item(1); point(4,6); key(f,SDLK_SPACE); for (int i=0;i<10;++i) f.tick(); key(f,SDLK_SPACE);
    check(w.first(0,b::processor) && w.first(0,b::bullpup)!=0,"built miner");
    panelTab(3); item(0); point(10,10); point(10,10,true);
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
    panelTab(2); item(4); point(4,8); point(4,8,true); point(27,8,true);
    const int runner=w.first(0,b::broadsword);
    check(runner && w.get(runner)->goal==b::cell(27,8),"straight drive");
    key(f,SDLK_SPACE);
    float previous=0,previousRadar=0;
    int samples=0,pixels=0;
    // Deliberately offset frames from the simulation by half a 60 Hz tick.
    Uint64 debt=500000000;
    for (int frameNo=1;frameNo<=215;++frameNo) {
        debt+=1000000000;
        while (f.consumeTime(debt)) {}
        if (!w.ticks) continue;
        f.fraction=float(debt)/1000000000.f;
        const auto* unit=w.get(runner);
        if (!(frameNo%12)) f.draw(r); else v.present(f.fraction);
        const auto pos=v.point(*unit);
        const auto marker=v.radarPoint(*unit);
        check(std::abs((marker.x-b::ui::miniX)*16.f-(pos.x-v.base().x))<.002f,"minimap follows the sprite");
        if (previousRadar) check(marker.x>previousRadar && marker.x-previousRadar<.03f,"minimap stall or jump");
        previousRadar=marker.x;
        if (previous) {
            check(pos.x>previous && pos.x-previous<.46f,"frame stall or jump");
            if (frameNo>=25)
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
    const int oldX=car->from.x/32;
    f.fraction=.99f; f.draw(r);
    check(v.point(*car).x==here.x && here.x>40+oldX*32+16,"paused between cells");
    check(v.radarPoint(*car).x==previousRadar,"minimap paused between cells");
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
    f.draw(r); f.tick();
    check(v.report && !v.rate() && w.ticks==frozen,"report frozen");
    key(f,SDLK_F7); check(!v.report && v.rate(),"return from report");
    key(f,SDLK_SPACE);
    std::printf("PLAY UI guard=ok patrol=ok report=ok\n");
    // Start again from the menu. No simulation edits, free placement,
    // resources, vision toggles, direct commands or developer hotkeys.
    panelTab(3); item(7); key(f,SDLK_RETURN);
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
        afford(kind); panelTab(0); item(pageIndex);
        check(w.building(0) && !w.at(b::cell(x0,y0)),"building in match");
        advanceBy(b::duration(kind));
        check(w.finished(0),"complete in match");
        item(pageIndex);
        if (kind==b::vts) {
            // The old 3x2 test site now faces an ore field to the south-east.
            // Reject that blocked apron, then rotate to the open south-west bay.
            point(x0,y0);
            check(w.finished(0) && !w.at(b::cell(x0,y0)) && v.tool==b::vts,"ore blocks vehicle exit");
        }
        if (b::factory(kind)) turnWheel(f,1);
        point(x0,y0);
        const int placed=w.at(b::cell(x0,y0));
        check(placed && w.get(placed)->kind==kind && !w.building(0),"placed in match");
        if (b::factory(kind)) check(w.get(placed)->facing==1,"quarter turn before replay");
    };
    build(0,b::generator,1,6);
    build(1,b::processor,4,6);
    build(2,b::hrc,8,8);
    panelTab(1); item(0); point(13,10,true); advanceBy(500);
    check(w.first(0,b::guard) && w.get(w.first(0,b::guard))->pos==b::cell(13,10) &&
          w.receipts && w.fog && !w.visible(0,b::cell(58,51)),"earned and rallied");
    build(3,b::vts,4,13);
    build(0,b::generator,1,13);
    afford(b::cyclops); panelTab(1); item(7); advanceBy(b::duration(b::cyclops));
    check(!w.first(0,b::cyclops) && w.get(w.first(0,b::vts))->recruit==b::cyclops,"artillery waiting for gate");
    advanceBy(w.get(w.first(0,b::vts))->openAt()+13);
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
    check(w.result==1 && !w.first(1,b::hq) && w.team[0].trained==2 && w.team[0].builtCount==5 &&
          w.team[0].kills==1 && w.safe(),"victory in match");
    image("front-field-win.png");
    key(f,SDLK_F7); image("front-field-report.png"); key(f,SDLK_F7);
    const auto victory=w;
    key(f,SDLK_F5);
    check(bool(v.playback),"full match replay start");
    for (int n=0;n<(w.ticks+2)*5 && v.playback;++n) f.tick();
    check(v.replayOk && !v.playback && w==victory,"full match replay");
    {
        check(v.saveReplay(),"archive wheel placement");
        auto copy=std::make_unique<b::ui::View>(v.folder);
        bool found=false;
        for (const auto& file:b::ui::listReplays(v.folder))
            if (copy->loadReplay(file.file) && copy->match==v.match) { found=true; break; }
        check(found && std::count_if(copy->tape.begin(),copy->tape.end(),[](const auto& cmd){
            return cmd.event.type==SDL_EVENT_MOUSE_WHEEL && cmd.event.wheel.y==1;
        })==2,"two placement turns survive disk encoding");
        check(copy->beginReplay(),"reopen wheel placement");
        for (int n=0;n<=w.ticks+1 && copy->playback;++n) copy->replayTick();
        check(copy->replayOk,"archived placement matches victory");
        std::printf("T07.2 wheel=both flipped=ok fractional=ok keys=off rotation-file=ok victory=verified\n");
    }
    key(f,SDLK_F6); key(f,SDLK_F9);
    check(w==victory && v.paused,"save victory and stats");
    std::printf("PLAY match=west buildings=6 trained=2 credits=%d ticks=%d replay=ok restore=ok\n",
                w.team[0].delivered,w.ticks);
    key(f,SDLK_ESCAPE); key(f,SDLK_RETURN);
    check(f.page==Page::play && !f.field,"exit");
    key(f,SDLK_ESCAPE); choose(f,1); choose(f,slotCount);
    check(f.field && f.field->world==victory && f.field->paused,"load from the menu");
    key(f,SDLK_ESCAPE); key(f,SDLK_RETURN);
    for (auto name:{"basin-v6.sav","basin-v6.sav.bak"}) std::filesystem::remove(root/name);
    std::printf("BASIN UI menu=ok layouts=3 queue=ok place=ok sides=ok groups=ok terrain=ok save=ok backup=ok exit=ok\n");
}
// Set pieces with every unit, building and effect, in both picture sets.
static void gallery(SDL_Renderer* r,const std::filesystem::path& root,const wi::basin::ui::Art& art) {
    namespace b=wi::basin;
    Front f(root);
    choose(f,0); choose(f,3);
    auto& v=*f.field; v.art=art; v.art.sharp=true;
    auto& w=v.world;
    auto shot=[&](const std::string& name,int left,int top) {
        v.cam={float(left*32),float(top*32),1}; v.until=0;
        for (bool hd:{true,false}) {
            v.art.sharp=hd;
            frame(f,r,(root/(name+(hd?"-hd.png":"-classic.png"))).string().c_str());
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
// Measure the green channel at the actual rendered minimap pixels. A marker
// snapped to either the reservation or integer screen pixels fails this test.
static int markerProbe(SDL_Renderer* r,const std::filesystem::path& root,float density) {
    namespace b=wi::basin;
    Front f(root);
    f.screen.density=density;
    choose(f,0); choose(f,3);
    auto& v=*f.field;
    v.showArt=false;
    int frames=0;
    for (auto biome:b::ui::biomes) for (int kind:{b::broadsword,b::bullpup}) {
        v.biome=biome;
        v.reset(2);
        auto& w=v.world;
        const int id=w.spawn(0,kind,b::cell(4,8));
        check(id && !w.direct(id,b::cell(26,8)),"marker order");
        for (int i=0;i<10 && w.get(id)->next<0;++i) v.step();
        check(w.get(id)->next>=0,"marker moving");
        float prior=0;
        int changes=0;
        for (int n=0;n<20;++n) {
            if (n && !(n%4)) v.step();
            v.subTick=.25f*(n%4);
            f.draw(r);
            const auto mark=v.radarPoint(*w.get(id));
            const SDL_Rect box{int(mark.x*density)-3,int(mark.y*density)-2,7,5};
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> s(SDL_RenderReadPixels(r,&box),SDL_DestroySurface);
            float sum=0,moment=0;
            for (int j=0;j<box.h;++j) for (int i=0;i<box.w;++i) {
                Uint8 red=0,g=0,blue=0,a=0;
                check(s && SDL_ReadSurfacePixel(s.get(),i,j,&red,&g,&blue,&a),"radar pixel");
                const int background=int((v.ground.color(biome,b::cell(4,8))>>8)&255);
                const int weight=std::max(0,int(g)-background);
                sum+=weight; moment+=(box.x+i+.5f)*weight;
            }
            if (!sum || std::abs(moment/sum-mark.x*density)>=.05f) {
                std::fprintf(stderr,"RADAR scale=%.5f kind=%d frame=%d target=%.5f measured=%.5f intensity=%.2f\n",
                    density,kind,n,mark.x*density,sum?moment/sum:-1.f,sum);
                check(false,"radar subpixel position");
            }
            if (n && moment/sum>prior+.001f) ++changes;
            prior=moment/sum;
            ++frames;
        }
        check(changes>=12,"marker stops between cells");
    }
    return frames;
}
static void markerCheck(SDL_Renderer* r,const std::filesystem::path& root) {
    int frames=markerProbe(r,root,1);
    for (int width:{1280,1800}) {
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> pixels(
            SDL_CreateSurface(width,width*5/8,SDL_PIXELFORMAT_ARGB8888),SDL_DestroySurface);
        check(bool(pixels),"minimap test surface");
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> scaled(
            SDL_CreateSoftwareRenderer(pixels.get()),SDL_DestroyRenderer);
        check(scaled && SDL_SetRenderDrawBlendMode(scaled.get(),SDL_BLENDMODE_BLEND) &&
              SDL_SetRenderLogicalPresentation(scaled.get(),1440,900,SDL_LOGICAL_PRESENTATION_STRETCH),
              "minimap display scale");
        frames+=markerProbe(scaled.get(),root,width/1440.f);
    }
    std::printf("RADAR pixels=%d vehicles=tank+miner motion=subpixel widths=1280+1440+1800\n",frames);
}
static void mapCheck(SDL_Renderer* r,const std::filesystem::path& root,const wi::basin::ui::Art* library=nullptr) {
    namespace b=wi::basin;
    namespace fs=std::filesystem;
    const auto dir=root/"map-test";
    check(fs::create_directory(dir),"map test directory");
    Front f(dir);
    choose(f,0); choose(f,3);
    auto& v=*f.field;
    if (library) v.art=*library;
    auto item=[&](int n){click(f,1135.f+172*(n%2),158.f+58*(n/2));};
    auto point=[&](int x,int y){click(f,40.f+x*32,108.f+y*32);};
    auto& w=v.world;
    key(f,SDLK_F11); item(8); key(f,SDLK_RETURN);
    check(w.land.size()==b::tiles && w.surface(b::cell(27,15))=='=' && w.surface(b::cell(27,13))=='~'
          && w.first(0,b::processor) && w.first(1,b::bullpup) && w.safe(),"load TwinFords.map");
    for (int side:{0,1}) {
        const auto* base=w.get(w.first(side,b::hq));
        const auto* factory=w.get(w.first(side,b::vts));
        check(base && factory && w.at(b::offset(base->pos,3,3))==base->id,"four-tile yard on TwinFords");
        for (int i=0;i<3;++i)
            check(!w.at(b::offset(factory->pos,i,2)),"yard blocks VTS exit");
    }
    const auto original=w;
    for (int p=0;p<b::tiles;++p) if (!w.rock[p]) {
        bool exit=false;
        for (int sign:{-1,1}) for (int q:{b::offset(p,sign,0),b::offset(p,0,sign)})
            if (b::valid(q) && !w.rock[q]) exit=true;
        check(exit,"isolated TwinFords tile");
    }
    for (int side:{0,1}) {
        auto crossing=w;
        auto at=[&](int x){return side?b::cell(63-x,48):b::cell(x,15);};
        const int id=crossing.spawn(side,b::broadsword,at(21));
        check(id && !crossing.direct(id,at(36)),"order across TwinFords");
        bool deck=false;
        for (int i=0;i<300 && crossing.get(id)->pos!=at(36);++i) {
            crossing.step();
            check(crossing.safe(),"TwinFords movement");
            deck|=crossing.surface(crossing.get(id)->pos)=='=';
        }
        check(deck && crossing.get(id)->pos==at(36),"TwinFords bridge not traversed");
    }
    if (library) {
        v.x=550; v.y=410;
        v.center(b::cell(28,16));
        auto shot=[&](const char* file) {
            v.until=0;
            frame(f,r,(root/file).string().c_str());
            const auto water=v.ground.color(v.biome,b::cell(27,13));
            check(v.ground.color(v.biome,b::cell(27,15))==0xe1be78 &&
                water && water!=0xe1be78 && water!=v.ground.color(v.biome,b::cell(0,0)),"bridge and river");
        };
        shot("fords-grass.png");
        key(f,SDLK_F10); shot("fords-snow.png");
        key(f,SDLK_F10); shot("fords-desert.png");
        v.cam.zoom=v.leastZoom; v.center(b::cell(32,32));
        shot("fords-desert-wide.png"); key(f,SDLK_F10);
        shot("fords-grass-wide.png");
        v.cam={};
    }
    key(f,SDLK_F11);
    if (library) { v.until=0; frame(f,r,(root/"map-editor.png").string().c_str()); }
    item(0); point(3,3); check(w.surface(b::cell(3,3))=='~',"paint water");
    item(1); point(3,3); check(w.surface(b::cell(3,3))=='=',"paint bridge");
    item(2); point(2,3); check(w.surface(b::cell(2,3))=='+',"paint road");
    check(w.light.minutes==12,"TwinFords start light");
    key(f,SDLK_F12); key(f,SDLK_F12);
    check(w.light==b::Daylight{3,0},"author night map");
    const auto edited=w;
    item(9); key(f,SDLK_RETURN);
    const auto file=dir/"maps"/"Basin-1.map";
    check(fs::exists(file) && v.mapSlot==1,"map saved");
    item(5); point(3,3); check(w.surface(b::cell(3,3))=='.',"erase bridge");
    item(8); key(f,SDLK_RETURN);
    check(w==edited && v.paused && w!=original,"map roundtrip");
    key(f,SDLK_F11); item(9); key(f,SDLK_RETURN);
    check(fs::exists(dir/"maps"/"Basin-1.map.bak"),"previous map preserved");
    auto broken=dir/"maps"/"Basin-2.map";
    { std::ofstream out(broken); out<<"...#...\n.."; }
    item(7); item(8); key(f,SDLK_RETURN);
    check(w==edited && v.message.find("INVALID")!=std::string::npos,"bad map preserved game");
    const auto dropped=file.u8string();
    const std::string path(dropped.begin(),dropped.end());
    SDL_Event drop{}; drop.type=SDL_EVENT_DROP_FILE; drop.drop.data=path.c_str();
    f.event(drop); key(f,SDLK_RETURN);
    check(w==edited && v.tab==0 && v.anchor && *v.anchor==v.match,"dropped map");
    for (int i=0;i<10;++i) v.step();
    key(f,SDLK_F12,SDL_KMOD_SHIFT);
    check(w.light==b::Daylight{3,1,10},"fast night preview");
    for (int i=0;i<20;++i) v.step();
    key(f,SDLK_F5);
    for (int i=0;i<35 && v.playback;++i) v.replayTick();
    check(v.replayOk && !v.playback && w.safe(),"map replay");
    fs::remove(file); fs::remove(broken); fs::remove(dir/"maps"/"Basin-1.map.bak");
    fs::remove(dir/"maps"); fs::remove(dir);
    std::printf("MAP TwinFords=ok brushes=ok roundtrip=ok backup=ok invalid=refused drop=ok replay=ok bridges=2\n");
}
// Use a flat, unlit ground colour so a single extra pass on either the
// metal or the terrain can be distinguished from the intentional twilight.
static void nightMaterialCheck(SDL_Renderer* r,wi::basin::ui::View& v) {
    namespace b=wi::basin::ui;
    v.reset(2);
    auto& masks=v.art.nightMasks;
    masks.clear();
    check(v.art.reactor.draw(r,100,100,0,3,0,1,0,false,false,&masks) &&
          v.art.reactor.draw(r,100,100,0,0,0,1,1,false,true,&masks) &&
          v.art.yard.draw(r,100,100,0,0,{},1,true,false,true,&masks) &&
          v.art.reactor.draw(r,100,100,0,0,0,0,1,false,false,&masks) &&
          v.art.yard.draw(r,100,100,0,0,{},0,true,false,false,&masks) && masks.empty(),
          "unexpected night mask on site, preview or day art");
    for (bool yard:{false,true}) for (int phase:{0,2,3}) {
        const auto sky=b::sky(phase);
        // Rose dawn adds four red levels, copper dusk adds thirteen.
        const int red=phase==0?4:phase==2?13:0;
        const int green=phase==0?252:phase==2?243:255,blue=phase==2?231:255;
        int frames=0,opaque=0,clear=0,worst=0,ground=0,partial=0,edgeError=0;
        for (float z:{1.f,1.5f,2.f,3.f}) {
            v.cam={0,0,z};
            const int size=int((yard?144:74)*z);
            const SDL_Rect area{300,210,size,size};
            auto capture=[&]() {
                using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
                Surface im(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
                check(im && im->w==size && im->h==size,"night material area");
                im.reset(SDL_ConvertSurface(im.get(),SDL_PIXELFORMAT_RGBA32));
                check(bool(im),"night material readback");
                std::vector<SDL_Color> result(size*size);
                for (int y=0;y<size;++y)
                    std::memcpy(result.data()+y*size,static_cast<Uint8*>(im->pixels)+y*im->pitch,4*size);
                return result;
            };
            for (int side:{0,1}) for (int state:{0,1,2}) for (bool power:{false,true}) {
                if (state==2 && power) continue;
                const float x=area.x/z+(yard?8:5),y=area.y/z+(yard?8:5);
                const double age=side?12.5:0;
                check(SDL_SetRenderScale(r,z,z) && SDL_SetRenderDrawColor(r,97,135,78,255) &&
                      SDL_RenderClear(r),"night test setup");
                const bool drawn=yard?
                    v.art.yard.draw(r,x,y,side,state,{age,side?189*12.5/30:0},sky.darkness,power,false,false,&masks):
                    v.art.reactor.draw(r,x,y,side,state,age,sky.darkness,power,false,false,&masks);
                check(drawn && masks.size()==1,"missing night material coverage");
                if (yard) {
                    const int resolution=z<=1?256:z<=2?512:1024;
                    check(masks.front().texture->w==resolution && masks.front().texture->h==resolution,
                          "yard zoom tier");
                }
                if (!yard) {
                    const int resolution=z<=1?128:z<=2?256:512;
                    check(masks.front().texture->w==resolution && masks.front().texture->h==resolution,
                          "generator zoom tier");
                }
                const auto raw=capture();
                v.lighting.paint(r,v,sky);
                const auto lit=capture();
                auto& mask=masks.front();
                check(SDL_SetRenderDrawColor(r,0,0,0,255) && SDL_RenderClear(r) &&
                      SDL_SetTextureColorMod(mask.texture.get(),255,255,255) &&
                      SDL_RenderTexture(r,mask.texture.get(),nullptr,&mask.bounds),"night material alpha");
                const auto alpha=capture();
                masks.clear();
                int solid=0,empty=0;
                for (int i=0;i<size*size;++i) {
                    const auto a=raw[i],p=lit[i];
                    if (alpha[i].r==255) {
                        ++solid;
                        worst=std::max({worst,std::abs(p.r-std::min(255,a.r+red)),
                            std::abs(p.g-a.g*green/255),std::abs(p.b-a.b*blue/255)});
                    } else if (alpha[i].r==0) {
                        ++empty;
                        ground=std::max({ground,std::abs(p.r-(97*int(sky.red)/255+int(sky.hazeR))),
                            std::abs(p.g-(135*int(sky.green)/255+int(sky.hazeG))),
                            std::abs(p.b-(78*int(sky.blue)/255+int(sky.hazeB)))});
                    } else {
                        // Use the actual filtered coverage, including fine
                        // crane cables and the semi-transparent silhouette.
                        ++partial;
                        const float f=alpha[i].r/255.f;
                        auto delta=[&](int src,int dst,float ambient,float haze,int tint,int offset) {
                            const float gain=int(ambient)*(1-f)+tint*f;
                            const float add=int(haze)*(1-f)+offset*f;
                            return std::abs(dst-int(std::round(src*gain/255+add)));
                        };
                        edgeError=std::max({edgeError,delta(a.r,p.r,sky.red,sky.hazeR,255,red),
                            delta(a.g,p.g,sky.green,sky.hazeG,green,0),
                            delta(a.b,p.b,sky.blue,sky.hazeB,blue,0)});
                    }
                }
                check(solid>100 && empty>100,"night material coverage samples");
                ++frames; opaque+=solid; clear+=empty;
            }
        }
        std::printf("NIGHT MATERIAL %s phase=%d frames=%d opaque=%d clear=%d max_rgb=%d ground_rgb=%d\n",
                    yard?"yard":"generator",phase,frames,opaque,clear,worst,ground);
        check(worst<=2 && ground<=2,"night material tinted twice or mask leaked onto terrain");
        std::printf("NIGHT EDGE %s phase=%d partial=%d max_rgb=%d\n",yard?"yard":"generator",phase,partial,edgeError);
        check(partial>100 && edgeError<=5,"fractional coverage lighting drift");
    }
    check(SDL_SetRenderScale(r,1,1),"restore night test scale");
}
// Measure only the foreground contribution: keep the plume, light map and
// background fixed, then insert the actual cutout without changing the ground.
// Reproduce the previous draw order in the control to prove the test sees it.
static void smokeBoundary(SDL_Renderer* r,wi::basin::ui::View& v,const std::filesystem::path& root) {
    namespace b=wi::basin::ui;
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
    v.reset(2);
    auto& art=v.art;
    art.harmed=art.closing=art.glow=false;
    auto sky=b::sky(3);
    sky.hazeR=sky.hazeG=sky.hazeB=0; // isolate smoke over black
    const int cycle=art.length(b::plume,1);
    check(cycle>0,"missing smoke strip");
    for (bool yard:{false,true}) for (float z:{1.f,1.5f,2.f,3.f}) {
        v.cam={0,0,z};
        const int size=yard?144:74;
        const float x=360/z,y=240/z;
        const SDL_Rect area{360,240,int(size*z),int(size*z)};
        check(SDL_SetRenderScale(r,z,z),"smoke zoom");
        auto& masks=art.nightMasks;
        auto clear=[&] {
            check(SDL_SetRenderDrawColor(r,0,0,0,255) && SDL_RenderClear(r),"smoke clear");
        };
        auto capture=[&](const char* file) {
            Surface image(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
            check(image && image->w==area.w && image->h==area.h,"smoke capture");
            image.reset(SDL_ConvertSurface(image.get(),SDL_PIXELFORMAT_RGBA32));
            check(bool(image),"smoke format");
            if (file && z==3) {
                const auto path=root/((yard?std::string("yard-"):std::string("gen-"))+file+".png");
                check(SDL_SavePNG(image.get(),path.string().c_str()),"smoke evidence");
            }
            std::vector<SDL_Color> out(area.w*area.h);
            for (int j=0;j<area.h;++j)
                std::memcpy(out.data()+area.w*j,static_cast<Uint8*>(image->pixels)+j*image->pitch,area.w*4);
            return out;
        };
        auto ruin=[&] {
            masks.clear();
            check(yard?art.yard.draw(r,x+8,y+8,0,2,{},1,false,false,false,&masks):
                  art.reactor.draw(r,x+5,y+5,0,2,0,1,0,false,false,&masks),"smoke ruin");
            check(masks.size()==1,"ruin mask count");
        };
        clear(); ruin();
        const auto cutouts=masks;
        clear();
        check(SDL_SetTextureColorMod(masks[0].texture.get(),255,255,255) &&
              SDL_RenderTexture(r,masks[0].texture.get(),nullptr,&masks[0].bounds),"ruin alpha");
        const auto coverage=capture("coverage");
        int previous=0,peak=0,inside=0,outside=0,partial=0;
        for (int j=0;j<8;++j) {
            auto puffs=[&] {
                for (int k=0;k<3;++k)
                    check(art.show(r,b::plume,1,0,x+size*(.13f+.35f*k),y+size*(.34f+.095f*j),
                                   0,false,(j+k)%cycle),"smoke draw");
            };
            const bool save=j==4;
            clear(); masks.clear();
            v.lighting.paint(r,v,sky,puffs);
            const auto plain=capture(save?"control":nullptr);
            clear(); masks=cutouts;
            puffs(); v.lighting.paint(r,v,sky);
            const auto old=capture(save?"before":nullptr);
            clear(); v.lighting.paint(r,v,sky,puffs);
            const auto current=capture(save?"after":nullptr);
            for (int i=0;i<area.w*area.h;++i) {
                auto delta=[&](SDL_Color pixel) {
                    return std::max({std::abs(pixel.r-plain[i].r),std::abs(pixel.g-plain[i].g),
                                     std::abs(pixel.b-plain[i].b)});
                };
                previous=std::max(previous,delta(old[i]));
                peak=std::max(peak,delta(current[i]));
                if (plain[i].r+plain[i].g+plain[i].b>5) {
                    if (!coverage[i].r) ++outside;
                    else if (coverage[i].r==255) ++inside;
                    else ++partial;
                }
            }
            if (save && z==3) {
                const auto ambient=b::sky(3);
                for (bool legacy:{true,false}) {
                    check(SDL_SetRenderDrawColor(r,98,135,78,255) && SDL_RenderClear(r),"smoke ground");
                    ruin();
                    if (legacy) { puffs(); v.lighting.paint(r,v,ambient); }
                    else v.lighting.paint(r,v,ambient,puffs);
                    capture(legacy?"old-scene":"scene");
                }
            }
        }
        masks.clear();
        std::printf("PLUME %s zoom=%.1f inside=%d edge=%d ground=%d old_max=%d new_max=%d\n",
                    yard?"yard":"generator",z,inside,partial,outside,previous,peak);
        check(inside>0 && outside>0 && partial>0 && previous>5 && peak<=1,"smoke inherited building coverage");
    }
    check(SDL_SetRenderScale(r,1,1),"smoke scale restore");
}
// Isolate the optical pass on black. The real cutout must change neither
// side of a beacon, even when the base has no power.
static void haloCheck(SDL_Renderer* r,wi::basin::ui::View& v) {
    namespace b=wi::basin;
    for (bool yard:{false,true}) for (float z:{1.f,1.5f,2.f,3.f}) {
        v.reset(2); v.cam={0,0,z};
        auto& w=v.world;
        const int site=b::cell(3,2);
        check(w.spawn(0,yard?b::hq:b::generator,site)!=0,"beacon fixture");
        v.art.shortage[0]=true;
        auto& masks=v.art.nightMasks;
        masks.clear();
        const float x=v.px(site),y=v.py(site),half=yard?64.f:32.f;
        SDL_FPoint pos=v.art.yard.lights({}).beacon;
        if (!yard) {
            const auto& p=v.art.reactor.lamps(0).back();
            pos={p.x,p.y};
        }
        const SDL_Rect area{int((x+half+pos.x-10)*z),int((y+half+pos.y-10)*z),int(20*z),int(20*z)};
        auto clear=[&] {
            check(SDL_SetRenderScale(r,z,z) && SDL_SetRenderDrawColor(r,0,0,0,255) && SDL_RenderClear(r),"lens clear");
        };
        auto capture=[&] {
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> im(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
            check(im && im->w==area.w && im->h==area.h,"lens capture");
            std::vector<int> red;
            for (int j=0;j<area.h;++j) for (int i=0;i<area.w;++i) {
                Uint8 alpha,blue,green,level;
                check(SDL_ReadSurfacePixel(im.get(),i,j,&level,&green,&blue,&alpha),"lens pixel");
                red.push_back(level);
            }
            return red;
        };
        auto sky=b::ui::sky(3);
        sky.hazeR=sky.hazeG=sky.hazeB=0;
        w.fog=0;
        clear(); v.lighting.paint(r,v,sky);
        const auto reference=capture();
        check(yard?v.art.yard.draw(r,x,y,0,0,{},1,false,false,false,&masks):
              v.art.reactor.draw(r,x,y,0,0,0,1,0,false,false,&masks),"lens sprite");
        clear();
        check(masks.size()==1 && SDL_SetTextureColorMod(masks[0].texture.get(),255,255,255) &&
              SDL_RenderTexture(r,masks[0].texture.get(),nullptr,&masks[0].bounds),"lens cutout");
        const auto alpha=capture();
        clear(); v.lighting.paint(r,v,sky);
        const auto actual=capture();
        int inside=0,outside=0;
        for (std::size_t i=0;i<actual.size();++i) {
            check(std::abs(actual[i]-reference[i])<=1,"beacon clipped at silhouette");
            if (actual[i]<10) continue;
            inside+=alpha[i]==255;
            outside+=alpha[i]==0;
        }
        check(inside>3 && outside>3,"missing inner or outer halo");
        w.fog=1; std::fill(w.sight.begin(),w.sight.end(),0);
        clear(); v.lighting.paint(r,v,sky);
        const auto fogged=capture();
        check(*std::max_element(fogged.begin(),fogged.end())==0,"lens revealed in fog");
        masks.clear();
        std::printf("HALO yard=%d zoom=%.1f inside=%d outside=%d fog=clear\n",yard,z,inside,outside);
    }
    v.art.shortage[0]=false;
    check(SDL_SetRenderScale(r,1,1),"lens scale restore");
    // Isolate the lenses and both ramp pools from the authored floor on black.
    v.reset(2); v.cam={0,0,1};
    auto& w=v.world;
    const int site=b::cell(4,3);
    check(w.spawn(0,b::hrc,site)!=0,"quarters fixture");
    w.fog=0;
    const SDL_Rect region{int(v.px(site))-8,int(v.py(site))-8,112,112};
    auto optical=[&](bool outage,double phase=3.) {
        v.art.shortage[0]=outage;
        v.art.nightMasks.clear();
        check(SDL_SetRenderDrawColor(r,0,0,0,255) && SDL_RenderClear(r),"quarters lens clear");
        auto sky=b::ui::sky(phase);
        sky.hazeR=sky.hazeG=sky.hazeB=0;
        v.lighting.paint(r,v,sky);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> im(SDL_RenderReadPixels(r,&region),SDL_DestroySurface);
        check(im && im->w==region.w && im->h==region.h,"quarters halo readback");
        int energy=0,nearRamp=0,farRamp=0,bench=0,tower=0;
        for (int y=0;y<region.h;++y) for (int x=0;x<region.w;++x) {
            Uint8 red{},green{},blue{},alpha{};
            check(SDL_ReadSurfacePixel(im.get(),x,y,&red,&green,&blue,&alpha),"quarters halo pixel");
            energy+=red+green+blue;
            const int u=x-region.w/2,v0=y-region.h/2;
            if (v0< -32) check(!red && !green && !blue,"barracks glow reached rear ground");
            // Sample past the ramp edges, clear of the door lenses and readers.
            if (std::abs(u-12)<=2 && std::abs(v0-44)<=2) nearRamp+=red-blue;
            if (std::abs(u-42)<=2 && std::abs(v0-21)<=2) farRamp+=red-blue;
            if (std::abs(u+44)<=1 && std::abs(v0-16)<=1) bench+=red-blue;
            if (std::abs(u+5)<=1 && std::abs(v0+18)<=1) tower+=red;
        }
        if (!outage && !w.fog && phase==3.) {
            check(nearRamp>20 && farRamp>20,"missing warm light beyond Barracks ramps");
            check(bench>20 && tower>45,"missing Barracks bench or tower halo");
            std::printf("BARRACKS reach bench=%d tower=%d ramps=%d,%d\n",bench,tower,nearRamp,farRamp);
        } else check(!nearRamp && !farRamp && !bench && !tower,"Barracks mains still lit");
        return energy;
    };
    const auto lit=optical(false),battery=optical(true);
    check(!optical(false,1.) && !optical(true,1.),"daytime Barracks halo");
    w.fog=1; std::fill(w.sight.begin(),w.sight.end(),0);
    check(lit>battery && battery>0 && !optical(false) && !optical(true),"barracks halo power or fog");
    v.art.shortage[0]=false;
    std::printf("BARRACKS halo powered=%d battery=%d ramps=2 day=off rear=clear fog=clear\n",lit,battery);
}
static void healthBarCheck(SDL_Renderer* r,const std::filesystem::path& root) {
    namespace b=wi::basin;
    const auto folder=root/"bar-options";
    Front f(folder);
    choose(f,2); choose(f,0); choose(f,3);
    check(!f.prefs.alwaysBars && !Front(folder).prefs.alwaysBars,"display HP setting");
    key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE);
    choose(f,0); choose(f,3);
    auto& v=*f.field;
    v.reset(2); v.cam={};
    auto& w=v.world;
    const int gen=w.spawn(0,b::generator,b::cell(6,6)),unit=w.spawn(0,b::guard,b::cell(10,6));
    check(gen && unit,"HP scene");
    w.fog=0; w.light={1,0};
    auto expect=[&](bool building,bool soldier) {
        f.draw(r);
        auto bar=[&](int id) {
            const auto pos=v.toScreen(v.point(*w.get(id)));
            const SDL_Rect at{int(pos.x)-10,int(pos.y)-18,1,1};
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> sample(SDL_RenderReadPixels(r,&at),SDL_DestroySurface);
            Uint8 red=0,green=0,blue=0,alpha=0;
            check(sample && SDL_ReadSurfacePixel(sample.get(),0,0,&red,&green,&blue,&alpha),"HP readback");
            return red==0x63 && green==0xe4 && blue==0xc6;
        };
        check(bar(gen)==building && bar(unit)==soldier,"HP visibility");
    };
    expect(false,false);
    key(f,SDLK_V); expect(true,true);
    check(Front(folder).prefs.alwaysBars && v.tape.empty(),"HP key saved outside replay");
    SDL_Event repeat{}; repeat.type=SDL_EVENT_KEY_DOWN; repeat.key.key=SDLK_V; repeat.key.repeat=true;
    f.event(repeat); check(f.prefs.alwaysBars,"HP key repeat");
    key(f,SDLK_V);
    v.selected={unit}; expect(false,true);
    v.selected.clear();
    const auto over=v.toScreen(v.point(*w.get(gen)));
    v.x=over.x; v.y=over.y; expect(true,false);
    v.x=v.y=-1;
    --w.get(gen)->hp; --w.get(unit)->hp; expect(true,true);
    ++w.get(gen)->hp; ++w.get(unit)->hp; expect(false,false);
    v.recordFromHere(); v.step(); key(f,SDLK_F5);
    check(bool(v.playback),"HP replay");
    expect(false,false); key(f,SDLK_V); expect(true,true);
    key(f,SDLK_F5); expect(true,true);
    check(v.tape.empty() && Front(folder).prefs.alwaysBars,"HP replay independence");
    std::filesystem::remove(folder/"front.ini");
    std::filesystem::remove(folder);
    std::printf("HEALTH BARS menu+key=ok selected+hover+damage+repair=ok replay=ok\n");
}
static void fourPlayerCheck(SDL_Renderer* r,const std::filesystem::path& root,bool pictures) {
    namespace b=wi::basin;
    Front f(root);
    f.fixedSeed=37;
    choose(f,0); choose(f,0);
    choose(f,2);
    check(f.setup.map==1 && f.overview && f.setup.players()==4,"four way menu");
    if (pictures) {
        frame(f,r,(root/"glacier-menu.png").string().c_str());
        choose(f,3);
        choose(f,10); choose(f,34);
        choose(f,15); choose(f,35);
        choose(f,20); choose(f,36);
        choose(f,25); choose(f,37);
        choose(f,11); choose(f,31);
        choose(f,16); choose(f,32);
        choose(f,21); choose(f,31);
        choose(f,26); choose(f,32);
        choose(f,14); choose(f,32);
        choose(f,10);
        frame(f,r,(root/"ember-menu.png").string().c_str());
        f.setup=Setup{Mode::skirmish};
        choose(f,2);
    }
    choose(f,0);
    check(f.field && f.field->match.setup.fourWay() && f.field->world.sides()==4 && f.field->paused,"four way launch");
    auto& v=*f.field;
    if (pictures) frame(f,r,(root/"rivers-start.png").string().c_str());
    key(f,SDLK_F2); click(f,1310,40);
    check(v.side==0,"no CPU takeover");
    key(f,SDLK_F4); key(f,SDLK_F4);
    check(!v.world.fog,"four way full vision");
    for (int i=0;i<4;++i) {
        v.center(b::pads[1][i]);
        if (pictures) frame(f,r,(root/("rivers-base-"+std::to_string(i)+".png")).string().c_str());
        else f.draw(r);
    }
    for (int i=0;i<45;++i) v.step();
    key(f,SDLK_F5); check(bool(v.playback),"four way replay started");
    for (int i=0;i<50 && v.playback;++i) v.replayTick();
    check(v.replayOk && !v.playback,"four way replay");
    for (int i=1;i<4;++i) {
        check(v.world.erase(v.world.first(i,b::hq)),"remove rival");
        v.step();
        check((v.world.result==1)==(i==3),"last rival wins");
    }
    f.visit(Page::finished); f.draw(r);
    std::printf("RIVERS UI 1P+3AI locked=ok replay=ok last_base=ok\n");
}
static void barracksReview(Front& f,SDL_Renderer* r,const std::filesystem::path& root,bool pictures) {
    namespace b=wi::basin;
    auto& v=*f.field;
    auto& w=v.world;
    v.reset(2); v.cam.zoom=3; v.center(b::cell(11,8)); v.x=1050; v.y=99;
    v.cam.x-=12;
    using Clock=b::ui::BarracksClock;
    for (int track:{Clock::last,Clock::queued}) {
        for (int i=0;i<Clock::dispatchFrames;++i) {
            const Clock pose{track+i};
            check((pose.opening()==1)==(i>=15 && i<=42) && pose.reader()>=.09f && pose.reader()<=1,
                  "built-in door interval or battery");
        }
        check(Clock{track+8}.opening()==Clock{track+10}.opening(),"built-in door hold");
    }
    check(Clock{}.reader()==Clock{0}.reader() && Clock{18}.reader()==Clock{54}.reader() &&
          Clock{Clock::queued+62}.reader()>Clock{Clock::last+62}.reader(),"reader handoff");
    if (pictures) {
        check(v.art.barracks.ready(),"missing Barracks T40");
        const auto& barracks=v.art.barracks;
        for (int state:{0,1}) {
            auto fixedLamps=[&](int frame) {
                std::array<int,4> levels{};
                for (const auto& l:barracks.lamps(state,{frame},true)) {
                    if (l.byBench) {
                        check(std::hypot(l.x+37,l.y-8)<2 && l.radius>=13 && l.color.r>l.color.b,
                              "bench light lost in window glow");
                        levels[0]+=l.color.r;
                    } else if (l.x>-14 && l.x<4 && l.y<-6 && l.y>-14) {
                        check(l.radius>=14 && l.radius<=17,"tower glow reach");
                        levels[l.x< -8?1:l.x<0?2:3]+=l.color.r;
                    }
                }
                return levels;
            };
            const auto steady=fixedLamps(-1);
            check(steady[0]>25 && steady[1] && steady[2] && steady[3],"missing bench or tower pane");
            for (int frame:{0,18,Clock::last+22,Clock::queued+22,Clock::queued+62})
                check(fixedLamps(frame)==steady,"training altered fixed Barracks lamps");
            auto windows=[&](int frame) {
                int light=0;
                for (const auto& l:barracks.lamps(state,{frame},true))
                    if (l.x< -8 && l.y>0 && l.color.b>l.color.r) light+=l.color.b;
                return light;
            };
            auto reader=[&](int frame) {
                int light=0;
                for (const auto& l:barracks.lamps(state,{frame},false)) {
                    const bool nearDoor=std::hypot(l.x+2,l.y-31)<5;
                    const bool farDoor=std::hypot(l.x-28,l.y-8)<5;
                    check(nearDoor || farDoor,"non-reader lit in barracks outage");
                    if (nearDoor) light+=l.color.b;
                }
                return light;
            };
            check(!windows(-1) && windows(18)>0 && windows(Clock::last+22)>0 &&
                  windows(Clock::queued+62)>0,"quarters lights out of phase");
            check(reader(-1)>0 && reader(18)>reader(0) && reader(Clock::queued+22)>reader(-1),
                  "battery glow did not pulse");
        }
        check(barracks.lamps(2,{},true).empty() && barracks.lamps(3,{},true).empty(),"ruin or site glowed");
        for (const bool sharp:{true,false}) {
            v.art.sharp=sharp;
            for (int k:{b::hrc,b::hq,b::generator}) {
                check(!v.art.has(k,0) && v.art.portrait(r,k,105,105,0),"building portrait or old strip");
            }
            check(!v.art.portrait(r,b::count,105,105,0),"unexpected portrait beyond roster");
        }
        v.art.sharp=true;
    }
    w.light={1,0}; w.fog=0;
    const int id=w.spawn(0,b::hrc,b::cell(11,7));
    const int gen=w.spawn(0,b::generator,b::cell(14,7));
    check(id && gen && w.spawn(0,b::hq,b::cell(6,6)),"T40 structures");
    auto& a=*w.get(id);
    v.selected={id};
    auto sample=[&](float t=0.f){return b::ui::BarracksClock::at(w,a,t).frame;};
    auto shot=[&](std::string label) {
        v.until=0;
        if (pictures) {
            frame(f,r,(root/("barracks-"+label+".png")).string().c_str());
            // Simulate missing private packs, retaining units and terrain.
            b::ui::GeneratorArt generator;
            b::ui::YardArt yard;
            b::ui::BarracksArt barracks;
            std::swap(v.art.reactor,generator);
            std::swap(v.art.yard,yard);
            std::swap(v.art.barracks,barracks);
            frame(f,r,(root/("fallback-"+label+".png")).string().c_str());
            std::swap(v.art.reactor,generator);
            std::swap(v.art.yard,yard);
            std::swap(v.art.barracks,barracks);
        } else f.draw(r);
    };
    auto advance=[&](int n){while (n-->0) v.step();};
    check(sample()==-1,"idle barracks");
    shot("day");
    if (pictures) {
        const int saved=v.tab,savedPage=v.page;
        const bool art=v.showArt;
        v.tab=0; frame(f,r,(root/"structure-build.png").string().c_str());
        v.tab=2; v.page=1;
        const auto entries=v.items();
        for (int k:{b::generator,b::hq,b::hrc})
            check(std::any_of(entries.begin(),entries.end(),[k](const auto& item){return item.k==k;}),
                  "missing structure on spawn page");
        frame(f,r,(root/"structure-spawn.png").string().c_str());
        v.showArt=false;
        frame(f,r,(root/"structure-built-in.png").string().c_str());
        v.showArt=art; v.tab=saved; v.page=savedPage;
    }
    w.light={3,0}; shot("idle");
    if (pictures) {
        v.subTick=.5f; shot("gate-peak");
        v.subTick=0;
        const int start=w.ticks;
        w.ticks+=3; shot("gate-dark");
        w.ticks=start;
    }
    check(!w.order(id,b::guard) && !w.order(id,b::guard),"barracks training");
    advance(21);
    check(sample()==50,"production clock");
    shot("production");
    const auto cash=w.team[0].credits;
    w.team[0].credits=0; advance(15);
    check(sample()==50 && sample(.96f)==50,"frozen reader");
    shot("stalled");
    w.team[0].credits=cash;
    check(w.erase(gen) && w.grid(0).brownout(),"reader battery");
    shot("outage");
    check(w.spawn(0,b::generator,b::cell(14,7)) && w.cancel(id) && w.cancel(id) && sample()==-1,"lights cancel");
    shot("cancel");
    check(!w.order(id,b::guard) && !w.order(id,b::guard),"restart queue");
    const int training=w.ticks;
    for (int i=0;i<480;++i) {
        const double t=i/2.4;
        advance(training+int(t)-w.ticks);
        check(sample(float(t-int(t)))==i%108 && !a.dispatch,"480 frame training clock");
    }
    for (bool queued:{true,false}) {
        const int start=training+(queued?200:400),base=queued?171:108;
        for (int i=0;i<63;++i) {
            const double time=i/2.4;
            advance(start+int(time)-w.ticks);
            v.subTick=float(time-int(time));
            check(sample(v.subTick)==base+i,"dispatch clock");
            if (i==5 || i==16 || i==22 || i==34 || i==49 || i==62)
                shot(std::string(queued?"queued-":"last-")+std::to_string(i));
            else if (pictures) f.draw(r);
        }
        // 2.1 s is 26.25 simulation updates. No repeat of the closing pose.
        advance(start+b::doorCycle-1-w.ticks);
        check(sample(0)==base+62 && sample(.25f)==(queued?63:-1),"door handoff");
        v.subTick=0; advance(1);
        if (queued) {
            check(a.n==1 && a.work==b::doorCycle && sample()==64 && w.team[0].trained==1,"next job lights");
            shot("continued");
        }
    }
    check(!a.n && sample()==-1 && w.team[0].trained==2,"final lights off");
    shot("finished");
    a.hp=a.def().hp/4;
    check(!w.order(id,b::guard) && !w.order(id,b::guard),"damaged doors");
    advance(210);
    shot("damaged");
    const int before=sample();
    check(before==171+24 && w.cancel(id) && sample()==108+24,"cancel without resetting door");
    shot("cancel-tail");
    advance(17);
    check(sample()==-1 && w.team[0].trained==3 && !a.n,"paid recruit completes");
    if (!pictures) {
        v.reset(2); v.tab=1;
        const int bar=w.spawn(0,b::hrc,b::cell(10,10));
        check(bar && w.spawn(0,b::generator,b::cell(20,20)),"training panel");
        for (int x=10;x<=12;++x) {
            const int block=w.spawn(0,b::guard,b::cell(x,13));
            check(block!=0,"panel blockers");
            w.get(block)->action=b::guarding;
        }
        v.selected={bar};
        w.team[0].credits=b::cost(b::guard);
        v.choose(b::guard); v.choose(b::trooper);
        advance(200);
        auto menu=v.items();
        check(menu[0].detail=="DISPATCHING" && menu[1].detail=="NO FUNDS","separate paid and unfunded");
        f.draw(r);
        advance(80);
        menu=v.items();
        check(menu[0].detail=="EXIT BLOCKED" && menu[1].detail=="NO FUNDS","blocked visible in TRAIN");
        f.draw(r);
        click(f,1135,158,true);
        check(v.message=="ALREADY PAID   /   CLEAR THE EXIT","paid order cannot be cancelled");
        check(w.erase(w.at(b::cell(11,13))),"free exit");
        advance(1);
        check(w.team[0].trained==1 && v.items()[0].detail=="150 CR" &&
              v.items()[1].detail=="NO FUNDS","zero balance dispatch");
        advance(25);
        w.team[0].credits=300;
        v.choose(b::trooper); advance(20);
        click(f,1307,158,true); click(f,1307,158,true);
        check(v.message=="CANCELLED   /   NO CHARGE" && w.team[0].credits==270,"unpaid tail message");
        click(f,1307,158,true);
        check(v.message=="CANCELLED   /   30 CR REFUNDED" && w.team[0].credits==300,"refund message");
        std::printf("BARRACKS panel=ok zero-cash=ok refund=ok\n");
    }
    std::printf("BARRACKS T40 guard=480 dispatch=63 queued=63 stall=ok reader=ok cancel=ok trained=3\n");
}
// Only remove files created inside a brand-new, isolated test folder.
static void cleanTrialReplays(const std::filesystem::path& dir) {
    for (const auto& item:basin::ui::listReplays(dir))
        check(std::filesystem::remove(item.file),"trial replay cleanup");
    std::filesystem::remove(dir/"replays");
}
// Construct a V1 tape in the isolated smoke directory. A held AI job
// distinguishes the original campaign rules, and sight distinguishes the
// later vision revision. No player recordings are part of the test data.
static void legacyReplayCheck(const std::filesystem::path& root) {
    namespace b=wi::basin;
    const auto path=root/"legacy.wir";
    {
        b::ui::View old(root);
        old.spectator=true; old.rules=b::Rules::facings; old.tool=b::vts;
        SDL_Event e{}; e.type=SDL_EVENT_KEY_DOWN; e.key.key=SDLK_R;
        old.process(e,SDL_KMOD_NONE);
        check(old.placementFacing()==1,"v6 recorded R");
        e.key.mod=SDL_KMOD_SHIFT;
        old.process(e,SDL_KMOD_SHIFT);
        check(old.placementFacing()==0,"v6 recorded shift R");
    }
    auto start=b::Match::begin({b::Mode::skirmish,1,2,5000,2,7},Front::installedMaps());
    const int yard=start.world.first(1,b::hq);
    check(yard && !start.world.order(yard,b::generator),"old AI queue");
    start.world.get(yard)->enabled=0;
    const auto before=b::encode(start);
    auto writeFixture=[&](const b::Match& last,int revision) {
        const auto after=b::encode(last);
        const auto tag=revision?std::to_string(revision)+" ":"";
        const auto body="1 4 0 400 0 1\n"+tag+"0 0 "+std::to_string(before.size())+" "+
                        std::to_string(after.size())+" 0\n"+before+after+"\n";
        std::uint32_t sum=2166136261u;
        for (unsigned char c:body) sum=(sum^c)*16777619u;
        std::ofstream(path,std::ios::binary)<<(revision?"WI-REPLAY-2 ":"WI-REPLAY-1 ")<<sum<<"\n"<<body;
    };
    for (auto expected:{b::Rules::original,b::Rules::queues,b::Rules::vision}) {
        auto last=start;
        for (int i=0;i<400;++i) last.step(expected);
        writeFixture(last,0);
        b::ui::View v(root);
        check(v.loadReplay(path) && v.beginReplay() && v.probe,"identify old tape");
        while (v.probe) v.pumpProbe();
        check(v.playback && v.rules==expected && v.playback->world.ticks==0,"match legacy rules before playback");
        v.jumpTo(399);
        while (v.seekGoal>=0) v.pumpSeek();
        v.jumpTo(170);
        while (v.seekGoal>=0) v.pumpSeek();
        while (v.playback) v.replayTick();
        check(v.replayOk && v.match==last,"legacy timeline verified");
        if (expected==b::Rules::original) {
            writeFixture(last,int(b::currentRules)+1);
            b::ui::View future(root);
            check(!future.loadReplay(path),"unknown rules rejected");
            ++last.world.team[0].credits;
            writeFixture(last,0);
            b::ui::View mismatch(root);
            check(mismatch.loadReplay(path) && mismatch.beginReplay(),"valid mismatched archive");
            while (mismatch.probe) mismatch.pumpProbe();
            check(!mismatch.playback && !mismatch.replayOk && mismatch.match==last &&
                  mismatch.message.starts_with("REPLAY RULES MISMATCH"),"never accept a different endpoint");
        }
    }
    check(std::filesystem::remove(path),"legacy fixture cleanup");
    std::printf("REPLAY V1 campaign+queue+vision=verified seek=ok mismatch=refused future=refused\n");
}
static void replayChecks(SDL_Renderer* r,const std::filesystem::path& root,bool pictures) {
    namespace b=wi::basin;
    const auto folder=root/"replay-check";
    check(std::filesystem::create_directory(folder),"isolated replay directory");
    auto show=[&](Front& f,const char* file) {
        if (pictures) frame(f,r,(root/file).string().c_str());
        else f.draw(r);
    };
    auto seek=[](Front& f) {
        Uint64 debt=0;
        for (int n=0;n<2000 && f.field->seekGoal>=0;++n) f.advanceClock(16000000,f.rate(),debt,[]{});
        check(f.field->seekGoal<0,"seek completed");
    };
    Front f(folder);
    choose(f,3); check(f.page==Page::replays && f.menu().size()==1,"empty replay library");
    key(f,SDLK_ESCAPE); f.sandbox(false);
    auto& v=*f.field;
    check(!v.saveReplay() && !v.beginReplay(),"no empty recording");
    key(f,SDLK_A); key(f,SDLK_1,SDL_KMOD_CTRL);
    click(f,450,315,true);
    key(f,SDLK_F12,SDL_KMOD_SHIFT);
    for (int i=0;i<400;++i) v.step();
    key(f,SDLK_F2); key(f,SDLK_F4);
    click(f,1370,103); click(f,1120,279);
    for (int i=0;i<100;++i) v.step();
    const auto original=v.match;
    const auto orders=v.tape.size();
    const auto n=v.world.ticks;
    key(f,SDLK_F5,SDL_KMOD_SHIFT);
    check(!v.playback && b::ui::listReplays(folder).size()==1,"manual sandbox archive");
    v.speed=4; v.phase=13;
    key(f,SDLK_F5); key(f,SDLK_SPACE);
    check(v.playback && v.replayPaused && !f.rate(),"pause replay");
    key(f,SDLK_PERIOD); check(v.playback->world.ticks==1,"single replay tick");
    key(f,SDLK_TAB); check(v.replaySpeed==2 && v.speed==4,"independent replay speed");
    key(f,SDLK_RIGHT,SDL_KMOD_SHIFT); seek(f);
    check(v.playback->world.ticks==126,"ten second jump");
    SDL_Event drag{};
    drag.type=SDL_EVENT_MOUSE_BUTTON_DOWN; drag.button.button=SDL_BUTTON_LEFT;
    drag.button.x=310; drag.button.y=821; f.event(drag);
    drag.type=SDL_EVENT_MOUSE_MOTION; drag.motion.x=720; drag.motion.y=821; f.event(drag);
    check(v.scrubbing && v.seekGoal==250 && v.playback->world.ticks==126,"drag previews without simulation");
    drag.type=SDL_EVENT_MOUSE_BUTTON_UP; drag.button.button=SDL_BUTTON_LEFT;
    drag.button.x=720; drag.button.y=821; f.event(drag);
    seek(f);
    check(v.playback->world.ticks==250,"timeline midpoint");
    const auto halfway=v.playback->match;
    key(f,SDLK_F2); key(f,SDLK_F4);
    key(f,SDLK_F6); key(f,SDLK_F9); click(f,400,330,true); click(f,1290,782);
    show(f,"replay-player.png");
    check(v.playback->match==halfway && v.fullVision && v.watching()==1 &&
        !std::filesystem::exists(folder/"basin-v6.sav"),"spectator controls cannot issue orders or save");
    v.jumpTo(n-2); seek(f);
    const auto nearEnd=v.playback->match;
    check(!v.checkpoints.empty(),"cached seek");
    v.jumpTo(390); seek(f); v.jumpTo(n-2); seek(f);
    check(v.playback->match==nearEnd,"seek across recorded commands");
    key(f,SDLK_0); seek(f); check(v.playback->world.ticks==0,"seek back to start");
    click(f,720,821); seek(f);
    check(v.playback->match==halfway,"rewind matches forward run");
    click(f,89,868);
    for (int i=0;i<1800 && v.playback;++i) f.tick();
    check(!v.playback && v.replayOk && v.paused && v.speed==4 && v.phase==13 && v.match==original && v.tape.size()==orders,
          "verified after seeks, live game unchanged");

    Front g(folder);
    choose(g,3); check(g.library.size()==1,"reopen library");
    choose(g,0); check(g.field && g.field->playback && g.field->fromFile,"open archived sandbox");
    check(!g.field->probe && g.field->rules==b::currentRules,"pinned replay rules");
    SDL_Event lost{}; lost.type=SDL_EVENT_WINDOW_FOCUS_LOST; g.event(lost);
    check(g.field->playback && !g.rate(),"focus loss pauses without quitting");
    key(g,SDLK_SPACE);
    for (int i=0;i<3000 && g.field;++i) g.tick();
    check(!g.field && g.page==Page::replays && g.note=="REPLAY VERIFIED","archive completion to library");
    choose(g,0);
    g.field->playback->drag=true;
    g.field->playback->fit({1920,1080,1});
    check(g.field->playback->drag,"observer resize cannot cancel a recorded selection");
    key(g,SDLK_ESCAPE);
    check(g.page==Page::replays && !g.field,"stop archive");
    const auto file=g.library[0].file;
    { std::ofstream bad(file,std::ios::app|std::ios::binary); bad<<"broken"; }
    choose(g,0); check(!g.field && g.page==Page::replays && g.note=="REPLAY DAMAGED OR INCOMPATIBLE","refuse damage");
    key(g,SDLK_ESCAPE);
    g.fixedSeed=21;
    auto settings=g.setup; settings.map=1; g.start(settings);
    key(g,SDLK_F4);
    for (int i=0;i<170;++i) g.field->step();
    check(g.save(1) && g.load(1,false),"loaded replay origin");
    key(g,SDLK_F12); click(g,1110,161);
    for (int i=0;i<260;++i) g.field->step();
    click(g,223,865);
    check(b::ui::listReplays(folder).size()==2,"manual match recording button");
    Front h(folder);
    choose(h,3);
    show(h,"replay-library.png");
    choose(h,0);
    check(h.field && h.field->playback && h.field->anchor->world.ticks==170 && h.field->world.sides()==4,"four player archive");
    show(h,"replay-glacier.png");
    for (int i=0;i<1500 && h.field;++i) h.tick();
    check(!h.field && h.page==Page::replays && h.note=="REPLAY VERIFIED","loaded match verified with AI");
    cleanTrialReplays(folder);
    check(std::filesystem::remove(folder/"match-2.sav"),"trial replay save cleanup");
    check(std::filesystem::remove(folder),"replay fixture cleanup");
    std::printf("REPLAY library=ok seek=ok steps=ok observer=ok damage=refused sandbox=ok loaded4=ok\n");
}
static void fieldCommandCheck(SDL_Renderer* r,const std::filesystem::path& root,bool pictures) {
    namespace b=wi::basin;
    using V=b::ui::View;
    Front f(root);
    f.sandbox(false);
    auto& v=*f.field;
    v.reset(2);
    auto& w=v.world;
    auto place=[&](int k,int x,int y) {
        int id=w.spawn(0,k,b::cell(x,y));
        check(id>0,"command fixture");
        return id;
    };
    const int gen=place(b::generator,7,4),soldier=place(b::guard,10,9),miner=place(b::bullpup,13,9);
    const int mobile=place(b::dominion,16,9),special=place(b::raider,19,9),tower=place(b::gatling,12,4);
    auto show=[&](const char* label) {
        v.until=0;
        if (pictures) frame(f,r,(root/(std::string("controls-")+label+".png")).string().c_str());
        else f.draw(r);
    };
    auto allowed=[&](V::Command which){return v.canCommand(which,v.focus());};
    check(!allowed(V::stopOrder) && !allowed(V::sellOrder) && allowed(V::saveOrder),"nothing selected");
    for (int i=0;i<4;++i) {
        click(f,1100.f+86*i,103);
        check(v.tab==i && !v.items().empty(),"tab geometry");
    }
    click(f,1090,103);
    v.selected={miner};
    show("miner");
    check(v.primary(v.focus())==V::mineOrder && !allowed(V::fireMode) && !allowed(V::advanceOrder),"miner actions");
    key(f,SDLK_F); key(f,SDLK_D); key(f,SDLK_H); click(f,1300,822);
    check(w.get(miner)->action==b::idle && v.tool<0 && !v.assault,"inactive commands stay inactive");
    key(f,SDLK_M); check(w.get(miner)->action==b::seek,"M mines");
    key(f,SDLK_S); click(f,1300,748); check(w.get(miner)->action==b::seek,"mine button");
    v.selected={mobile};
    key(f,SDLK_H); key(f,SDLK_F); key(f,SDLK_M);
    check(v.tool<0 && !v.assault && !allowed(V::fireMode),"no implicit deploy");
    key(f,SDLK_D); check(v.tool==b::ui::unfold,"D deploy");
    key(f,SDLK_ESCAPE); click(f,1300,748); check(v.tool==b::ui::unfold,"deploy button");
    key(f,SDLK_ESCAPE);
    v.selected={special};
    check(!allowed(V::fireMode) && !allowed(V::advanceOrder),"raider has no gun");
    v.selected={soldier};
    show("guard");
    check(!allowed(V::sellOrder) && !allowed(V::repairOrder) && allowed(V::advanceOrder),"guard actions");
    key(f,SDLK_M); key(f,SDLK_D); click(f,1300,782); click(f,1120,782);
    check(w.get(soldier) && !v.assault && v.tool<0,"no mining, deploy or sale for guard");
    key(f,SDLK_H); check(w.get(soldier)->action==b::guarding,"hold fire");
    click(f,1300,822); check(w.get(soldier)->action==b::idle,"fire toggle");
    v.selected={miner,mobile,special,soldier};
    key(f,SDLK_F); check(v.assault,"mixed advance");
    click(f,400,310);
    check(w.get(soldier)->action==b::sweep && w.get(miner)->action==b::seek &&
          w.get(mobile)->action==b::idle && w.get(special)->action==b::idle,"only fighters advance");
    v.selected={tower};
    check(allowed(V::fireMode) && !allowed(V::advanceOrder),"tower actions");
    v.selected={gen};
    check(!allowed(V::repairOrder) && allowed(V::sellOrder),"intact structure");
    w.get(gen)->hp-=10;
    show("repair");
    click(f,1120,782); check(w.get(gen)->repair,"repair button");
    key(f,SDLK_R); check(!w.get(gen)->repair,"repair shortcut");
    v.selected={gen,tower}; click(f,1300,782);
    check(w.get(gen) && w.get(tower),"no sale of mixed selection");
    key(f,SDLK_F1); show("help"); key(f,SDLK_ESCAPE);
    std::printf("CONTROLS eligibility=ok FMD=separate mixed=ok repair=ok tabs=4\n");
}
// Local art review only. Alternate paired runs of the same work poses.
// The reference retains the previous blend path and reflection bounds.
static void yardWorkReview(SDL_Renderer* r,wi::basin::ui::YardArt& art) {
    using Clock=std::chrono::steady_clock;
    for (float zoom:{1.f,2.f}) for (float darkness:{0.f,1.f}) {
        const int trials=darkness>0?2:4;
        check(SDL_SetRenderScale(r,zoom,zoom),"yard scale");
        double ms[2]{};
        std::vector<Uint8> reference;
        int compared=0;
        for (int trial=0;trial<trials;++trial) for (int pass=0;pass<2;++pass) {
            const int fast=pass^(trial%2);
            art.referenceUpdates(!fast);
            for (int frame=-3;frame<36;++frame) {
                check(SDL_SetRenderDrawColor(r,90,120,70,255) && SDL_RenderClear(r),"yard background");
                const auto start=Clock::now();
                for (int i=0;i<4;++i) {
                    const double t=(160+trial*39+frame+i*13)*12.5/30;
                    wi::basin::ui::YardClock clock(t,t);
                    clock.stalled=frame==19;
                    check(art.draw(r,10.f+158*i,10.f,wi::basin::paintBase+i,0,clock,darkness,true),"yard work");
                }
                check(SDL_FlushRenderer(r),"yard flush");
                if (frame<0) continue;
                ms[fast]+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
                if (frame%6) continue;
                using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
                Surface s(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
                check(bool(s),"yard readback");
                Surface c(SDL_ConvertSurface(s.get(),SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
                check(bool(c),"yard conversion");
                const auto* data=static_cast<Uint8*>(c->pixels);
                const auto bytes=c->h*c->pitch;
                const auto offset=std::size_t(frame/6)*bytes;
                if (!pass) {
                    if (!frame) reference.resize(std::size_t(bytes)*6);
                    std::copy_n(data,bytes,reference.data()+offset);
                } else {
                    check(std::equal(data,data+bytes,reference.data()+offset),"yard work pixels differ");
                    ++compared;
                }
            }
        }
        const int frames=trials*36;
        std::printf("YARD WORK zoom=%.0f dark=%.0f count=4 frames=%d reference=%.3fms fast=%.3fms identical=%d\n",
                    zoom,darkness,frames,ms[0]/frames,ms[1]/frames,compared);
    }
    art.referenceUpdates(false);
    check(SDL_SetRenderScale(r,1,1),"reset yard scale");
}
void reviewRendering(SDL_Window* window,SDL_Renderer* r,bool gpu) {
    namespace b=wi::basin;
    const auto root=std::filesystem::path("Render-review-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"render review directory");
    const char* name=SDL_GetRendererName(r);
    check(name && gpu==(std::strcmp(name,"software")!=0),"unexpected renderer or software fallback");
    SDL_SetRenderVSync(r,0);
    int vsync=-1;
    SDL_GetRenderVSync(r,&vsync);
    std::printf("RENDER driver=%s vsync=%d directory=%s\n",name,vsync,root.string().c_str());
    healthBarCheck(r,root);
    fourPlayerCheck(r,root,true);
    fieldCommandCheck(r,root,true);
    replayChecks(r,root,true);
    Front f(root);
    choose(f,0); choose(f,3);
    auto& v=*f.field;
    auto& w=v.world;
    v.art.load(r);
    v.art.sharp=v.showArt=true;
    check(v.art.reactor.ready() && v.art.yard.ready(),"missing R21 or T24 art");
    yardWorkReview(r,v.art.yard);
    barracksReview(f,r,root,true);
    v.reset(2);
    smokeBoundary(r,v,root);
    nightMaterialCheck(r,v);
    haloCheck(r,v);
    std::vector<Uint8> firstZoom;
    auto save=[&](const std::string& stem,int visit=0) {
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        check(image && SDL_SavePNG(image.get(),(root/(stem+".png")).string().c_str()),"review scene");
        if (visit!=1 && visit!=5) return;
        image.reset(SDL_ConvertSurface(image.get(),SDL_PIXELFORMAT_RGBA32));
        check(image && image->w==1440 && image->h==900,"zoom review surface");
        // Ignore UI timestamps, platform alpha and row padding.
        std::vector<Uint8> rgb;
        rgb.reserve(1022*700*3);
        for (int y=94;y<794;++y) {
            const auto* row=static_cast<Uint8*>(image->pixels)+y*image->pitch;
            for (int x=25;x<1047;++x) for (int k=0;k<3;++k) rgb.push_back(row[x*4+k]);
        }
        if (visit==1) firstZoom.swap(rgb);
        else check(rgb==firstZoom,"yard zoom round trip changed pixels");
    };
    auto scene=[&] {
        v.reset(2); v.cam.zoom=3; v.center(b::cell(11,7)); v.x=1050; v.y=99; w.light={3,0};
        const int yard=w.spawn(0,b::hq,b::cell(8,6));
        check(yard && w.spawn(0,b::generator,b::cell(14,7)) && !w.order(yard,b::hrc,b::cell(9,2)),"build scene");
        return yard;
    };
    // Four zoom levels, a moving cable and a welding pose. Switch back to
    // the original scale and confirm the cached sample is still identical.
    const int yard=scene();
    key(f,SDLK_V); v.until=0; f.draw(r); save("health-auto");
    key(f,SDLK_V); v.until=0;
    for (int pose:{0,38,189,270}) {
        const double tick=pose*12.5/30;
        while (w.ticks<int(tick)) v.step();
        v.subTick=float(tick-int(tick));
        check(b::ui::YardClock::at(w,*w.get(yard),v.subTick).work==(pose==270?150:pose),"crane pose");
        int visit=0;
        for (int percent:{100,150,200,300,100}) {
            v.cam.zoom=percent*.01f;
            v.center(b::cell(11,7));
            f.draw(r);
            ++visit;
            save("crane-"+std::to_string(pose)+"-"+std::to_string(percent)+(visit==5?"-repeat":""),visit);
            check(SDL_RenderPresent(r),"pose present");
        }
    }
    std::printf("CRANE poses=4 scales=100,150,200,300,100 map_rgb=identical\n");
    for (int native=0;native<=(gpu?1:0);++native) {
        if (native) {
            const auto* desktop=SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window));
            if (!desktop || (desktop->w==1440 && desktop->h==900)) break;
            check(SDL_SetWindowSize(window,desktop->w,desktop->h) && SDL_SyncWindow(window),"GPU resize");
            SDL_PumpEvents();
            f.fit(r);
        }
        int width=0,height=0;
        check(SDL_GetRenderOutputSize(r,&width,&height),"review output size");
        for (int n:{0,100,200,500}) {
            if (!n) scene();
            else {
                v.reset(2); v.cam={}; w.light={3,0};
                for (int i=0;i<n;++i) {
                    const int id=w.spawn(0,b::eagle+i%7,b::cell(1+i%29,1+i/29));
                    check(id && !w.direct(id,b::cell(47,1+i/29)),"review convoy");
                }
            }
            std::vector<double> ms;
            for (int i=0;i<144;++i) {
                const double tick=i*12.5/60;
                while (w.ticks<int(tick)) v.step();
                v.subTick=float(tick-int(tick));
                const auto start=SDL_GetTicksNS();
                f.draw(r);
                check(SDL_RenderPresent(r),"night present");
                if (i>=24) ms.push_back((SDL_GetTicksNS()-start)/1e6);
            }
            f.draw(r);
            if (n==0 || n==500) save("load-"+std::to_string(width)+"-"+std::to_string(n));
            check(w.safe() && (!n || w.legs),"night scene safety");
            std::sort(ms.begin(),ms.end());
            std::printf("NIGHT LOAD %dx%d vehicles=%d frames=120 median_ms=%.3f p95_ms=%.3f max_ms=%.3f\n",
                        width,height,n,(ms[59]+ms[60])/2,ms[113],ms.back());
        }
    }
    std::printf("RENDER complete driver=%s\n",name);
}
static void daylightCheck(SDL_Renderer* r,const std::filesystem::path& root,const wi::basin::ui::Art* library=nullptr) {
    namespace b=wi::basin;
    Front f(root);
    choose(f,0); choose(f,3);
    auto& v=*f.field;
    if (library) v.art=*library;
    v.reset(1);
    auto& w=v.world;
    auto pixels=[&](SDL_Rect region) {
        v.until=0; f.draw(r);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> img(SDL_RenderReadPixels(r,&region),SDL_DestroySurface);
        check(img && img->w==region.w && img->h==region.h,"lighting probe");
        std::vector<Uint8> out;
        for (int j=0;j<img->h;++j) {
            auto* p=static_cast<Uint8*>(img->pixels)+j*img->pitch;
            out.insert(out.end(),p,p+4*img->w);
        }
        return out;
    };
    const SDL_Rect radar{1081,448,128,128},field{25,93,980,690};
    if (library) std::printf("LIGHTING review=outposts\n");
    const auto map=pixels(radar),day=pixels(field);
    key(f,SDLK_F12); click(f,522,867);
    const auto nightFrame=pixels(field);
    check(nightFrame!=day && w.light==b::Daylight{3,0} && pixels(radar)==map,"night and ungraded minimap");
    v.present(.8f);
    check(pixels(field)==nightFrame,"paused night moved");
    click(f,650,864);
    check(w.light==b::Daylight{3,1},"mouse preview length");
    for (int i=0;i<400;++i) {
        const auto a=b::ui::sky(i*.01),z=b::ui::sky((i+1)*.01);
        const bool setting=i>=100 && i<300;
        const float gain=b::ui::lampLevel(z.darkness)-b::ui::lampLevel(a.darkness);
        check((setting?gain:-gain)>=0 && std::abs(gain)<.012f,"lamp response reversed or jumped");
        check(std::abs(a.darkness-z.darkness)<.02f && std::abs(a.red-z.red)<4 &&
              std::abs(a.green-z.green)<4 && std::abs(a.blue-z.blue)<4 &&
              std::abs(a.hazeR-z.hazeR)<1 && std::abs(a.hazeG-z.hazeG)<1 &&
              std::abs(a.hazeB-z.hazeB)<1,"sunlight discontinuity");
    }
    v.reset(2); v.cam={};
    const int deposit=b::cell(6,6);
    const SDL_Rect patch{24+6*32,92+6*32,32,32};
    // Hold animation and simulation still. On a four-minute cycle each
    // eighth is 375 ticks, starting at dawn and wrapping through midnight.
    auto phaseAt=[&](int slot) {
        w.light=slot%2?b::Daylight{0,4,w.ticks-375*slot}:b::Daylight{slot/2,0};
        check(w.light.validAt(w.ticks) && w.light.position(w.ticks)==slot*.5,"phase midpoint");
    };
    constexpr float dark[8]{.5f,.15625f,0,.15625f,.5f,.84375f,1,.84375f};
    for (int i=0;i<8;++i) {
        const auto sky=b::ui::sky(i*.5);
        check(sky.darkness==dark[i],"day/night baseline");
        std::printf("SKY slot=%d daylight=%.2f lamps=%.2f\n",i,100*(1-sky.darkness),
                    100*b::ui::lampLevel(sky.darkness));
    }
    for (auto biome:b::ui::biomes) {
        v.biome=biome;
        int level[8]{};
        for (int slot=0;slot<8;++slot) {
            phaseAt(slot); f.draw(r);
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> img(SDL_RenderReadPixels(r,&patch),SDL_DestroySurface);
            check(img && img->w==patch.w && img->h==patch.h,"night terrain probe");
            int sum=0;
            for (int j=0;j<patch.h;++j) for (int i=0;i<patch.w;++i) {
                Uint8 red{},green{},blue{},alpha{};
                check(SDL_ReadSurfacePixel(img.get(),i,j,&red,&green,&blue,&alpha),"terrain brightness");
                sum+=red+2*green+blue;
            }
            level[slot]=sum/(4*patch.w*patch.h);
        }
        const int dawn=level[0],noon=level[2],dusk=level[4],midnight=level[6];
        check(midnight>15 && midnight*2<noon && midnight<dawn && midnight<dusk,"night terrain contrast");
        for (int i=0;i<8;++i)
            check(std::abs(level[i]-(noon+(midnight-noon)*dark[i]))<=5,"terrain off daylight curve");
        std::printf("AMBIENT %s dawn=%d morning=%d noon=%d afternoon=%d dusk=%d evening=%d night=%d predawn=%d\n",
                    b::ui::terrainName(biome),dawn,level[1],noon,level[3],dusk,level[5],midnight,level[7]);
    }
    v.biome=b::ui::Biome::grass; w.light={1,0};
    const auto plain=pixels(patch);
    check(w.paint(deposit,50),"place test deposit");
    const auto rich=pixels(patch);
    w.ore[deposit]=30;
    const auto medium=pixels(patch);
    w.ore[deposit]=10;
    const auto low=pixels(patch);
    w.ore[deposit]=0;
    check(rich!=medium && medium!=low && rich!=low && low!=plain && pixels(patch)==plain,
          "ore levels and depletion");
    w.fog=1;
    const auto hidden=pixels(patch);
    w.ore[deposit]=50;
    check(pixels(patch)==hidden,"ore leaked through fog");
    std::printf("ORE procedural=3 depleted=clear fog=hidden\n");
    // An unlit corner inside the visible region must have exactly the
    // same terrain values as full vision, right up to the fog boundary.
    v.reset(2);
    for (int j=0;j<6;++j) for (int i=0;i<8;++i) w.sight[b::cell(i,j)]=5;
    for (float zoom:{1.f,1.15f,3.f}) {
        v.cam={0,0,zoom};
        const int corner=b::cell(8,6);
        const auto end=v.toScreen({v.px(corner),v.py(corner)});
        const SDL_Rect edge{int(std::round(end.x))-64,int(std::round(end.y))-64,64,64};
        const SDL_Rect unseen{edge.x+65,edge.y+65,24,24};
        w.light={1,0}; w.fog=2;
        const auto shroud=pixels(unseen);
        for (int phase:{0,2,3}) {
            w.light={phase,0}; w.fog=0;
            const auto clear=pixels(edge);
            for (int mode:{1,2}) {
                w.fog=mode;
                check(pixels(edge)==clear,"glowing fog boundary");
                check(pixels(unseen)==shroud,"light reached unexplored ground");
            }
        }
    }
    std::printf("FOG edges=ambient unseen=opaque modes=modern+classic zooms=3 phases=3\n");
    v.reset(2); v.cam={}; w.fog=1; w.light={3,0};
    for (int j=0;j<22;++j) for (int i=0;i<14;++i) w.sight[b::cell(i,j)]=5;
    const auto empty=pixels(field);
    const int enemy=w.spawn(1,b::eagle,b::cell(14,8));
    check(enemy!=0,"hidden lamp vehicle");
    w.get(enemy)->dir=6;
    check(pixels(field)==empty,"enemy light leaked through fog");
    w.fog=0;
    const auto west=pixels(field);
    w.get(enemy)->dir=2;
    check(pixels(field)!=west,"headlight direction");
    std::printf("LIGHTING sky=continuous minimap=identical pause=ok fog=hidden headlights=ok\n");
    using b::ui::GeneratorClock;
    using b::ui::YardClock;
    for (int i=0;i<=2160;++i) {
        const double t=i*12.5/90;
        const YardClock work(t,t),idle(t);
        check(work.work==i/3%360 && !idle.work && work.fan==i/3%30 &&
              work.cool==i/3%38 && idle.cool==work.cool && idle.fan==work.fan && work.blink==GeneratorClock(t).blink,"yard independent clocks");
    }
    {
        auto fieldWorld=b::World::start();
        auto* yard=fieldWorld.get(fieldWorld.first(0,b::hq));
        check(yard && !fieldWorld.order(yard->id,b::generator),"yard job");
        // A yard counts work in hundredths of an update at full pace.
        for (int paid:{78,94}) {
            while (yard->work<paid*100 && fieldWorld.ticks<b::duration(b::generator)) fieldWorld.step();
            const auto running=YardClock::at(fieldWorld,*yard,0);
            check(yard->work==paid*100 && running.work==(paid==78?187:225) && running.welding() &&
                  !b::ui::intensity(*yard,true,fieldWorld.ticks),"yard progress");
            // Insufficient for the next installment, including a nonzero balance.
            fieldWorld.team[0].credits=paid==78?0:1;
            const auto held=YardClock::at(fieldWorld,*yard,.9f);
            fieldWorld.step();
            const auto paused=YardClock::at(fieldWorld,*yard,.9f);
            check(held.stalled && !held.welding() && !paused.welding() && held.work==running.work &&
                  paused.work==held.work && held.fan!=paused.fan && held.cool!=paused.cool,"yard funding stall");
            fieldWorld.team[0].credits=1000;
            const auto resumed=YardClock::at(fieldWorld,*yard,0);
            check(resumed.work==running.work && resumed.welding(),"yard resume");
            fieldWorld.step();
            check(yard->work==(paid+1)*100,"yard construction tick");
        }
        check(fieldWorld.cancel(yard->id) && YardClock::at(fieldWorld,*yard,.9f).stalled,"yard hold");
        check(fieldWorld.cancel(yard->id) && !YardClock::at(fieldWorld,*yard,.9f).work,"yard cancel");
    }
    {
        auto fieldWorld=b::World::start();
        const int id=fieldWorld.first(0,b::hq);
        check(!fieldWorld.order(id,b::generator),"start T48 job");
        for (int i=0;i<125;++i) fieldWorld.step();
        fieldWorld.team[0].credits=0;
        const auto craneAt=[&] { return YardClock::at(fieldWorld,*fieldWorld.get(id),0); };
        check(fieldWorld.finished(0) && craneAt().work==180 && craneAt().lift && !craneAt().stalled,"READY starts dry exit");
        check(!fieldWorld.place(0,b::cell(1,6)),"place during recovery");
        for (int i=1;i<=50;++i) {
            fieldWorld.step();
            const int frame=i*12/5;
            const auto clock=craneAt();
            check(clock.work==(frame<27?180-frame:frame<117?270+frame-27:0) &&
                  clock.lift==(frame<27) && !clock.welding() && !clock.stalled,"unfunded return after placement");
        }
    }
    std::printf("YARD 4x4 T48 start=5s weld=4s finish=3s fan=30fps beacon=shared stalls=dark resume=ok cancel=idle\n");
    for (int i=0;i<240;++i) {
        const GeneratorClock clock(i*12.5/60);
        const int phase=i/2%60;
        const int pulse=phase<=15?phase:phase<45?15:phase-30;
        check(clock.rotor==i/2%60 && clock.blink==pulse && clock.cool==i/2%38,"generator game clock");
    }
    v.reset(1); key(f,SDLK_SPACE);
    // Switching speed does not reset animation time. Two seconds realign
    // the rotor and beacon, but the 38-sample entrance loop keeps its phase.
    int elapsedSeconds=0;
    for (int speed:{1,2,4,8}) {
        check(f.rate()==speed,"warning light game speed");
        for (int second=1;second<=2;++second) {
            const Uint64 realNs=1000000000ULL/speed;
            Uint64 debt=realNs*60*f.rate();
            while (f.consumeTime(debt)) {}
            v.present(0);
            const GeneratorClock clock(w.ticks+v.subTick);
            ++elapsedSeconds;
            check(clock.rotor==(second==1?30:0),"generator 30 rpm across speed changes");
            check(clock.blink==(second==1?15:0),"lamp period at speed");
            check(clock.cool==elapsedSeconds*30%38,"entrance phase across speed changes");
            const YardClock construction(w.ticks+v.subTick,w.ticks+v.subTick);
            check(construction.work==elapsedSeconds*30%360 && construction.fan==0 &&
                  construction.cool==clock.cool && construction.blink==clock.blink,"yard speed change");
        }
        key(f,SDLK_TAB);
    }
    key(f,SDLK_SPACE);
    b::World site;
    const int power=site.spawn(0,b::generator,b::cell(60,60));
    check(power && site.at(b::cell(61,61))==power && !site.at(b::cell(62,61)) &&
          !site.at(b::cell(61,62)) && site.fits(b::generator,b::cell(62,62)),"generator 2x2");
    for (int hp:{200,50}) {
        auto& a=*site.get(power);
        a.hp=hp;
        check(b::ui::intensity(a,true,15)==0 && b::ui::intensity(a,false,15)==1,"main power circuit");
    }
    std::printf("GENERATOR footprint=2x2 rpm=30 blink_hz=0.5 speeds=1+2+4+8 main_outage=off\n");
    if (!library) return;
    check(v.art.reactor.ready(),"private generator pack");
    const auto& reactor=v.art.reactor;
    check(reactor.lamps(0).size()==11 && reactor.lamps(1).size()==7 && reactor.lamps(2).empty(),"Generator fixtures");
    check(reactor.beacon(GeneratorClock(0),1)==1 && reactor.beacon(GeneratorClock(6.25),1)==0 &&
          reactor.beacon(GeneratorClock(12.5),1)==0 && reactor.beacon(GeneratorClock(18.75),1)==0 &&
          reactor.beacon(GeneratorClock(25),1)==1 && reactor.beacon(GeneratorClock(0),0)==0,"warning curve");
    // Read back the actual sprite separately from the world lighting pass.
    // The rotor makes one complete turn between warning peaks.
    auto sample=[&](int state,float night,float grid,double ticks,SDL_Rect area) {
        check(SDL_SetRenderDrawColor(r,97,135,78,255) && SDL_RenderClear(r) &&
              reactor.draw(r,105,105,0,state,ticks,night,grid),"Generator sprite draw");
        area.x+=100; area.y+=100;
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
        check(image && image->w==area.w && image->h==area.h,"Generator sample");
        std::vector<Uint8> out;
        for (int j=0;j<area.h;++j) {
            auto* row=static_cast<Uint8*>(image->pixels)+image->pitch*j;
            out.insert(out.end(),row,row+area.w*4);
        }
        return out;
    };
    // The 52-degree rotor patch reaches row 35 on the 74-pixel canvas.
    // Keep the outage probe below the moving blades, including the filter margin.
    const SDL_Rect lower{0,37,74,35},fan{27,14,20,13},whole{0,0,74,74};
    // At 52 degrees the feet and rubble extend into the old 44-degree
    // sample. Check the clear rows below each silhouette and the ground
    // on both sides of its base, all inside the 74px destination.
    int maxGroundDelta=0,rawDifferences=0;
    for (int state:{0,1,2,3}) for (float night:{0.f,1.f}) {
        std::printf("GROUND generator state=%d night=%.0f\n",state,night);
        const int below=state==1?73:state==2?71:69;
        const int rows=74-below;
        const auto bottom=sample(state,night,1,0,{0,below,74,rows});
        rawDifferences+=bottom!=sample(state,night,1,0,{0,80,74,rows});
        const SDL_Rect area{100,100,74,85};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
        auto rgb=[&](int x,int y){
            Uint8 red{},green{},blue{},alpha{};
            check(image && SDL_ReadSurfacePixel(image.get(),x,y,&red,&green,&blue,&alpha),"ground colour");
            return std::array<int,3>{red,green,blue};
        };
        for (int x=0;x<74;++x) for (int y=61;y<74;++y) {
            const int edge=std::min(x,73-x);
            if (y<below && edge>=(y<67?7:16)) continue;
            const auto clear=rgb(x,y%4),base=rgb(x,y),outside=rgb(x,80+y%4);
            for (int c=0;c<3;++c) {
                maxGroundDelta=std::max(maxGroundDelta,std::abs(base[c]-outside[c]));
                if (clear[c]!=base[c] || maxGroundDelta>1)
                    std::fprintf(stderr,"ground state=%d light=%.0f xy=%d,%d channel=%d clear=%d base=%d outside=%d\n",
                                 state,night,x,y,c,clear[c],base[c],outside[c]);
                check(clear[c]==base[c] && maxGroundDelta<=1,"generator ground projection");
            }
        }
    }
    std::printf("GROUND shadows=off normal+damaged+ruin+site day+night=clear max_rgb_delta=%d raw_differences=%d\n",
                maxGroundDelta,rawDifferences);
    for (int state:{0,1}) {
        std::printf("ROTOR generator state=%d\n",state);
        int feet=0,indicators=0;
        for (const auto& point:reactor.lamps(state)) {
            if (!state && point.tint==b::ui::GeneratorLamp::ice && point.y>10) {
                check(point.indicator && std::all_of(point.emission.begin(),point.emission.end(),
                      [](float level){return level==0;}),"entrance still on main light track");
                ++indicators;
            } else check(point.emission.front()>0,"lamp without emission");
            if (point.foot) {
                check(point.tint==b::ui::GeneratorLamp::amber && point.y>20 && point.radius<12,"generator foot lamp placement or spread");
                feet|=point.x<0?1:2;
            }
        }
        check(feet==3 && indicators==(!state?2:0),"generator lamp assignment");
        for (float night:{0.f,1.f}) {
            const auto first=sample(state,night,1,0,fan);
            auto previous=first;
            for (int i=1;i<=60;++i) {
                const double age=i*12.5/30;
                const auto current=sample(state,night,1,age,fan);
                check(current!=previous && (i<60 || current==first),"Generator rotor frame or wrap");
                check(reactor.beacon(GeneratorClock(age),0)==0,"warning visible by day");
                previous=current;
            }
        }
        for (int x:{12,53}) {
            const SDL_Rect red{x,20,9,9};
            // The housing changes brightness with mains power. Compare
            // the beacon's pulse above that housing, allowing for clipping.
            int pulse[2]{};
            for (float grid:{0.f,1.f}) {
                check(sample(state,0,grid,0,red)==sample(state,0,grid,6.25,red),"day beacon lit");
                const auto high=sample(state,1,grid,0,red),trough=sample(state,1,grid,6.25,red);
                check(sample(state,1,grid,12.5,red)==trough && sample(state,1,grid,25,red)==high,
                      "Generator beacon must stay dark halfway through the turn");
                for (std::size_t i=0;i<high.size();++i) pulse[int(grid)]+=int(high[i])-int(trough[i]);
            }
            check(pulse[0]>0 && std::abs(pulse[1]-pulse[0])<pulse[0]/4,"beacon on main circuit");
        }
        const auto unpowered=sample(state,1,0,0,lower);
        check(unpowered==sample(state,1,0,6.25,lower) && unpowered==sample(state,1,0,12.5,lower) &&
              unpowered!=sample(state,1,1,0,lower),"regular lamps on outage");
        for (float grid:{0.f,1.f}) {
            const auto start=sample(state,1,grid,0,fan);
            check(start==sample(state,1,grid,12.5/60,fan) && start!=sample(state,1,grid,12.5/30,fan) &&
                  start==sample(state,1,grid,25,fan),"rotor frame duration and two-second loop");
        }
    }
    {
        // Sample the two lenses independently of the rotor and warning lamps.
        for (const float n:{0.f,1.f}) for (const int x:{29,39}) {
            const SDL_Rect door{x,51,6,7};
            const auto lit=sample(0,n,1,12.5/30,door),unlit=sample(0,n,1,6*12.5/30,door);
            check(lit!=unlit && lit==sample(0,n,1,39*12.5/30,door),"entrance missing or out of phase");
            for (int j=6;j<38;++j)
                check(sample(0,n,1,j*12.5/30,door)==unlit,"entrance gap interrupted");
            for (int state:{0,1,2,3}) for (float grid:{0.f,1.f}) {
                if (state==0 && grid) continue;
                check(sample(state,n,grid,12.5/30,door)==sample(state,n,grid,6*12.5/30,door),
                      "unexpected entrance on unpowered or damaged housing");
            }
        }
        for (int j=0;j<38*30;++j) {
            const GeneratorClock t(j*12.5/30);
            const auto gain=reactor.entrance(t,0,true);
            check((gain>0)==(j%38<6) && gain==reactor.entrance(GeneratorClock((j+38)*12.5/30),0,true) &&
                  !reactor.entrance(t,0,false) && !reactor.entrance(t,1,true) && !reactor.entrance(t,2,true),
                  "entrance independence");
        }
        std::printf("ENTRANCE fps=30 pulse=6 gap=32 period=38 cycles=30 day+night=sync outage+damage+ruin+site=off\n");
    }
    check(sample(2,1,0,0,whole)==sample(2,1,1,6.25,whole),"powered ruin");
    std::printf("Generator actual_pixels=ok rotor_samples=240 normal=9+2 damaged=5+2 day_signal=off night_signal=blink outage=red_only ruin=static\n");
    auto shot=[&](const std::string& name) {
        v.until=0; frame(f,r,(root/("light-"+name+".png")).string().c_str());
    };
    v.reset(1);
    v.cam.zoom=2; v.center(b::cell(6,9));
    for (auto biome:b::ui::biomes) {
        v.biome=biome;
        for (int i=0;i<8;++i) {
            phaseAt(i);
            if (biome==b::ui::Biome::grass && !(i%2)) shot(std::to_string(i/2));
            else shot(std::string("sky-")+b::ui::terrainName(biome)+"-"+std::to_string(i));
        }
    }
    v.biome=b::ui::Biome::grass;
    v.reset(1);
    key(f,SDLK_F12,SDL_KMOD_SHIFT); key(f,SDLK_F12,SDL_KMOD_SHIFT);
    check(w.light.minutes==1,"one minute preview");
    for (int i=1;i<=750;++i) {
        v.step();
        if (i==375) {
            check(w.light.nearest(w.ticks)==3,"automatic midnight");
            shot("cycle-night");
            b::World restored;
            check(b::decode(b::encode(w),restored) && restored==w,"night save");
        }
        if (i%25==0) f.draw(r);
    }
    check(w.light.position(w.ticks)==1 && w.safe(),"automatic day wrap");
    key(f,SDLK_F5);
    for (int i=0;i<755 && v.playback;++i) v.replayTick();
    check(v.replayOk && !v.playback,"one day replay");
    std::printf("LIGHT CYCLE ticks=750 replay=verified midnight=restored\n");
    v.reset(2);
    v.cam.zoom=3; v.center(b::cell(9,7)); v.x=1050; v.y=99;
    for (int s:{0,1}) for (int k=0;k<3;++k) {
        const int p=b::cell(5+3*k,5+s*3);
        const int id=w.spawn(s,b::generator,p);
        check(id!=0,"generator exhibit");
        if (k>0) {
            v.tab=3;
            v.choose(b::ui::damage);
            for (int j=0;j<k+2;++j) v.apply(p);
            check(k==1?w.get(id) && w.get(id)->hp==50:!w.get(id) && !w.effects.empty(),"damage and ruin");
            v.clearTool();
            v.tab=0;
        }
    }
    w.ticks=75;
    shot("generator-day");
    auto checkNoReflection=[&]() {
        const auto baseline=pixels(field);
        v.art.reactor.coolReflections=false;
        check(pixels(field)==baseline,"cool reflection without powered night lights");
        v.art.reactor.coolReflections=true;
    };
    checkNoReflection();
    w.light={3,0}; shot("generator-night");
    {
        // Record one full powered cycle from the running world, at its
        // native 30 samples/s, with no changes to simulation speed.
        const SDL_Rect region{80,208,240,208};
        for (int slot:{1,3}) {
            w.light={slot,0};
            for (int j=0;j<38;++j) {
                const double ticks=(j+190)*12.5/30;
                w.ticks=int(ticks);
                v.subTick=float(ticks-w.ticks);
                v.until=0; f.draw(r);
                using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
                Surface im(SDL_RenderReadPixels(r,&region),SDL_DestroySurface);
                const auto file=root/("entry-"+std::to_string(slot)+"-"+std::to_string(j)+".png");
                check(im && SDL_SavePNG(im.get(),file.string().c_str()),"entrance frame capture");
            }
        }
        w.ticks=75; v.subTick=0;
    }
    // Change only the indirect light. Check every changed pixel against
    // the art's silhouette, including gaps in the damaged version.
    for (auto biome:b::ui::biomes) {
        v.biome=biome;
        const std::string name=b::ui::terrainName(biome);
        v.art.reactor.coolReflections=false;
        shot("direct-"+name);
        const auto direct=pixels(field);
        v.art.reactor.coolReflections=true;
        shot("reflected-"+name);
        const auto reflected=pixels(field);
        int count[2][2]{},outside=0;
        const int origin=b::cell(5,5);
        const auto first=v.toScreen({v.px(origin)+32,v.py(origin)+32});
        for (int j=0;j<field.h;++j) for (int i=0;i<field.w;++i) {
            const int offset=4*(j*field.w+i);
            if (!std::memcmp(&direct[offset],&reflected[offset],4)) continue;
            const float x=(field.x+i+.5f-first.x)/v.scale(),y=(field.y+j+.5f-first.y)/v.scale();
            const int state=int(x>48),team=int(y>48);
            if (reactor.coverage(state,x-96*state,y-96*team)>0) ++count[team][state];
            else ++outside;
        }
        std::printf("REFLECTION %s blue=%d+%d red=%d+%d outside=%d\n",name.c_str(),
                    count[0][0],count[0][1],count[1][0],count[1][1],outside);
        check(!outside,"cold reflection on terrain");
        for (const auto& team:count) for (int lit:team) check(lit>500,"missing reflected light on casing");
    }
    v.biome=b::ui::Biome::grass;
    // Compare the same rotor and beacon phase in the composed world.
    // At 300%, the damaged twin is 288 pixels to the right. Keep the
    // rear, both flanks and the two pools separate in the regression.
    enum Probe { well,grille,entry,plateL,plateR,footL,footR,between,rear,leftGrass,rightGrass,farGround,
                 damagedL,damagedR,damagedEntry };
    auto lightLevels=[&](int side) {
        f.draw(r);
        const SDL_Rect area{25,210+288*side,600,230};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> img(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
        check(img && img->w==area.w && img->h==area.h,"generator light area");
        auto brightness=[&](int x,int y,int radius=4) {
            int total=0;
            for (int j=y-radius;j<y+radius;++j) for (int i=x-radius;i<x+radius;++i) {
                Uint8 red,green,blue,alpha;
                check(SDL_ReadSurfacePixel(img.get(),i,j,&red,&green,&blue,&alpha),"generator light pixel");
                total+=red+2*green+blue;
            }
            return total/(16*radius*radius);
        };
        return std::array{brightness(174,44),brightness(174,102),brightness(174,130),
                          brightness(99,115),brightness(248,115),brightness(133,186),brightness(215,186),
                          brightness(174,186),brightness(174,3,2),brightness(65,104),brightness(283,104),
                          brightness(12,165),brightness(421,186),brightness(503,186),brightness(462,130)};
    };
    // Isolate the work light on the same ground before and after a
    // brownout. The other grid stays powered throughout this comparison.
    int litPad[8]{};
    for (int i=0;i<8;++i) {
        phaseAt(i);
        const float peak=reactor.beacon(GeneratorClock(w.ticks),dark[i]);
        check(peak==b::ui::lampLevel(dark[i]),"beacon out of phase with building lights");
        litPad[i]=lightLevels(0)[footL];
        shot("pad-"+std::to_string(i));
    }
    phaseAt(6);
    const auto blueLit=lightLevels(0),redLit=lightLevels(1);
    const auto still=pixels(field);
    v.subTick=.8f;
    check(pixels(field)!=still,"rotor did not turn");
    v.subTick=0; check(pixels(field)==still,"animation failed to rewind");
    const auto* gen=w.get(w.first(0,b::generator));
    check(gen && b::ui::intensity(*gen,true,75)==0,"generator blackout");
    auto overload=[&](int side) {
        for (int i=0;i<9;++i)
            check(w.spawn(side,b::gatling,b::cell(30+2*i,8+side*8)),"power load");
        check(w.grid(side).brownout(),"generator grid still powered");
        const auto off=lightLevels(side);
        const auto& on=side?redLit:blueLit;
        auto gain=[&](Probe p){return on[p]-off[p];};
        std::printf("GENERATOR LIGHT side=%d fan=%d grille=%d entry=%d plates=%d,%d feet=%d,%d gap=%d "
                    "rear=%d sides=%d,%d far=%d damaged_feet=%d,%d damaged_entry=%d\n",
                    side,gain(well),gain(grille),gain(entry),gain(plateL),gain(plateR),gain(footL),gain(footR),
                    gain(between),gain(rear),gain(leftGrass),gain(rightGrass),gain(farGround),
                    gain(damagedL),gain(damagedR),gain(damagedEntry));
        for (auto p:{well,grille,entry,footL,footR,damagedL,damagedR})
            check(gain(p)>15,"generator local lamp missing");
        for (auto p:{rear,leftGrass,rightGrass,farGround})
            check(std::abs(gain(p))<=1,"generator radial glow on unlit ground");
        check(gain(between)<6 && gain(plateL)<5 && gain(plateR)<5,"generator uniform fill returned");
        check(gain(entry)>gain(damagedEntry)+25,"damaged generator entry still lit");
    };
    overload(0);
    const int peakSpill=blueLit[footL]-lightLevels(0)[footL];
    for (int i=0;i<8;++i) {
        phaseAt(i);
        const int spill=litPad[i]-lightLevels(0)[footL];
        std::printf("WORK LIGHT slot=%d gain=%d\n",i,spill);
        check(std::abs(spill-peakSpill*b::ui::lampLevel(dark[i]))<=3,"work light off daylight curve");
    }
    phaseAt(6);
    check(!w.grid(1).brownout() && lightLevels(1)==redLit && pixels(field)!=still,"outage isolation");
    shot("brownout");
    w.ticks=81; v.subTick=.25f; shot("brownout-low");
    w.ticks=87; v.subTick=.5f; shot("brownout-mid");
    w.ticks=100; v.subTick=0; shot("brownout-peak");
    w.light={1,0}; shot("day-outage");
    w.light={3,0};
    overload(1);
    shot("both-outage");
    checkNoReflection();
    w.ticks=106; v.subTick=.25f; shot("both-outage-low");
    v.subTick=0;
    v.reset(0); w.light={3,0}; v.cam.zoom=3; v.center(b::cell(4,8));
    v.tab=0; v.choose(b::generator); check(w.building(0),"generator construction");
    for (int i=0;i<60;++i) v.step();
    shot("site");
    for (int i=0;i<65;++i) v.step();
    check(w.finished(0),"generator ready");
    v.choose(b::generator); v.x=v.toScreen({v.px(b::cell(1,6))+12,0}).x;
    v.y=v.toScreen({0,v.py(b::cell(1,6))+12}).y;
    shot("placement");
    v.apply(b::cell(1,6));
    check(w.grid(0).power==40,"generator output");
    shot("finished");
    v.reset(2); w.light={3,0}; v.cam={0,0,1.5f};
    check(w.spawn(0,b::generator,b::cell(6,5)) && w.spawn(1,b::generator,b::cell(11,5)),"fog exhibit");
    w.reveal();
    for (int j=4;j<9;++j) for (int i=13;i<16;++i) w.sight[b::cell(i,j)]|=1;
    w.fog=1; shot("fog-modern");
    w.fog=2; shot("fog-classic");
    const auto& yard=v.art.yard;
    check(yard.ready(),"private yard pack");
    for (int i=0;i<360;++i) {
        YardClock clock;
        clock.work=i;
        check(clock.welding()==(yard.lights(clock).arc>0),"built-in weld timing");
    }
    const auto& crane=yard.lights({}).crane;
    check(crane.ground.y-crane.lens.y>15 && yard.lamps()[b::ui::YardLamp::flood].ground.x<-20,
          "yard projected lamp targets");
    // Visit the full track with both sets of work and fan deltas. Exercise
    // random access to both skies without keeping hundreds of GPU textures.
    for (int state:{0,1}) {
        const auto start=SDL_GetTicksNS();
        for (int i=0;i<360;++i) {
            const YardClock pose(i*12.5/30,i*12.5/30);
            check(pose.work==i && yard.draw(r,108,108,state,state,pose,.5f,true) &&
                  SDL_FlushRenderer(r),"yard material timeline");
        }
        std::printf("YARD state=%d frames=360 mean_sprite_ms=%.3f\n",state,
                    double(SDL_GetTicksNS()-start)/360e6);
    }
    auto yardPixels=[&](int state,float darkness,bool powered,YardClock pose,int side=0) {
        check(SDL_SetRenderDrawColor(r,97,135,78,255) && SDL_RenderClear(r) &&
              yard.draw(r,108,108,side,state,pose,darkness,powered),"yard sprite");
        const SDL_Rect area{100,100,144,144};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> img(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
        check(img && img->w==144 && img->h==144,"yard readback");
        std::vector<Uint8> out;
        for (int j=0;j<144;++j) {
            const auto* row=static_cast<const Uint8*>(img->pixels)+j*img->pitch;
            out.insert(out.end(),row,row+144*4);
        }
        return out;
    };
    for (int state:{0,1}) {
        {
            YardClock bright(0),dim(0);
            bright.cool=1; dim.cool=6;
            for (const float light:{0.f,1.f}) {
                const auto hi=yardPixels(state,light,true,bright),lo=yardPixels(state,light,true,dim);
                check(yardPixels(state,light,false,bright)==yardPixels(state,light,false,dim),"yard cold outage");
                int lamps[2]{},fringe[2]{};
                for (int y=0;y<144;++y) for (int x=0;x<144;++x) {
                    const int p=4*(y*144+x);
                    if (std::equal(hi.begin()+p,hi.begin()+p+3,lo.begin()+p)) continue;
                    // T45 CoolMask centres on the two angled sides of the gate.
                    const auto left=std::hypot(x+.5f-59,y+.5f-77.5f);
                    const auto right=std::hypot(x+.5f-68.2f,y+.5f-84.8f);
                    const int lens=int(right<left);
                    const auto distance=std::min(left,right);
                    check(distance<9,"gate spill outside entrance");
                    ++lamps[lens];
                    if (distance>3.5f) ++fringe[lens];
                }
                check(lamps[0] && lamps[1] && (!light || (fringe[0] && fringe[1])),"missing yard entrance halo");
                std::printf("YARD cold state=%d night=%.0f coverage=%d+%d fringe=%d+%d\n",
                            state,light,lamps[0],lamps[1],fringe[0],fringe[1]);
            }
            for (int j=0;j<38*30;++j) {
                const YardClock t(j*12.5/30,j*12.5/30);
                check(yard.entrance(t,state,true)==reactor.entrance(GeneratorClock(j*12.5/30),0,true) &&
                      (yard.entrance(t,state,true)>0)==(j%38<6) && !yard.entrance(t,state,false) &&
                      !yard.entrance(t,2,true),"yard gate clock");
            }
        }
        // Hold the entrance dark to isolate the red beacon and rotor.
        auto isolated=[](double age) { YardClock t(age); t.cool=6; return t; };
        for (bool powered:{false,true}) {
            const auto peak=yardPixels(state,1,powered,isolated(0));
            check(peak==yardPixels(state,1,powered,isolated(25)) && peak!=yardPixels(state,1,powered,isolated(12.5)) &&
                  yardPixels(state,0,powered,isolated(0))==yardPixels(state,0,powered,isolated(12.5)),"yard night warning");
            check(yardPixels(state,0,powered,isolated(0))!=yardPixels(state,0,powered,isolated(1.25)),"yard fans stopped");
        }
        const YardClock arc(12.5,189*12.5/30);
        check(yard.lights(arc).arc>.9f && !yard.beacon(arc,1) &&
              yardPixels(state,1,false,arc)!=yardPixels(state,1,true,arc),"yard outage");
        // The weld moves with the camera projection. Sample its authored position.
        const auto weld=yard.lights(arc).weld;
        const int wx=int(72+weld.x),wy=int(72+weld.y);
        check(wx>=4 && wx<140 && wy>=4 && wy<140,"weld outside yard");
        const auto off=yardPixels(state,1,false,arc),idle=yardPixels(state,1,false,{12.5});
        int gain=0;
        for (int j=wy-4;j<wy+4;++j) for (int i=wx-4;i<=wx+4;++i)
            for (int k=0;k<3;++k) {
                const int index=(144*j+i)*4+k;
                gain+=int(off[index])-int(idle[index]);
            }
        std::printf("YARD arc state=%d blackout_gain=%d\n",state,gain);
        check(gain>0,"missing weld during blackout");
        std::array<std::vector<Uint8>,8> uniforms;
        for (int i=0;i<8;++i) {
            uniforms[i]=yardPixels(state,0,true,{},b::paintBase+i);
            for (int j=0;j<i;++j) check(uniforms[j]!=uniforms[i],"duplicate yard team color");
        }
        std::printf("LOBBY YARD state=%d unique_team_colors=8\n",state);
        for (int work:{189,226}) for (float sky:{0.f,1.f}) for (bool powerOn:{false,true}) {
            YardClock live(12.5,work*12.5/30),held=live;
            held.stalled=true;
            auto dry=live;
            dry.lift=true;
            check(!dry.welding() && !dry.stalled && yard.lights(dry).arc==0 &&
                  yardPixels(state,sky,powerOn,dry)==yardPixels(state,sky,powerOn,held),"dry withdrawal has welding emissions");
            const auto point=yard.lights(live).weld;
            const int cx=int(72+point.x),cy=int(72+point.y);
            check(live.work==work && live.welding() && !held.welding() && yard.lights(held).arc==0 &&
                  cx>=3 && cx<141 && cy>=3 && cy<141,"weld fixture");
            const auto original=yardPixels(state,sky,powerOn,live);
            for (int side=0;side<b::paintEnd;++side) {
                const auto lit=yardPixels(state,sky,powerOn,live,side);
                const auto stopped=yardPixels(state,sky,powerOn,held,side);
                int delta=0;
                for (int y=cy-3;y<=cy+3;++y) for (int x=cx-3;x<=cx+3;++x)
                    for (int c=0;c<3;++c) {
                        const int p=4*(y*144+x)+c;
                        check(lit[p]==original[p],"weld inherited team colour");
                        delta+=int(lit[p])-int(stopped[p]);
                    }
                check(delta>500 && (!side || lit!=original),"weld still lit or missing team paint");
                check(yardPixels(state,sky,powerOn,live,side)==lit,"weld did not resume at held pose");
            }
        }
        std::printf("YARD weld state=%d passes=2 sandbox=4 skirmish=8 day+night powered+outage stall=dark resume=identical\n",state);
    }
    check(yardPixels(2,1,true,{12.5,189*12.5/30})==yardPixels(2,1,false,{}),"moving yard ruin");
    smokeBoundary(r,v,root);
    nightMaterialCheck(r,v);
    // Compare fully covered edge pixels in the lit world with the same
    // frame rendered directly. A low-res inset used to leave a blue ring.
    v.reset(2); w.light={3,0};
    const int testYard=w.spawn(0,b::hq,b::cell(8,6));
    check(testYard && w.spawn(0,b::generator,b::cell(14,7)),"yard and generator reference");
    v.x=1050; v.y=99;
    for (int zoom:{1,2,3}) {
        v.cam.zoom=float(zoom); v.center(b::cell(11,7));
        std::array<int,3> on{};
        for (int load:{0,1}) {
            std::array<int,5> demand{};
            if (load) for (int i=0;i<5;++i)
                demand[i]=w.spawn(0,b::gatling,b::cell(50+i*2,25));
            check(w.grid(0).brownout()==bool(load),"yard lighting supply");
            const auto center=v.point(*w.get(testYard));
            const float x=center.x-16,y=center.y-16;
            const SDL_Rect area{int(std::round(x*zoom)),int(std::round(y*zoom))+5*zoom,128*zoom,116*zoom};
            auto capture=[&]() {
                std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> im(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
                check(im && im->w==area.w && im->h==area.h,"yard edge readback");
                std::vector<Uint8> data;
                for (int j=0;j<area.h;++j) {
                    const auto* row=static_cast<const Uint8*>(im->pixels)+j*im->pitch;
                    data.insert(data.end(),row,row+4*area.w);
                }
                return data;
            };
            v.until=0; f.draw(r);
            const auto lit=capture();
            std::vector<b::ui::NightMask> masks;
            check(SDL_SetRenderDrawColor(r,0,0,0,255) && SDL_RenderClear(r) &&
                  SDL_SetRenderScale(r,float(zoom),float(zoom)) &&
                  yard.draw(r,x,y,0,0,{},1,!load,false,false,&masks) &&
                  SDL_SetRenderScale(r,1,1) && masks.size()==1,"yard edge reference");
            const auto native=capture();
            check(SDL_RenderClear(r) && SDL_SetRenderScale(r,float(zoom),float(zoom)) &&
                  SDL_SetTextureColorMod(masks.front().texture.get(),255,255,255) &&
                  SDL_RenderTexture(r,masks.front().texture.get(),nullptr,&masks.front().bounds) &&
                  SDL_SetRenderScale(r,1,1),"yard silhouette");
            const auto alpha=capture();
            const int reach=4*zoom;
            int edge=0,delta=0,level=0;
            for (int j=reach;j<area.h-reach;++j) for (int i=reach;i<area.w-reach;++i) {
                const int at=(j*area.w+i)*4;
                if (alpha[at]<254) continue;
                if (alpha[at-4*reach] && alpha[at+4*reach] &&
                    alpha[at-4*reach*area.w] && alpha[at+4*reach*area.w]) continue;
                ++edge;
                for (int c=0;c<3;++c) delta+=std::abs(int(lit[at+c])-int(native[at+c]));
                level+=lit[at]+2*lit[at+1]+lit[at+2];
            }
            check(edge>100,"missing opaque edge samples");
            std::printf("YARD edge zoom=%d outage=%d samples=%d luma=%.2f error=%.3f\n",
                        zoom,load,edge,level/(4.*edge),delta/(3.*edge));
            check(delta<3*edge*4,"yard edge tinted twice");
            // Lighting should vary by surface, never by distance to the
            // silhouette. Sample the roof, the store lamp and the floodlit
            // apron in material coordinates, with the exact same fan phase.
            auto region=[&](int u,int v0) {
                const int cx=int(std::round((64+(u-256)*144./512)*zoom));
                const int cy=int(std::round((59+(v0-256)*144./512)*zoom));
                int total=0,samples=0;
                for (int j=cy-3*zoom;j<cy+3*zoom;++j) for (int i=cx-3*zoom;i<cx+3*zoom;++i) {
                    const int at=4*(j*area.w+i);
                    if (alpha[at]<254) continue;
                    total+=lit[at]+2*lit[at+1]+lit[at+2];
                    ++samples;
                }
                check(samples>0,"yard lighting region");
                return total/(4*samples);
            };
            const std::array<int,3> levels{region(315,184),region(310,296),region(165,363)};
            if (!load) on=levels;
            else {
                std::printf("YARD localized zoom=%d roof=%d store=%d apron=%d gains=%d,%d,%d\n",
                            zoom,on[0],on[1],on[2],on[0]-levels[0],on[1]-levels[1],on[2]-levels[2]);
                check(std::abs(on[0]-levels[0])<=5 && on[1]-levels[1]>25 && on[2]-levels[2]>35,
                      "yard light missing or filling the entire roof");
            }
            if (zoom==3) {
                shot(load?"yard-pair-outage":"yard-pair");
                for (auto biome:b::ui::biomes) {
                    v.biome=biome;
                    shot(std::string(load?"yard-outage-ground-":"yard-ground-")+b::ui::terrainName(biome));
                }
                v.biome=b::ui::Biome::grass;
            }
            if (load) for (int id:demand) check(w.erase(id),"remove yard test load");
        }
    }
    {
        // A Barracks job spans the weld wrap and withdraws through lit poses.
        check(!w.order(testYard,b::hrc),"yard cycle order");
        const SDL_Rect area{176,276,432,432};
        for (int i=0;i<=360;++i) {
            const double tick=i*12.5/30;
            while (w.ticks<int(tick)) v.step();
            v.subTick=float(tick-int(tick));
            const auto* actor=w.get(testYard);
            check(actor && actor->n && actor->work==int(tick)*100,"yard cycle progress");
            const auto pose=YardClock::at(w,*actor,v.subTick);
            check(pose.work==(i<270?i:i-120) && pose.fan==i%30 && pose.cool==i%38,"yard cycle continuity");
            if (i==360) break;
            v.until=0; f.draw(r);
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> im(SDL_RenderReadPixels(r,&area),SDL_DestroySurface);
            const auto file=root/("yard-frame-"+std::to_string(i)+".png");
            check(im && SDL_SavePNG(im.get(),file.string().c_str()),"yard cycle capture");
        }
        while (w.ticks<b::duration(b::hrc)) v.step();
        v.subTick=0;
        const auto dry=YardClock::at(w,*w.get(testYard),0);
        check(w.finished(0) && dry.work==208 && dry.lift && !dry.welding() && !yard.lights(dry).arc,"HRC withdrawal");
        v.subTick=.9f;
        const auto lifted=YardClock::at(w,*w.get(testYard),v.subTick);
        check(lifted.work==202 && lifted.lift && !lifted.welding() && !yard.lights(lifted).arc,"dry arc crossing");
        shot("yard-lift");
        v.subTick=0;
        for (int i=0;i<16;++i) v.step();
        check(YardClock::at(w,*w.get(testYard),0).work==271,"HRC recovery");
        shot("yard-return");
        for (int i=0;i<38;++i) v.step();
        check(w.finished(0) && !YardClock::at(w,*w.get(testYard),0).work,"ready yard stays parked");
        std::printf("YARD HRC 360 frames 12s weld=wrapped lift=37 finish=once fan=12turns cool=continuous\n");
    }
    v.reset(2); v.cam.zoom=3; v.center(b::cell(10,7)); v.x=1050; v.y=99;
    w.light={1,0};
    for (int s:{0,1}) {
        check(w.spawn(s,b::hq,b::cell(6+s*5,6)) && w.spawn(s,b::generator,b::cell(7+s*5,11)),"yard exhibit");
    }
    shot("yard-day");
    w.light={0,0}; shot("yard-dawn");
    w.light={2,0}; shot("yard-dusk");
    w.light={3,0}; shot("yard-night");
    for (int s:{0,1}) check(!w.order(w.first(s,b::hq),b::generator),"yard start");
    for (int i=1;i<=80;++i) {
        v.step();
        if (i==20 || i==40 || i==62 || i==80) shot("yard-build-"+std::to_string(i));
    }
    v.subTick=0; shot("yard-work");
    const auto balance=w.team[1].credits;
    w.team[1].credits=0; shot("yard-no-funds");
    w.team[1].credits=balance; shot("yard-resumed");
    w.light={1,0}; shot("yard-work-day");
    w.light={3,0};
    std::vector<int> towers;
    for (int s:{1,0}) {
        for (int i=0;i<5;++i) {
            towers.push_back(w.spawn(s,b::gatling,b::cell(30+2*i,8+s*8)));
            check(towers.back(),"yard grid load");
        }
        check(w.grid(s).brownout(),"yard grid shortage");
        shot(s?"yard-mixed":"yard-outage");
    }
    for (int id:towers) check(w.erase(id),"yard grid restored");
    w.get(w.first(1,b::hq))->hp=150;
    shot("yard-damaged");
    for (int i=81;i<=125;++i) {
        v.step();
        if (i==100 || i==120) shot("yard-build-"+std::to_string(i));
    }
    for (int s:{0,1}) {
        const auto* a=w.get(w.first(s,b::hq));
        check(w.finished(s) && YardClock::at(w,*a,0).lift && !w.place(s,b::cell(7+s*5,3)),"yard completion");
        check(!w.grid(s).brownout() && !a->n,"yard placed its building");
    }
    shot("yard-finished");
    v.tab=3; v.choose(b::ui::damage);
    for (int j=0;j<3;++j) v.apply(b::cell(11,6));
    v.tab=0; v.clearTool(); check(!w.first(1,b::hq),"yard destroyed");
    w.ticks+=15; shot("yard-ruin");
    std::printf("YARD actual_pixels=ok normal+damaged fans=on warning=night weld=on ruin=static\n");
    for (int n:{100,200,500}) {
        v.reset(2); v.cam={};
        for (int i=0;i<n;++i) {
            const int id=w.spawn(0,b::eagle+i%7,b::cell(1+i%29,1+i/29));
            check(id && !w.direct(id,b::cell(47,1+i/29)),"lights convoy order");
        }
        const auto formation=w;
        for (int phase:{1,3}) {
            w=formation; w.light={phase,0};
            std::vector<double> ms;
            for (int i=0;i<24;++i) {
                v.step();
                const auto t=SDL_GetTicksNS();
                f.draw(r); check(SDL_RenderPresent(r),"lighting load");
                if (i>=4) ms.push_back(double(SDL_GetTicksNS()-t)/1e6);
            }
            check(w.legs && w.safe(),"lighting convoy clearance");
            std::sort(ms.begin(),ms.end());
            std::printf("LIGHT LOAD vehicles=%d phase=%d software=1440x900 median_ms=%.2f p95_ms=%.2f\n",
                        n,phase,(ms[9]+ms[10])/2,ms[18]);
            if (phase==3 && n==500) shot("500");
        }
    }
}
void reviewField(SDL_Renderer* r,const wi::basin::ui::Art& art) {
    const auto root=std::filesystem::path("Field-review-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"new isolated review folder");
    {
        namespace b=wi::basin;
        Front f(root);
        choose(f,0); choose(f,3);
        auto& v=*f.field;
        v.art=art;
        v.reset(1);
        const auto before=v.match;
        const auto events=v.tape.size();
        const int p=b::cell(20,0);
        auto shot=[&](const char* name){
            v.until=0;
            frame(f,r,(root/name).string().c_str());
        };
        shot("terrain-grass.png");
        const auto grass=v.ground.color(v.biome,p);
        key(f,SDLK_F10);
        shot("terrain-snow.png");
        const auto snow=v.ground.color(v.biome,p);
        check(v.biome==b::ui::Biome::snow && snow && snow!=grass,"snow terrain");
        key(f,SDLK_F10);
        shot("terrain-desert.png");
        check(v.biome==b::ui::Biome::desert && grass && grass!=v.ground.color(v.biome,p) &&
              snow!=v.ground.color(v.biome,p),"different terrain sets");
        v.cam.zoom=v.leastZoom;
        v.center(b::cell(32,32));
        shot("terrain-desert-wide.png");
        click(f,779,860);
        shot("terrain-grass-wide.png");
        check(v.biome==b::ui::Biome::grass && v.match==before && events==v.tape.size(),"skin changed simulation or replay");
        auto available=[&](bool free){
            for (int kind:{b::guard,b::bullpup,b::generator})
                check(v.world.fits(kind,p)==free,"unit, miner and building footprints");
        };
        available(true);
        check(v.world.paint(p,-1),"block a cell");
        available(false);
        f.draw(r);
        check(v.ground.color(v.biome,p)!=grass,"rock did not appear");
        check(v.world.paint(p,0),"clear a cell");
        available(true);
        f.draw(r);
        check(v.ground.color(v.biome,p)==grass && v.match==before,"ground did not recover");
        v.step();
        key(f,SDLK_F5);
        key(f,SDLK_F10);
        check(v.playback && v.playback->biome==b::ui::Biome::snow,"terrain in replay");
        for (int i=0;i<3 && v.playback;++i) v.replayTick();
        check(v.replayOk && !v.playback,"replay after switching terrain");
        std::printf("TERRAIN review=passed toggle=keyboard+mouse edit=block+clear footprints=unit+miner+building replay=verified\n");
    }
    markerCheck(r,root);
    mapCheck(r,root,&art);
    daylightCheck(r,root,&art);
    sandboxCheck(r,root,&art);
    gallery(r,root,art);
    std::printf("LIBRARY review=%s\n",root.string().c_str());
}
// Every shape of window is filled, and a click lands on the tile under it.
static void displayCheck(const std::filesystem::path& root) {
    namespace b=wi::basin;
    Front f(root);
    choose(f,0); choose(f,3);
    auto& v=*f.field;
    int checked=0;
    for (auto [w,h]:{std::pair{960,600},{1024,768},{1280,1024},{1440,900},{1920,1080},{2560,1080},{2560,1440},{3840,2160}})
        for (int size:{0,75,150,250}) {
            std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(SDL_CreateWindow("Shape",w,h,SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
            check(bool(window),"shape window");
            std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> r(SDL_CreateRenderer(window.get(),"software"),SDL_DestroyRenderer);
            check(bool(r),"shape renderer");
            f.prefs.size=size; f.fit(r.get());
            SDL_FRect shown{};
            check(SDL_GetRenderLogicalPresentationRect(r.get(),&shown) && shown.x==0 && shown.y==0 && shown.w==float(w) && shown.h==float(h),"window filled");
            check(f.screen.w>=1440 && f.screen.h>=900 && std::abs(f.screen.w/f.screen.h-float(w)/h)<.004f,"layout shape");
            for (float steps:{-40.f,0.f,3.f,30.f}) {
                v.cam.zoom=1; v.zoomAt(600,400,steps); v.center(b::cell(30,30));
                const float tilePixels=32*v.scale()*f.screen.density;
                check(std::abs(tilePixels-std::round(tilePixels))<.001f,"whole tiles");
                for (int target:{b::cell(30,30),b::cell(31,28),b::cell(27,31)}) {
                    const auto at=v.toScreen({v.px(target)+16.f,v.py(target)+16.f});
                    SDL_Event e{};
                    e.type=SDL_EVENT_MOUSE_BUTTON_DOWN; e.button.button=SDL_BUTTON_LEFT;
                    e.button.windowID=SDL_GetWindowID(window.get());
                    e.button.x=at.x*f.screen.density; e.button.y=at.y*h/f.screen.h;
                    check(e.button.windowID && SDL_ConvertEventToRenderCoordinates(r.get(),&e),"event conversion");
                    check(v.locate(e.button.x,e.button.y)==target,"pointer on its tile");
                    ++checked;
                }
            }
        }
    // Zooming holds on to the ground under the pointer.
    v.fit({1440,900,1}); v.cam={0,0,1}; v.center(b::cell(32,32));
    v.x=700; v.y=300;
    const int under=v.locate(700,300);
    const auto taped=v.tape.size();
    SDL_Event wheel{}; wheel.type=SDL_EVENT_MOUSE_WHEEL; wheel.wheel.y=1;
    for (int i=0;i<6;++i) { f.event(wheel); check(v.locate(700,300)==under,"zoom in place"); }
    check(v.cam.zoom>2 && v.tape.size()==taped,"zoomed in, nothing recorded");
    key(f,SDLK_BACKSPACE); check(v.cam.zoom==1,"natural size");
    wheel.wheel.y=-1;
    for (int i=0;i<30;++i) f.event(wheel);
    check(v.cam.zoom==1,"natural size is the least");
    // The same limits in every window, however finely the wheel turns.
    for (auto [w,h]:{std::pair{1440.f,900.f},{3072.f,1728.f},{5120.f,2880.f}}) {
        v.fit({w,h,1});
        for (float turn:{.1f,-.1f,.25f,-1.f}) {
            wheel.wheel.y=turn;
            for (int i=0;i<200;++i) { f.event(wheel); check(v.cam.zoom>=1 && v.cam.zoom<=3,"zoom limits"); }
            check(v.cam.zoom==(turn<0?1.f:3.f),"zoom reaches its ends");
        }
        key(f,SDLK_PAGEDOWN); check(v.cam.zoom==1,"no further by key");
    }
    v.fit({1440,900,1});
    std::printf("DISPLAY shapes=8 sizes=4 clicks=%d filled=ok zoom=ok\n",checked);
}
static void battleCheck(SDL_Renderer* r,const std::filesystem::path& root) {
    namespace b=wi::basin;
    Front f(root);
    f.fit(r); f.fixedSeed=3;
    choose(f,0); choose(f,0);
    frame(f,r,"front-skirmish-menu.png");
    for (int i=1;i<=b::fields;++i) {
        choose(f,1+i%b::fields); check(f.setup.map==i%b::fields && f.overview,"map preview");
    }
    choose(f,7); check(f.setup.level==2,"level"); choose(f,7); choose(f,7);
    {
        Front g(root); g.fit(r); choose(g,0); choose(g,0); choose(g,3);
        choose(g,13); choose(g,30);
        choose(g,15); choose(g,37);
        choose(g,9); choose(g,32);
        choose(g,23); choose(g,32);
        choose(g,16); choose(g,31);
        choose(g,21); choose(g,31);
        choose(g,17); click(g,904+7*32,207+7*8);
        choose(g,6); choose(g,0);
        check(g.field && g.field->world.sides()==3 && g.field->world.starts[0]==b::pads[2][0] &&
              g.field->world.banner[0]==b::paintBase+7 && g.field->world.allied(0,2) &&
              g.field->match.cpu.level==2 && g.field->world.regrowth==2,"lobby choices applied");
    }
    choose(f,0);
    check(f.page==Page::field && f.field && !f.field->match.free() && f.field->paused && f.slot==0,"skirmish");
    f.draw(r); frame(f,r,"front-skirmish.png");
    auto* v=f.field.get();
    // All of the Sandbox's powers work here, and the computer plays on.
    key(f,SDLK_F4); check(v->world.fog==1,"fog switch");
    key(f,SDLK_F4); check(!v->world.fog,"full map");
    key(f,SDLK_F4); check(v->world.fog==2,"original fog back");
    key(f,SDLK_F2); check(v->side==0,"player cannot take over CPU");
    click(f,1090.f+4*69,103);
    check(v->world.team[1].credits==5000 && v->world.team[0].credits==5000,"starting credits");
    frame(f,r,"front-skirmish-tools.png");
    {
        Front g(root); g.fit(r); g.fixedSeed=3; g.setup=f.setup;
        g.start(g.setup);
        auto& u=*g.field;
        u.tab=3; u.choose(b::ui::readyMap);
        check(!u.confirm && u.match.setup.map==0 && u.match.cpu.builds,"retired presets unavailable");
        u.tab=2; u.choose(b::cyclops); u.apply(b::cell(20,16)); u.clearTool();
        check(u.world.first(0,b::cyclops),"free unit in a battle");
        u.recordFromHere();
        key(g,SDLK_SPACE); for (int i=0;i<500;++i) g.tick(); key(g,SDLK_SPACE);
        const auto now=u.match;
        key(g,SDLK_F5); for (int i=0;i<4000 && u.playback;++i) g.tick();
        check(u.replayOk && u.match==now,"replay with tools and a computer");
        std::printf("SKIRMISH lobby=ok tools=ok roster=ok replay=ok\n");
    }
    click(f,1090.f,103);
    click(f,1135.f,158.f); click(f,40.f+32*(b::col(v->world.get(v->world.first(0,b::hq))->pos))+0.f,0.f);
    v->clearTool();
    key(f,SDLK_SPACE);
    for (int i=0;i<5*1400;++i) f.tick();
    check(v->world.ticks==1400*5*5/24 && v->world.team[1].builtCount>0,"the computer builds");
    key(f,SDLK_F6);
    check(std::filesystem::exists(root/"match-1.sav"),"quick save");
    const auto saved=v->match;
    for (int i=0;i<600;++i) f.tick();
    key(f,SDLK_F9); v=f.field.get();
    check(v->match==saved && v->paused,"quick load");
    key(f,SDLK_ESCAPE); check(f.page==Page::paused,"battle menu");
    frame(f,r,"front-battle-menu.png");
    choose(f,1); choose(f,2); check(f.page==Page::paused && f.slot==2,"second slot");
    choose(f,2); check(f.slots[2].starts_with("DELTA REACH") && f.slots[1]=="EMPTY SLOT","slot list");
    frame(f,r,"front-slots.png");
    key(f,SDLK_ESCAPE); choose(f,0); check(f.rate()==1,"resume");
    // Left alone, the west falls and the battle ends on its own page.
    v->speed=8;
    for (int i=0;i<400000 && f.page==Page::field;++i) f.tick();
    check(f.page==Page::finished && v->world.result==2,"defeat");
    check(v->autoSaved && !b::ui::listReplays(root).empty(),"auto save at skirmish end");
    const auto fileCount=b::ui::listReplays(root).size();
    frame(f,r,"front-defeat.png");
    const auto end=v->match;
    choose(f,1); check(v->reviewing(),"view finished battlefield");
    f.draw(r);
    click(f,1135,40);
    check(f.page==Page::finished && v->match==end,"back to results button");
    check(fileCount==b::ui::listReplays(root).size(),"field review never duplicates recording");
    choose(f,2);
    check(f.page==Page::field && v->playback,"replay from the report");
    for (int i=0;i<400000 && v->playback;++i) f.tick();
    check(v->replayOk && v->match==end,"replay with a computer");
    key(f,SDLK_ESCAPE); check(f.page==Page::finished,"back to the report");
    choose(f,0); check(f.page==Page::field && f.field->world.ticks==0 && f.field->match.setup.mode==Mode::skirmish,"again");
    key(f,SDLK_ESCAPE); choose(f,6); choose(f,0); check(f.page==Page::home && !f.field,"leave");

    // Story and custom missions keep their menu entries, with nothing behind them yet.
    for (int entry:{1,2}) {
        Front s(root);
        s.fit(r);
        choose(s,0); choose(s,entry);
        check(s.page==(entry==1?Page::story:Page::custom) && s.menu()==std::vector<std::string>{"BACK"} && !s.field,"empty mission menu");
        if (entry==1) frame(s,r,"front-missions.png");
        choose(s,0); check(s.page==Page::play,"back from missions");
    }
    // A wide screen shows more ground and the same panel at its right edge.
    {
        std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(SDL_CreateWindow("Wide",2560,1080,SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
        std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> wide(SDL_CreateRenderer(window.get(),"software"),SDL_DestroyRenderer);
        check(wide && SDL_SetRenderDrawBlendMode(wide.get(),SDL_BLENDMODE_BLEND),"wide renderer");
        Front s(root);
        auto shot=[&](const char* name) {
            s.until=0; if (s.field) s.field->until=0;
            s.draw(wide.get());
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> img(SDL_RenderReadPixels(wide.get(),nullptr),SDL_DestroySurface);
            check(img && SDL_SavePNG(img.get(),name) && SDL_RenderPresent(wide.get()),"wide picture");
        };
        s.fit(wide.get()); shot("front-wide-menu.png");
        choose(s,1);
        SDL_Event e{}; e.type=SDL_EVENT_MOUSE_BUTTON_DOWN; e.button.button=SDL_BUTTON_LEFT; e.button.clicks=1;
        e.button.x=mx+20; e.button.y=my+(s.screen.h-900)/2+20; s.event(e);
        check(s.page==Page::field && s.field->match==saved,"menu click on a wide screen");
        s.fit(wide.get()); shot("front-wide.png");
        s.field->zoomAt(-1,-1,-30); shot("front-wide-far.png");
        s.field->zoomAt(400,600,30); s.field->zoomAt(400,600,5); shot("front-wide-near.png");
        // The panel answers where it is drawn.
        SDL_Event tab=e; tab.button.x=1090+69+s.screen.w-1440; tab.button.y=103; s.event(tab);
        check(s.field->tab==1,"panel follows the edge");
    }
    for (auto name:{"match-1.sav","match-1.sav.bak","match-3.sav"}) std::filesystem::remove(root/name);
    std::printf("BATTLE skirmish=ok saves=ok replay=ok missions=menu wide=ok\n");
}
// Resolve a real hit on the next update, through the same input as play.
static void yardHit(basin::World& w,int victim,bool lethal) {
    auto* yard=w.get(w.first(victim,basin::hq));
    check(yard!=nullptr,"yard to hit");
    if (lethal) yard->hp=1;
    w.effects.push_back({basin::cyclops,1-victim,yard->pos,yard->pos,w.ticks,w.ticks+1,
                         w.ticks+8,yard->id,basin::shot});
}
static void finishAndAlertCheck(const std::filesystem::path& path) {
    bool reports=true;
    for (int result:{1,2,3}) for (int speed:{0,1,8}) {
        Front f(path);
        f.start(f.setup);
        auto& v=*f.field;
        check(v.message==duelObjective && v.message.find("YARDS")!=std::string::npos &&
              v.message.find("DOMINIONS")!=std::string::npos,"both victory conditions shown");
        v.showArt=false;
        if (result!=1) yardHit(v.world,0,true);
        if (result!=2) yardHit(v.world,1,true);
        v.recordFromHere();
        Mixer audio;
        audio.observe(f);
        if (speed) {
            v.speed=speed; key(f,SDLK_SPACE);
            Uint64 debt=0;
            f.advanceClock(80000000,speed,debt,[&]{ audio.observe(f); });
        } else key(f,SDLK_PERIOD);
        audio.observe(f);
        check(v.world.ticks==1 && v.world.result==result && v.paused,"terminal update");
        reports=reports && f.page==Page::finished;
        // Compare the alert channel to exactly one result cue, including
        // the next frame after the mixer's duplicate suppression window.
        Mixer reference;
        reference.cue(4,result==1?780.f:result==2?170.f:440.f,result==3?300:600);
        Prefs p; p.gain={100,0,0,0,100,0};
        std::array<float,2048> heard{},expected{};
        for (int pass=0;pass<2;++pass) {
            audio.mix(p,heard.data(),1024); reference.mix(p,expected.data(),1024);
            check(heard==expected,"one result alert");
            audio.observe(f);
        }
        if (f.page==Page::finished) {
            f.choose(1);
            check(f.page==Page::field && v.paused,"leave a single report");
            const auto end=v.match;
            const auto tapeSize=v.tape.size();
            key(f,SDLK_PERIOD); key(f,SDLK_SPACE); key(f,SDLK_F4); key(f,SDLK_F12);
            key(f,SDLK_F6); key(f,SDLK_F9);
            click(f,1135,158); click(f,1300,782); click(f,400,310,true);
            f.tick(12);
            check(f.page==Page::field && !f.rate() && v.match==end && v.tape.size()==tapeSize &&
                  !std::filesystem::exists(path/"match-1.sav"),"read-only review");
            key(f,SDLK_F7); check(v.report,"review statistics");
            key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE);
            check(f.page==Page::finished,"review returns to results");
        }
    }
    std::printf("FINISH single+1x+8x outcomes=3 report=%s audio=ok\n",reports?"ok":"FAILED");
    Front f(path); f.sandbox(false);
    auto& v=*f.field;
    auto& w=v.world;
    key(f,SDLK_F6);
    yardHit(w,0,false); key(f,SDLK_PERIOD);
    check(v.message.starts_with("BASE UNDER ATTACK"),"west alarm");
    v.center(basin::cell(32,32)); key(f,SDLK_J);
    const auto west=v.cam;
    key(f,SDLK_F2);
    const auto east=v.cam;
    check(west.x!=east.x && west.y!=east.y,"different base cameras");
    key(f,SDLK_J);
    const bool isolated=v.cam.x==east.x && v.cam.y==east.y && v.voices.empty();
    yardHit(w,1,false); key(f,SDLK_PERIOD);
    key(f,SDLK_F2); v.center(basin::cell(32,32)); key(f,SDLK_J);
    const bool remembered=v.cam.x==west.x && v.cam.y==west.y;
    key(f,SDLK_F9);
    check(w.ticks==0 && v.paused,"load pre-incident sandbox");
    v.center(basin::cell(32,32)); const auto clear=v.cam;
    key(f,SDLK_J);
    const bool restored=v.cam.x==clear.x && v.cam.y==clear.y && v.voices.empty();
    yardHit(w,0,false); key(f,SDLK_PERIOD);
    const bool fresh=v.message.starts_with("BASE UNDER ATTACK") && v.voices.size()==1;
    std::printf("ALERT isolated=%d remembered=%d restored=%d fresh=%d\n",isolated,remembered,restored,fresh);
    yardHit(w,1,true); key(f,SDLK_PERIOD);
    check(w.result==1 && f.page==Page::field && v.paused,"sandbox stays on field");
    key(f,SDLK_SPACE); check(f.rate()>0,"sandbox continues");
    check(reports && isolated && remembered && restored && fresh,"result page and per-side alerts");
    std::filesystem::remove(path/"basin-v6.sav");
}
static void stabilityCheck(const std::filesystem::path& root) {
    const auto path=root/"stability";
    check(std::filesystem::create_directory(path),"isolate stability tests");
    finishAndAlertCheck(path);
    Front f(path); f.fixedSeed=7;
    choose(f,0); choose(f,0); choose(f,0);
    check(f.page==Page::field && f.field && f.field->paused,"stability match");
    auto& v=*f.field;
    v.voices.clear(); key(f,SDLK_X);
    check(v.voices.empty(),"no spurious cancel");
    click(f,1135,158);
    check(v.world.building(0) && v.items()[0].progress==0,"start generator");
    key(f,SDLK_SPACE);
    for (int n=0;n<120;++n) f.tick();
    check(v.items()[0].detail=="20%","yard progress");
    const auto balance=v.world.team[0].credits;
    const int fog=v.world.fog;
    key(f,SDLK_ESCAPE); choose(f,4);
    check(v.help && f.page==Page::field,"guide from menu");
    key(f,SDLK_F4);
    check(!v.help && v.world.fog==fog,"guide consumes fog key");
    key(f,SDLK_ESCAPE); choose(f,4); key(f,SDLK_X);
    check(!v.help && !v.items()[0].held,"guide consumes cancel key");
    key(f,SDLK_ESCAPE); choose(f,4); click(f,1135,158,true);
    check(!v.help && !v.items()[0].held,"guide consumes right click");
    v.voices.clear();
    key(f,SDLK_X);
    check(v.items()[0].held && v.voices.empty(),"hold is silent");
    click(f,1135,158,true);
    check(!v.world.building(0) && v.world.team[0].credits>balance && v.voices.size()==1 &&
          v.voices[0]=="HeadquartersAbortConstruction","right click refunds and sounds once");
    key(f,SDLK_F5);
    for (int i=0;i<50 && v.playback;++i) v.replayTick();
    check(v.replayOk && v.world.fog==fog,"menu guide replay");
    f.rebind=pause; f.bind(SDLK_F4);
    check(f.rebind==pause,"fixed keys stay available");
    f.bind(SDLK_Q); key(f,SDLK_SPACE);
    check(v.paused && f.rebind==-1,"old binding cleared");
    key(f,SDLK_Q); check(!v.paused,"new pause binding");
    const auto originalMatch=v.match;
    for (bool backup:{false,true}) {
        const auto slotPath=path/(backup?"match-1.sav.bak":"match-1.sav");
        const auto mod=backup?SDL_KMOD_SHIFT:SDL_KMOD_NONE;
        key(f,SDLK_F9,mod);
        check(v.message=="NO SAVED GAME IN SLOT 1","empty quick slot");
        std::ofstream(slotPath)<<"MATCH-5 0\nbroken";
        key(f,SDLK_F9,mod);
        check(v.message=="SAVE FILE DAMAGED" && f.field.get()==&v && v.match==originalMatch,"damaged quick slot preserved");
        std::ofstream(slotPath)<<"MATCH-3 0\n";
        key(f,SDLK_F9,mod);
        check(v.message=="INCOMPATIBLE SAVE VERSION" && v.match==originalMatch,"old quick slot preserved");
        if (backup) std::filesystem::remove(slotPath);
    }
    std::printf("QUICKLOAD current+backup=missing/damaged/version preserved=ok\n");
    { std::ofstream old(path/"basin-v6.sav"); old<<"BASIN-12 0\n"; }
    check(!f.load(0,false) && f.note=="INCOMPATIBLE SAVE VERSION" && v.sandboxReadError(false)=="INCOMPATIBLE SAVE VERSION","old versions identified");
    check(f.save(0) && std::filesystem::exists(path/"match-1.sav.previous"),"old save archived");
    for (int fps:{30,60,120}) for (int speed:{1,2,4,8}) {
        v.adopt(Match::begin(f.setup,Front::installedMaps()));
        v.paused=false; v.speed=speed;
        Uint64 previous=0,debt=0;
        for (int frame=1;frame<=fps*2;++frame) {
            const Uint64 now=Uint64(frame)*1000000000/fps;
            f.advanceClock(now-previous,speed,debt,[]{});
            previous=now;
        }
        check(v.world.ticks==25*speed && debt==0,"speed independent of frame rate");
    }
    for (const char* file:{"front.ini","match-1.sav","match-1.sav.previous","basin-v6.sav"})
        std::filesystem::remove(path/file);
    cleanTrialReplays(path);
    check(std::filesystem::remove(path),"stability fixture cleanup");
    std::printf("STABILITY UI clocks=12 guide_replay=fog+cancel+mouse keys=ok cancel=hold+refund old_saves=protected\n");
}

// A synthetic Construction Yard pack in the shipped CY02 layout, so the
// cloud can draw and time the material path without private art. The
// 1024 tier is present but blank. Partial recomposition must give the same
// pixels as recomposing every frame whole.
static void syntheticYardCheck(SDL_Renderer* r,const std::filesystem::path& root) {
    namespace fs=std::filesystem;
    const auto dir=root/"synthetic-yard";
    fs::create_directories(dir);
    {
        std::ofstream rig(dir/"rig.txt");
        rig<<"Yard-T24\n";
        for (int i=0;i<30;++i) rig<<(i<15?1.0-i/15.0:0.0)<<' ';
        rig<<'\n';
        for (int i=0;i<wi::basin::ui::GeneratorClock::coolPulse+wi::basin::ui::GeneratorClock::coolGap;++i)
            rig<<(i<wi::basin::ui::GeneratorClock::coolPulse?0.5:0.0)<<' ';
        rig<<'\n';
        for (int i=0;i<7;++i) rig<<200+i*80<<' '<<300<<' '<<210+i*80<<' '<<700<<'\n';
        for (int i=0;i<360;++i) rig<<300+i<<' '<<200<<' '<<400+i<<' '<<300<<' '<<410+i<<' '<<620<<' '<<350+i<<' '<<500<<' '<<(i%2?1:0)<<'\n';
    }
    auto put=[](std::vector<Uint8>& out,Uint32 v){ for (int k=0;k<4;++k) out.push_back(Uint8(v>>(8*k))); };
    for (int size:{256,512,1024}) {
        const auto folder=dir/(std::to_string(size)+"x"+std::to_string(size));
        fs::create_directories(folder);
        const int n=size*size;
        for (const char* state:{"Normal","Damaged","Ruin"}) for (int night:{0,1}) {
            std::vector<Uint8> base(std::size_t(21)*n);
            std::vector<std::vector<Uint8>> records(390);
            if (size<1024) {
                for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
                    const int i=y*size+x;
                    if (std::abs(x-size/2)+std::abs(y-size/2)>size*9/20) continue;
                    const Uint8 tone=Uint8(night?60+x%40:120+x%60);
                    base[4*i]=tone; base[4*i+1]=Uint8(tone+10); base[4*i+2]=Uint8(tone+20); base[4*i+3]=255;
                    if (y>size/2) for (int k=0;k<3;++k) base[4*n+3*i+k]=Uint8(night*40);
                    if (x>size*3/5) base[7*n+i]=200;
                    if (std::hypot(x-size*.35,y-size*.35)<size*.05) for (int k=0;k<3;++k) base[8*n+3*i+k]=Uint8(night*180);
                    if (std::hypot(x-size*.6,y-size*.7)<size*.06) {
                        for (int k=0;k<3;++k) base[17*n+3*i+k]=Uint8(night*90);
                        base[20*n+i]=120;
                    }
                }
                const int w=size/16;
                for (int work=1;work<360;++work) {
                    auto& rec=records[std::size_t(work)];
                    const int x0=size/4+(work*size/2)/360,y0=size/3;
                    for (int y=y0;y<y0+w;++y) {
                        put(rec,Uint32(4*(y*size+x0))); put(rec,Uint32(4*w));
                        for (int x=0;x<w;++x) { rec.push_back(250); rec.push_back(200); rec.push_back(40); rec.push_back(255); }
                    }
                }
                for (int fan=1;fan<30;++fan) {
                    auto& rec=records[std::size_t(360+fan)];
                    for (int y=size/5;y<size/5+4;++y) {
                        put(rec,Uint32(4*(y*size+size/2+fan%8))); put(rec,16);
                        for (int k=0;k<16;++k) rec.push_back(Uint8(fan*3));
                    }
                }
            }
            std::vector<Uint8> head{'C','Y','0','2'};
            Uint32 at=4+392*4;
            put(head,at); at+=Uint32(base.size());
            for (int i=0;i<390;++i) { put(head,at); at+=Uint32(records[std::size_t(i)].size()); }
            put(head,at);
            std::ofstream out(folder/(std::string(state)+(night?"Night":"Day")+".bin"),std::ios::binary);
            out.write(reinterpret_cast<const char*>(head.data()),std::streamsize(head.size()));
            out.write(reinterpret_cast<const char*>(base.data()),std::streamsize(base.size()));
            for (const auto& rec:records) out.write(reinterpret_cast<const char*>(rec.data()),std::streamsize(rec.size()));
        }
    }
    // The packs keep their files open until destroyed. Windows refuses to
    // delete open files, so they live in this block only.
    {
    wi::basin::ui::YardArt partial,whole;
    partial.load(dir); whole.load(dir);
    check(partial.ready() && whole.ready(),"synthetic yard pack");
    whole.recomposeAll(true);
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
    auto grab=[&] {
        Surface s(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        check(bool(s),"synthetic yard readback");
        Surface c(SDL_ConvertSurface(s.get(),SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
        return std::vector<Uint8>(static_cast<Uint8*>(c->pixels),static_cast<Uint8*>(c->pixels)+c->h*c->pitch);
    };
    double timed[2]{};
    int frames=0;
    for (float zoom:{1.f,2.f}) for (float dark:{0.f,.5f,1.f}) for (int f=0;f<48;++f) {
        std::vector<Uint8> shots[2];
        for (int pass=0;pass<2;++pass) {
            auto& art=pass?whole:partial;
            check(SDL_SetRenderScale(r,zoom,zoom) && SDL_SetRenderDrawColor(r,90,120,70,255) && SDL_RenderClear(r),"synthetic yard setup");
            const auto start=std::chrono::steady_clock::now();
            for (int i=0;i<3;++i) {
                const double t=f*12.5/30+i*7;
                wi::basin::ui::YardClock clock(t,i==2?0:60+t+i*13);
                clock.stalled=f%17==5;
                std::vector<wi::basin::ui::NightMask> masks;
                check(art.draw(r,10.f+i*150,10.f,i==1?0:i,0,clock,dark,f%20<15,false,false,&masks),"synthetic yard draw");
            }
            check(SDL_FlushRenderer(r),"synthetic yard flush");
            timed[pass]+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            shots[pass]=grab();
        }
        check(shots[0]==shots[1],"partial yard recomposition differs");
        ++frames;
    }
    check(SDL_SetRenderScale(r,1,1),"synthetic yard reset");
    std::printf("SYNTHETIC YARD frames=%d identical=ok partial=%.1fms whole=%.1fms\n",frames,timed[0]/frames,timed[1]/frames);
    }
    fs::remove_all(dir);
}

// CAPTURED, DEPLOYED and SOLD are signals. They are drawn after the night
// lighting, in the same colour by day and by night.
static void nightSignalCheck(SDL_Renderer* r,const std::filesystem::path& root) {
    namespace b=wi::basin;
    Front f(root);
    choose(f,0); choose(f,3);
    auto& v=*f.field;
    auto& w=v.world;
    v.reset(2); w.fog=0;
    v.selected.clear();
    const int at=b::cell(8,6);
    const Uint32 tint=b::ui::factionColor[w.banner[0]];
    auto count=[&](int phase,bool signal) {
        w.light={phase,0};
        w.effects.clear();
        if (signal) w.effects.push_back({b::warehouse,0,at,at,w.ticks,w.ticks,w.ticks+12,0,b::taken});
        v.until=0; v.subTick=0;
        f.draw(r);
        using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;
        Surface s(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        Surface c(SDL_ConvertSurface(s.get(),SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
        check(bool(c),"signal readback");
        int n=0;
        for (int y=0;y<c->h;++y) for (int x=0;x<c->w;++x) {
            const auto* p=static_cast<Uint8*>(c->pixels)+y*c->pitch+4*x;
            n+=p[0]==Uint8(tint>>16) && p[1]==Uint8(tint>>8) && p[2]==Uint8(tint);
        }
        return n;
    };
    const int day=count(b::Daylight::day,true)-count(b::Daylight::day,false);
    const int night=count(b::Daylight::night,true)-count(b::Daylight::night,false);
    check(day>40 && night==day,"signal darkened at night");
    std::printf("SIGNALS day=%d night=%d\n",day,night);
}
#include "front_light.inc"
void smoke(SDL_Renderer* r) {
    const auto root=std::filesystem::path("sandbox-trial-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"isolated data");
    materialCheck(r,root/"relight",false);
    cleanTrialReplays(root/"relight");
    std::filesystem::remove(root/"relight"/"front.ini");
    std::filesystem::remove(root/"relight");
    stabilityCheck(root);
    legacyReplayCheck(root);
    fieldCommandCheck(r,root,false);
    replayChecks(r,root,false);
    syntheticYardCheck(r,root);
    nightSignalCheck(r,root);
    { std::ofstream old(root/"front.ini"); old<<"WI-FRONT-9 1 0 1 1 0\n"; }
    Front f(root);
    check(f.prefs==Prefs{},"unknown settings ignored");
    frame(f,r,"front-menu.png");
    choose(f,1);
    check(f.slots[0]=="EMPTY SLOT","empty slots");
    choose(f,0); check(f.note=="NO SAVED GAME THERE" && !f.field,"nothing to load");
    {
        // A damaged file of the current version is not reported as missing.
        std::ofstream(root/"match-1.sav")<<"MATCH-5 0\nbroken";
        choose(f,0); check(f.note=="SAVE FILE DAMAGED" && !f.field,"damaged save");
        std::filesystem::remove(root/"match-1.sav");
    }
    choose(f,slotCount); check(f.note=="NO SANDBOX SAVE" && !f.field,"no sandbox to load");
    std::ofstream(root/"basin-v6.sav")<<"broken";
    choose(f,slotCount); check(f.note=="SAVE FILE DAMAGED" && !f.field,"damaged sandbox menu slot");
    std::filesystem::remove(root/"basin-v6.sav");
    key(f,SDLK_ESCAPE);
    {
        // Settings from before the old modes were rebuilt keep their meaning.
        std::ofstream old(root/"front.ini"); old<<"WI-FRONT-2 2 0 1 1 0 3 450";
        for (int i=0;i<barsKey;++i) old<<" "<<(i==0?SDLK_Q:defaults[i]);
        old<<" 100 50 75 50 75 0\n"; old.close();
        const auto p=Front(root).prefs;
        check(p.speed==2 && p.video==3 && !p.full && p.key[0]==SDLK_Q && p.gain[0]==100 && p.gain[5]==0,"older settings kept");
    }
    choose(f,2); choose(f,2); choose(f,0); key(f,SDLK_F);
    check(f.hot(repeatKey)=="F" && f.hot(attack)=="T","swap keys");
    choose(f,2); key(f,SDLK_3);
    check(f.rebind==attack && f.hot(attack)=="T","reserved key");
    key(f,SDLK_ESCAPE);
    choose(f,2); key(f,SDLK_Q);
    check(f.rebind==-1 && Front(root).prefs==f.prefs && f.hot(attack)=="Q","persisted keys");
    frame(f,r,"front-keys.png");
    choose(f,6); choose(f,5); key(f,SDLK_L);
    check(Front(root).prefs.key[barsKey]==SDLK_L,"custom health key");
    choose(f,6);
    check(f.prefs.key==defaults,"defaults");
    key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE);
    choose(f,1);
    choose(f,2);
    check(Front(root).prefs.gain[2]==100,"mixer gain");
    frame(f,r,"front-audio.png");
    key(f,SDLK_ESCAPE);
    choose(f,3); check(Front(root).prefs.speed==2,"starting speed");
    choose(f,3); choose(f,3); choose(f,3); check(f.prefs.speed==1,"speed cycle");
    choose(f,0);
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> previewWindow(
        SDL_CreateWindow("Display test",1280,800,SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
    check(bool(previewWindow),"test window");
    f.window=previewWindow.get();
    // Every row of the display page takes effect at once.
    int width=0,height=0;
    SDL_Rect room{};
    check(SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(),&room),"display bounds");
    auto shaped=[&](int mode) {
        return SDL_SyncWindow(f.window) && SDL_GetWindowSize(f.window,&width,&height) &&
            width==std::min(sizes[mode][0],room.w) && height==std::min(sizes[mode][1],room.h-32);
    };
    f.prefs.video=3; check(f.showWindow() && shaped(3),"window size");
    choose(f,0); SDL_SyncWindow(f.window);
    check(Front(root).prefs.full && (SDL_GetWindowFlags(f.window)&SDL_WINDOW_FULLSCREEN),"full screen");
    choose(f,0);
    check(!Front(root).prefs.full && shaped(3),"back to the same window");
    // The test screen has room for the smallest only.
    choose(f,0); choose(f,1);
    check(!f.prefs.full && Front(root).prefs.video==0 && shaped(0),"a window size leaves full screen");
    auto largest=[](Desk d) { int mode=0; while (const int n=nextSize(mode,d)) mode=n; return windowSize(mode,d); };
    using Size=std::array<int,2>;
    check(largest({1,1920,1000})==Size{1600,1000} && largest({1,2560,1360})==Size{1920,1080},"HD and QHD screens");
    check(largest({1,3840,2080})==Size{3200,1800} && largest({1.5f,3840,2040})==Size{2880,1620} &&
        largest({2,3840,2000})==Size{3200,2000},"4K screens");
    check(largest({1,5120,2800})==Size{3840,2160},"5K screen");
    f.most=1.2f;
    choose(f,2); choose(f,2); check(Front(root).prefs.size==100,"interface size");
    choose(f,2); check(!f.prefs.size,"sizes without room are skipped");
    choose(f,3); check(!Front(root).prefs.alwaysBars,"HP toggle off");
    frame(f,r,"front-display.png");
    choose(f,3);
    key(f,SDLK_ESCAPE); check(f.page==Page::options,"leave display");
    choose(f,0);
    { std::ofstream old(root/"front.ini"); old<<"WI-FRONT-4 1 6 0";
      for (int i=0;i<barsKey;++i) old<<" "<<defaults[i];
      old<<" 75 50 75 50 75 25\n"; }
    check(Front(root).prefs.full && Front(root).prefs.video==2,"older full screen kept");
    { std::ofstream old(root/"front.ini"); old<<"WI-FRONT-5 4 6 0 125";
      for (int i=0;i<barsKey;++i) old<<" "<<(i?defaults[i]:SDLK_V);
      old<<" 75 50 75 50 75 25\n"; }
    const auto migrated=Front(root).prefs;
    check(migrated.key[0]==SDLK_V && migrated.key[barsKey]!=SDLK_V && migrated.alwaysBars &&
          migrated.speed==4 && migrated.size==125 && migrated.video==6 && !migrated.full,"previous V retained");
    f.window=nullptr;
    displayCheck(root);
    f.window=previewWindow.get();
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
    key(f,SDLK_ESCAPE); choose(f,0);
    check(!f.running,"quit");
    std::filesystem::remove(root/"front.ini");
    std::printf("MENU keys=ok video=ok rollback=ok mapping=ok mixer=ok pan=ok quit=ok\n");
    structureSoundTest();
    terrainTest(r);
    healthBarCheck(r,root);
    fourPlayerCheck(r,root,false);
    {
        Front recruits(root);
        choose(recruits,0); choose(recruits,3);
        barracksReview(recruits,r,root,false);
    }
    markerCheck(r,root);
    mapCheck(r,root);
    daylightCheck(r,root);
    artTest(r,root);
    sandboxCheck(r,root);
    battleCheck(r,root);
    cleanTrialReplays(root);
    check(std::filesystem::remove(root),"smoke fixture cleanup");
}
}
