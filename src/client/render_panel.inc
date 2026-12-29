// Included by front_options.cpp. These controls never write Match state directly.
#include "canvas.hpp"
#include "yard_sample.hpp"
#include <fstream>
#include <chrono>

namespace wi::ui {
namespace {
using std::to_string;
using basin::ui::R2,basin::ui::Relight,basin::ui::YardStudy;
enum Action { Study=80,Period,Cycle,BiomeChoice,Channel,Probe,Shadows,Quality,Guide,Timing,Photo,Burst };
struct Entry { const char* label; int value; };
struct Panel { const char* name; std::vector<Entry> rows; };
const Panel pages[]={
    {"SCENE",{{"BUILDINGS",Study},{"TIME",Period},{"LENGTH",Cycle},{"TERRAIN",BiomeChoice},
        {"R2 SURFACE",R2::Landscape},{"GROWTH / GRIT",R2::Brush},{"ROAD WEAR",R2::Ruts},
        {"SHORE DETAIL",R2::Banks},{"MICRO RELIEF",R2::Relief},{"FLOWING WATER",R2::Water},
        {"SOIL VIEW",Channel},{"TEST LAMP",Probe}}},
    {"LIGHT",{{"SUN SHADOWS",Shadows},{"SUNLIGHT",R2::Sunlight},{"SKY",R2::Sky},
        {"SOIL BOUNCE",R2::GroundBounce},{"NIGHT FILL",R2::NightFill},{"NORMAL MAP",R2::Normals},
        {"ROUGHNESS",R2::Roughness},{"SPECULAR",R2::Specular},{"MATERIAL AO",R2::AO},
        {"TIME GRADE",R2::Grade},{"LIGHT BLOOM",R2::Bloom}}},
    {"RECEIVERS",{{"CONTACT",R2::Contact},{"FOUNDATION",R2::Footing},{"SELF SHADOW",R2::Self},
        {"MOVING SHADOW",R2::Moving},{"NEAR SHADOW",R2::Receive},{"LIGHT SOURCES",R2::Lights},
        {"LIGHT CORES",R2::Emission},{"ON BUILDING",R2::Local},{"LENS HALO",R2::Lens},
        {"ON GROUND",R2::GroundLight},{"ON NEIGHBORS",R2::Neighbours},{"ON UNITS",R2::Units},
        {"ON FOLIAGE",R2::Plants}}},
    {"CIRCUITS",{{"RED BEACON",R2::Beacon},{"ENTRY PULSE",R2::Entrance},{"WORK LIGHT",R2::Task},
        {"CARD READER",R2::Reader},{"DORMITORY",R2::Hall},{"COLD HEADER",R2::Factory},
        {"RAMP SILL",R2::Sill},{"WELD ARC",R2::Weld},{"FANS",R2::Rotors},{"YARD MOTION",R2::Work}}},
    {"EFFECTS",{{"EXHAUST",R2::Smoke},{"STEAM",R2::Steam},{"DAMAGE SMOKE",R2::Damage},
        {"SHORT CIRCUIT",R2::Electric},{"WELD SPARKS",R2::Sparks},{"REBOUND",R2::Bounce},
        {"HEADLIGHTS",R2::Headlights},{"TREADS",R2::Tracks},{"DUST",R2::Dust},{"CRATERS",R2::Crater},
        {"COMBAT FLASH",R2::Flashes},{"IMPACT SPARKS",R2::Hits}}},
    {"INSPECT",{{"MATERIAL LOD",Quality},{"LOD BLEND",R2::Transition},{"SITE GUIDES",Guide},
        {"FRAME TIMES",Timing},{"SAVE PNG",Photo},{"60 PNG FRAMES",Burst}}}
};
int studyNumber() {
    return Relight::specialists?1:Relight::yardC?2:!Relight::yardB?0:Relight::yardStudy==YardStudy::hybrid?3:4;
}
bool switchStudy(int next) {
    const bool sites=Relight::specialists;
    Relight::specialists=next==1;
    if (next) try {
        const auto* base=SDL_GetBasePath();
        if (!base) { Relight::specialists=sites; return false; }
        basin::ui::YardSample::mount(std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(base)))/
                                    "assets"/"r1b"/"yard.r1a");
    } catch (const std::exception&) { Relight::specialists=sites; return false; }
    Relight::yardB=next!=0;
    Relight::yardC=next==1 || next==2;
    Relight::yardStudy=!next?YardStudy::disabled:next==4?YardStudy::realtime:YardStudy::hybrid;
    return true;
}
bool available(const Front& f,int id) {
    const auto* v=f.page==Page::field?f.field.get():nullptr;
    const bool lab=v && !v->playback && !v->fromFile && v->match.free();
    if (id==Study) return !f.field;
    if (id==Photo || id==Burst || id==Timing) return v!=nullptr;
    if (id==Channel || id==Probe) return lab && v->lighting7.gpu();
    if (id==Guide || id==Quality || id==Period || id==Cycle || id==BiomeChoice ||
        (id>R2::PersistentEnd && id<R2::End)) return lab;
    return true;
}
}
void Front::openPanel() {
    renderPanel=true; review.shadows=prefs.lighting; original=review; renderNote.clear();
    lastFrame=0;
}
void Front::panelEvent(const SDL_Event& e) {
    auto close=[&]{
        renderPanel=false; lastFrame=0;
        if (prefs.lighting!=review.shadows) { prefs.lighting=review.shadows; storePrefs(); }
        try {
            std::ofstream file(folder/"render.new",std::ios::trunc);
            file<<"WI-RENDER-1 "<<(review.options.off&R2::permanent)<<"\n";
            file.close();
            if (!file) {tell("DISPLAY NOT SAVED");return;}
            std::filesystem::rename(folder/"render.new",folder/"render.ini");
        } catch (...) {tell("DISPLAY NOT SAVED");}
    };
    auto tab=[&](int i){ renderTab=(i+6)%6;renderRow=0;renderNote.clear(); };
    const int count=int(pages[renderTab].rows.size());
    int command=-1;
    if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        switch(e.key.key) {
            case SDLK_ESCAPE:close();return;
            case SDLK_F8:if (e.key.mod&SDL_KMOD_CTRL) close();return;
            case SDLK_LEFT:tab(renderTab-1);return;
            case SDLK_RIGHT:case SDLK_TAB:tab(renderTab+1);return;
            case SDLK_UP:renderRow=(renderRow+count-1)%count;return;
            case SDLK_DOWN:renderRow=(renderRow+1)%count;return;
            case SDLK_A:command=0;break;
            case SDLK_B:command=1;break;
            case SDLK_R:command=2;break;
            case SDLK_D:command=3;break;
            case SDLK_RETURN:case SDLK_SPACE:break;
            default:return;
        }
    } else if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT) {
        const float x=e.button.x-screen.w+372,y=e.button.y-std::floor((screen.h-900)/2);
        if (x<0 || x>=360) return;
        if (y>=15 && y<66 && x>306) { close(); return; }
        if (y>=70 && y<150) { tab(int(x/120)+3*int((y-70)/40));return; }
        if (y>=790 && y<838) command=int(x/90);
        else if (y>=846 && y<889) {close();return;}
        else if (y>=160 && y<160+count*40) renderRow=int((y-160)/40);
        else return;
    } else return;
    renderNote.clear();
    if (command==0) { reference=review;hasReference=true;renderNote="A SAVED   /   CHANGE OPTIONS THEN SWAP";return; }
    if (command==1) {
        if (hasReference) std::swap(review,reference);
        else renderNote="SAVE A FIRST";
        return;
    }
    if (command==2) { review=original;return; }
    if (command==3) { review={};return; }
    const int id=pages[renderTab].rows[renderRow].value;
    if (!available(*this,id)) { renderNote=id==Study?"CHANGE BUILDINGS FROM MAIN OPTIONS":"REQUIRES LIVE SANDBOX OR GPU"; return; }
    auto& o=review.options;
    if (id<R2::End) o.toggle(R2::Item(id));
    else if (id==Study) {
        if (!switchStudy((studyNumber()+1)%5)) {
            renderNote="PACK MISSING OR INVALID   /   UNCHANGED";
            if (!studyNumber() && switchStudy(2)) renderNote="YARD ONLY   /   FOUR PACK UNAVAILABLE";
        } else renderNote="ACTIVE FOR THIS RUN";
        if (window) {
            const auto title=std::string("WI  /  Copper Crossing    R3   ")+
                (Relight::specialists?Relight::stationVersions:Relight::yardB?Relight::yardVersion:"Base");
            const auto caption=Relight::specialists?title+basin::ui::YardSample::coverage():title;
            SDL_SetWindowTitle(window,caption.c_str());
        }
    } else if (id==Shadows) review.shadows=basin::ui::nextLighting(review.shadows);
    else if (id==Quality) o.tier=(o.tier+1)%4;
    else if (id==Guide) o.guides=!o.guides;
    else if (id==Timing) {o.timing=!o.timing;frameTimes.clear();}
    else if (id==Photo || id==Burst) {
        capture=id==Photo?1:60;
        take=Uint64(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
        close();
    } else {
        SDL_Event event{};event.type=SDL_EVENT_KEY_DOWN;
        event.key.key=(id==Cycle || id==Period)?SDLK_F12:SDLK_F10;
        if (id==Cycle || id==Probe) event.key.mod=SDL_KMOD_SHIFT;
        if (id==Channel) event.key.mod=SDL_KMOD_CTRL;
        field->event(event);
        biome=field->biome;
    }
}
void Front::panelDraw(SDL_Renderer* renderer) {
    Canvas c(renderer,screen.density);
    c.move(screen.w-372,std::floor((screen.h-900)/2));
    constexpr auto fg=0xe3eeea,muted=0x94acae,accent=0x7ae4c1,hot=0xffcb80;
    c.box(-12,4,384,892,0x0d1d23); c.box(-12,4,4,892,accent);
    c.label(10,24,"T07  /  RENDERING",fg,2); c.label(323,24,"X",hot,2);
    c.label(10,51,page==Page::field?"WORLD PAUSED   /   LIVE COMPARISON":"DISPLAY OPTIONS   /   CTRL F8 IN GAME",muted);
    for (int i=0;i<6;++i) {
        const float x=120.f*(i%3),y=70.f+40*(i/3);
        c.box(x,y,117,37,i==renderTab?0x28645f:0x192e36);
        c.label(x+12,y+15,pages[i].name,i==renderTab?fg:muted);
    }
    const auto& o=review.options;
    auto status=[&](int id)->std::string {
        const char* source[]{"BASE","FOUR","YARD C","YARD B","REAL"};
        const char* channel[]{"LIT","ALBEDO","NORMAL","ROUGH","AO"};
        const char* levels[]{"AUTO","LOW","MID","HIGH"};
        if (id==Study) return source[studyNumber()];
        if (!available(*this,id)) return "--";
        bool value=false;
        switch(id) {
            case Period:{
                const char* label[]{"DAWN","DAY","DUSK","NIGHT"};
                return field->world.light.minutes?"CYCLE":label[field->world.light.start%4];
            }
            case Cycle:return to_string(field->world.light.minutes)+" MIN";
            case BiomeChoice:return basin::ui::terrainName(field->biome);
            case Quality:return levels[o.tier];
            case Channel:return channel[field->soilChannel];
            case Probe:value=field->soilLamp;break;
            case Shadows:value=review.shadows==basin::ui::LightMode::shadows;break;
            case Guide:value=o.guides;break;
            case Timing:value=o.timing;break;
            case Photo:case Burst:return "GO";
            default:value=o.on(R2::Item(id));
        }
        return value?"ON":"OFF";
    };
    int index=0;
    for (auto row:pages[renderTab].rows) {
        const float y=160.f+40*index;
        const bool chosen=index++==renderRow;
        const auto s=status(row.value);
        const bool live=available(*this,row.value);
        c.box(0,y,357,38,chosen?0x2e4c50:0x162b32);
        if (chosen) c.box(0,y,3,38,hot);
        c.label(10,y+11,row.label,live?fg:muted,2);
        const int scale=s.size()>6?1:2;
        c.label(346-float(s.size()*8*scale),y+(scale==1?15:11),s,!live || s=="OFF"?muted:accent,scale);
    }
    if (renderTab==5) {
        c.label(10,440,"GPU MEMORY   /   UNKNOWN",muted);
        c.label(10,470,"PNG SEQUENCES GO TO CAPTURES",fg);
        c.label(10,490,"CAPTURE EXCLUDES TIMING SAMPLES",fg);
        c.label(10,520,"GUIDES   /   SITE, LIGHT AND FX ANCHORS",muted);
    }
    c.label(8,701,renderNote.empty()?"ARROWS NAVIGATE   /   ENTER CHANGES":renderNote,hot);
    c.label(8,727,"--   MAIN MENU, SANDBOX OR GPU REQUIRED",muted);
    c.label(8,750,"A/B STORES RENDER OPTIONS ONLY",muted);
    const char* labels[]{"A  SAVE","B  SWAP","R  UNDO","D  RESET"};
    for (int i=0;i<4;++i) {
        c.box(i*90.f,790,87,46,0x254249);
        c.label(i*90.f+9,809,labels[i],i==1 && !hasReference?muted:fg);
    }
    c.box(0,846,357,41,0x337368);c.label(57,859,"ESC   /   APPLY",fg,2);
}
void Front::monitor(SDL_Renderer* renderer) {
    const auto now=SDL_GetTicksNS();
    if (!renderPanel && capture>0) {
        lastFrame=0;
        try {
            const auto dir=folder/"captures"/to_string(take);
            std::filesystem::create_directories(dir);
            const auto path=(dir/("frame-"+to_string(1000+60-capture)+".png")).u8string();
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(SDL_RenderReadPixels(renderer,nullptr),SDL_DestroySurface);
            if (!shot || !SDL_SavePNG(shot.get(),reinterpret_cast<const char*>(path.c_str()))) capture=0;
            else { if (!--capture) field->tell("SAVED IN CAPTURES"); return; }
        } catch (...) {capture=0;}
        field->tell("CAPTURE FAILED");return;
    }
    if (!review.options.timing) { lastFrame=0; return; }
    if (!renderPanel && lastFrame) {
        frameTimes.push_back(int((now-lastFrame)/1000));
        if (frameTimes.size()>240) frameTimes.pop_front();
    }
    lastFrame=renderPanel?0:now;
    auto sorted=frameTimes;
    std::sort(sorted.begin(),sorted.end());
    const auto& light=(field->playback?*field->playback:*field).lighting7;
    const auto stats=light.counts();
    Canvas c(renderer,screen.density);
    c.box(20,99,488,69,0x0e2127,230);
    c.label(30,108,std::string(SDL_GetRendererName(renderer))+(light.gpu()?" GPU":" CPU")+
        "   SITES "+to_string(stats.sites)+"   DECODES "+to_string(stats.decodes)+"   UPLOAD "+
        to_string(stats.stampBytes/1024)+" KIB",0x96d7cc);
    if (!sorted.empty()) {
        auto ms=[&](int p){
            const int tenths=sorted[(sorted.size()*p-1)/100]/100;
            return to_string(tenths/10)+"."+to_string(tenths%10)+" MS";
        };
        c.label(30,129,"P95 "+ms(95)+"   P99 "+ms(99)+"   >33.3MS "+
            to_string(sorted.end()-std::upper_bound(sorted.begin(),sorted.end(),33300)),0xf2d599);
    }
    c.label(30,149,"Y "+to_string(stats.studyYards)+"   G "+to_string(stats.station[0])+
        "   B "+to_string(stats.station[1])+"   W "+to_string(stats.station[2])+
        "    SAMPLE "+to_string(sorted.size())+"/240    VRAM N/A",0xe8f5f0);
}
}
