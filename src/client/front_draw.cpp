#include "front.hpp"
#include "canvas.hpp"
#include <algorithm>
#include <cmath>

namespace wi::ui {
namespace {
constexpr Color ink=0x0a171d,slate=0x12282e,edge=0x254147,ivory=0xf6eed2,muted=0xa3bcba,
                amber=0xffb85d,aqua=0x59e2bd,red=0xff7966;
void panorama(Canvas& c) {
    // Copper dusk. Draw in coarse horizontal bands so no external menu asset is needed.
    constexpr Color sky[]{0x274055,0x40566c,0x6a6976,0xa77b73,0xdf8d63,0xffac64,0xffc172};
    for (int j=0;j<7;++j) c.box(644,j*64.f,796,65,sky[j]);
    for (int i=0;i<25;++i) {
        const int n=(17*i+131*i*i)%377;
        c.box(740.f+n*1.7f,float((n*5)%165),3+(i%3)*2.f,3,0xc3b5a3);
    }
    for (int j=-27;j<=27;++j) {
        const auto half=std::floor(std::sqrt(27.f*27-j*j))*4;
        if (j>12 && j%4==0) continue;
        c.box(1190-half,211+j*4.f,half*2+1,4,j>8?0xffde87:0xffefab);
    }
    for (int i=0;i<11;++i) {
        float u=float(766+((89*i)%610)),v=float(110+(83*i)%170);
        c.box(u,v,35+(i%4)*29.f,4,0xffb271);
        c.box(u+14,v-4,22+(i%4)*12.f,4,0xffb271);
    }
    for (int i=0;i<200;++i) {
        const float u=644+i*4.f;
        const int far=332+std::abs(i%48-24)*2-std::abs(i%75-30)*2+i%4;
        const int near=420+std::abs(i%77-38)-std::abs(i%93-46)*2+i%5;
        c.box(u,float(far),4,310,0xa65d4e);
        c.box(u,float(far+15+i%13),4,305,0x784748);
        c.box(u,float(near),4,254,0x403441);
        if (i%9==0) c.box(u,float(near+20),5,70,0x583d41);
    }
    c.box(644,471,796,184,0x87554b);
    for (int j=0;j<42;++j) {
        const float u=1192.f-j*7+std::floor(44*std::sin(float(j)*.21f));
        const float width=18+j*4.f;
        c.box(u-width,471+4.f*j,width*2,4,0x38505b);
        c.box(u-width+9,471+4.f*j,width*.65f,4,j%3?0x64717b:0xffb064);
        c.box(697+float((j*97)%700),471+j*4.f,12+(j%5)*10.f,3,0xc38054);
    }
    for (int n=0;n<3;++n) {
        const float u=845.f+n*41,v=472.f+n*8;
        c.box(u-18,v-37,39,38,0x2d3039);
        c.box(u-10,v-44,21,9,0x2d3039);
        c.box(u-1,v-100,3,60,0x2d3039);
        c.box(u-3,v-102,7,5,amber);
        for (int i=0;i<3;++i) c.box(u-12+i*9.f,v-30,5,4,amber);
    }
    for (int i=0;i<200;++i) {
        float v=630.f-std::abs(i-88)*.53f+(i%6);
        c.box(644+4.f*i,v,4,400,0x14242b);
        c.box(644+4.f*i,v,4,6,0x392f34);
    }
    // Side view of a low tracked carrier on the near bank.
    c.box(985,602,364,16,ink);
    c.box(1003,562,293,49,0x0b1a20);
    for (int i=0;i<7;++i) {
        const float u=1009+40.f*i;
        c.box(u,567,34,37,0x334247);
        c.box(u+5,569,24,31,0x203237);
        c.box(u+10,579,14,12,0x54615a);
    }
    c.box(973,544,341,28,0x263a3c);
    c.box(990,522,291,31,0x465952);
    c.box(999,519,277,7,0xb29b66);
    c.box(973,547,341,6,0x8a7c52);
    c.box(1041,503,184,18,0x213537);
    c.box(1060,473,131,34,0x31474a);
    c.box(1071,465,95,13,0x64725a);
    c.box(1071,464,95,4,0xe0ad63);
    c.box(1098,452,39,12,0x213536);
    c.box(1031,427,3,94,0x213536);
    c.box(1028,423,8,6,red);
    c.box(1167,480,178,11,0x22393a);
    c.box(1167,478,178,4,0xc69753);
    c.box(1333,475,33,18,0x202a30);
    c.box(1083,487,30,8,aqua);
    c.box(1094,480,8,23,aqua);
    for (int j=0;j<6;++j) c.box(1007+j*10.f,531,5,11,ink);
    c.box(1281,554,21,9,amber);
    c.box(0,0,648,900,ink);
    for (int i=0;i<225;++i) c.box(646,i*4.f,143.f-std::min(121,i)*.95f,4,ink);
}
void drawMenu(Canvas& c,const Front& f) {
    const float W=f.screen.w,H=f.screen.h;
    // The picture covers the window, the menu keeps its size.
    const float cover=std::max(W/basin::ui::designW,H/basin::ui::designH);
    c.magnify(cover);
    c.move(0,H/cover-basin::ui::designH);
    panorama(c);
    c.magnify(1);
    c.move(0,std::floor((H-basin::ui::designH)/2));
    c.box(84,60,46,8,amber);
    c.label(145,56,"SINGLE PLAYER",muted,2);
    c.label(80,110,"COPPER",ivory,8);
    c.label(80,183,"CROSSING",amber,8);
    const char* title[]{"MAIN MENU","PLAY","SKIRMISH","STORY MISSIONS","CUSTOM MISSIONS","LOAD SAVED GAME","SAVE GAME",
        "OPTIONS","DISPLAY","AUDIO MIXER","KEY BINDINGS  1 / 2","KEY BINDINGS  2 / 2","QUIT TO DESKTOP?",
        "PAUSED","AFTER ACTION","START OVER?","LEAVE THIS BATTLE?","","REPLAYS"};
    c.label(mx,264,title[int(f.page)],aqua,2);
    const auto rows=f.menu();
    for (int i=0;i<int(rows.size());++i) {
        const float v=my+i*pitch;
        const bool active=i==f.focus;
        c.box(mx,v,mw,mh,active?amber:slate);
        c.box(mx,v,5,mh,active?ivory:edge);
        c.label(mx+22,v+21,rows[i],active?ink:ivory,2);
        if (active) c.label(mx+mw-39,v+21,">",ink,2);
    }
    const auto now=SDL_GetTicks();
    c.label(84,856,now<f.until?f.note:"UP / DOWN     ENTER SELECT     ESC BACK",muted,now<f.until?2:1);
    // The note keeps to the lower right corner.
    c.move(W-basin::ui::designW,H-basin::ui::designH);
    auto info=[&](const std::string& name,const std::string& a,const std::string& b,const std::string& d) {
        c.box(751,672,653,161,ink); c.box(751,672,653,4,aqua);
        c.label(774,695,name,aqua,2); c.label(774,733,a,ivory,2);
        c.label(774,766,b,ivory,2); c.label(774,799,d,muted,2);
    };
    using std::to_string;
    const auto* m=f.field?&f.field->match:nullptr;
    auto clock=[](int t) { t=t*2/25; return to_string(t/60)+(t%60<10?":0":":")+to_string(t%60); };
    switch (f.page) {
        case Page::replays: {
            const int index=f.libraryPage*Front::perPage+f.focus;
            if (f.library.empty())
                info("NO REPLAYS YET","FINISH A SKIRMISH OR USE SAVE REPLAY.",
                     "SHIFT+"+f.hot(replayKey)+" SAVES A BATTLE IN PROGRESS.","ESC BACK");
            else if (index<int(f.library.size()) && f.focus<Front::perPage) {
                const auto& item=f.library[index];
                info(item.date,item.detail,item.start,"ENTER TO WATCH    ESC BACK");
            } else info("REPLAYS",to_string(f.library.size())+" RECORDINGS","NEWEST FIRST","ESC BACK");
            break;
        }
        case Page::story: info("STORY MISSIONS","NOTHING TO PLAY HERE YET.","MISSIONS WILL BE ADDED LATER.","ESC BACK"); break;
        case Page::custom: info("CUSTOM MISSIONS","NOTHING TO PLAY HERE YET.","IMPORTING MISSIONS COMES LATER.","ESC BACK"); break;
        case Page::loading: case Page::saving:
            info(f.backup?"PREVIOUS COPIES":"SAVES   /   SKIRMISH","EACH SLOT KEEPS ONE OLDER COPY.",
                f.page==Page::saving?"SAVING REPLACES WHAT IS THERE.":"A LOADED GAME STARTS PAUSED.","IN FIELD   "+f.hot(saveKey)+" SAVE   "+f.hot(loadKey)+" LOAD"); break;
        case Page::paused: case Page::restart: case Page::abandon:
            info(m->title(),std::string("COMPUTERS   /   ")+to_string(m->world.sides()-1)+" CPU","GAME TIME   "+clock(m->world.ticks),"ESC BACK"); break;
        case Page::finished: {
            const auto& w=m->world;
            if (w.sides()>2) {
                auto row=[&](int i) {
                    if (i>=w.sides()) return std::string{};
                    return std::string(basin::sideName(w,i))+(w.alliance[i]?" T"+to_string(w.alliance[i]):"")+
                        " "+to_string(w.team[i].kills)+"K "+(w.active(i)?"IN":"OUT");
                };
                info(std::string(w.result==1?"VICTORY":w.result==2?"DEFEAT":"DRAW")+"   /   "+clock(w.ticks),
                     row(0)+"  "+row(1),row(2)+"  "+row(3),m->title()+"   /   K = KILLS");
                break;
            }
            auto line=[&](int s) { const auto& t=w.team[s]; return to_string(t.kills)+"K   "+to_string(t.trained)+" UNITS   "+to_string(t.delivered)+" CR"; };
            info(w.result==1?"VICTORY   /   "+clock(w.ticks):w.result==2?"DEFEAT   /   "+clock(w.ticks):"DRAW",std::string(basin::sideName(w,0))+"  "+line(0),std::string(basin::sideName(w,1))+"  "+line(1),m->title()); break;
        }
        case Page::options:
            info("LOCAL SETTINGS","CHANGES ARE SAVED AUTOMATICALLY.","SPEED APPLIES TO NEW BATTLES.",f.hot(rateKey)+" CHANGES SPEED IN THE GAME."); break;
        case Page::video:
            if (f.focus==5) info("T07   /   RENDERING","COMPARE LIGHT AND MATERIALS","CTRL F8   OPEN IN GAME","ESC   APPLY AND RETURN");
            else if (f.focus==4) info("SCENE LIGHTING","SHIFT F8   CYCLE IN PLAY OR REPLAY",
                                 "DYNAMIC   FLASHES AND MATERIALS","SHADOWS   ADD SUN AND CONTACT");
            else if (f.focus==3) info("HEALTH BARS",f.hot(barsKey)+"   TOGGLE DURING PLAY OR REPLAY",
                                 "ON   SHOW ALL VISIBLE HEALTH BARS","OFF   SELECTED, HOVERED OR DAMAGED");
            else info("DISPLAY","CHANGES APPLY AT ONCE.","AUTOMATIC SIZE FOLLOWS WINDOWS.","THE INTERFACE ALWAYS FITS THE WINDOW");
            break;
        case Page::keys: case Page::moreKeys:
            info("CONTROLS","CHOOSE A ROW AND PRESS A KEY.","DUPLICATE KEYS ARE SWAPPED.","ESC CANCELS"); break;
        case Page::sound:
            info("AUDIO MIXER","CLICK TO CHANGE IN 25% STEPS.","MASTER CONTROLS ALL CHANNELS.","0% MUTES THE CHANNEL."); break;
        default:
            if (f.page==Page::play && f.focus==3) info("SANDBOX","PRACTICE WITHOUT A COMPUTER FOE.","YOU COMMAND BOTH SIDES.","F2 SWAPS SIDES");
            else info("COPPER CROSSING","BUILD, MINE AND FIGHT.","SKIRMISH AND FREE PLAY.","F1 FIELD GUIDE");
    }
    c.move(0,0);
}
}
void Front::draw(SDL_Renderer* r) {
    if (page==Page::field) {
        field->bindings=prefs.key;
        field->lighting7.mode=renderPanel?review.shadows:prefs.lighting;
        field->lighting7.options=review.options;
        field->fit(screen);
        if (!renderPanel) field->present(fraction);
        field->draw(r,prefs.alwaysBars);
        monitor(r);
        if (renderPanel) panelDraw(r);
        return;
    }
    Canvas c(r,screen.density);
    c.color(ink); require(SDL_RenderClear(r));
    if (page==Page::skirmish) { lobbyDraw(r); return; }
    drawMenu(c,*this);
    if (renderPanel) panelDraw(r);
}
}
