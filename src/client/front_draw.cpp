#include "front.hpp"
#include "art.hpp"
#include "atlas_view.hpp"
#include <algorithm>
#include <bit>
#include <cmath>

namespace wi::copper::ui {
namespace {
using atlas::ui::Canvas;
using atlas::ui::Color;
using std::to_string;
constexpr Color ink=0x0a171d,slate=0x12282e,edge=0x254147,ivory=0xf6eed2,muted=0xa3bcba,
                amber=0xffb85d,aqua=0x59e2bd,red=0xff7966;
void bar(Canvas& c,float x,float y,float width,int value,int maximum,Color color) {
    c.box(x,y,width,6,ink);
    if (value>0) c.box(x,y,width*float(value)/maximum,6,color);
}
std::string clockText(Word t) {
    const auto sec=t/60;
    return to_string(sec/60)+(sec%60<10?":0":":")+to_string(sec%60);
}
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
void menuDraw(Canvas& c,const Front& f) {
    panorama(c);
    c.box(84,60,46,8,amber);
    c.label(145,56,"SINGLE PLAYER    /    T06.5",muted,2);
    c.label(80,110,"COPPER",ivory,8);
    c.label(80,183,"CROSSING",amber,8);
    const auto p=f.page;
    const char* title[]{"MAIN MENU","PLAY GAME","STORY MISSION","RIDGEWATCH","CUSTOM MISSIONS",
        "SKIRMISH","OPTIONS   /   SKIRMISH","LOAD SAVED GAME","SAVE GAME","PAUSED","FIELD GUIDE",
        "AFTER ACTION","QUIT TO DESKTOP?","LEAVE THIS MATCH?","RESTART THIS MATCH?",
        "DISPLAY","AUDIO MIXER","KEY BINDINGS  1 / 2","KEY BINDINGS  2 / 2","KEEP THESE SETTINGS?"};
    c.label(mx,264,title[int(p)],aqua,2);
    const auto m=f.menu();
    for (int i=0;i<m.size;++i) {
        const float v=my+i*pitch;
        const bool active=i==f.focus;
        c.box(mx,v,mw,mh,active?amber:slate);
        c.box(mx,v,5,mh,active?ivory:edge);
        c.label(mx+22,v+21,m.labels[i],active?ink:ivory,2);
        if (active) c.label(mx+mw-39,v+21,">",ink,2);
    }
    auto info=[&](std::string name,std::string a,std::string b,std::string d) {
        c.box(751,672,613,161,ink); c.box(751,672,613,4,aqua);
        c.label(774,695,name,aqua,2); c.label(774,733,a,ivory,2);
        c.label(774,766,b,ivory,2); c.label(774,799,d,muted,2);
    };
    if (p==Page::play)
        info("SANDBOX   /   BASIN","PRACTICE WITHOUT A COMPUTER FOE.","BUILD, MINE AND TEST BOTH SIDES.","F1 FIELD GUIDE   /   F2 SWAP TEAM");
    else if (p==Page::finished) {
        const auto& w=f.game.world;
        auto score=[](const Base& b){ return to_string(b.hp)+" HP   +"+to_string(b.earned)+"   BUILT "+to_string(b.built); };
        info(w.result==Result::victory?"VICTORY":w.result==Result::draw?"DRAW":"DEFEAT",
             "WEST   "+score(w.base[0]),"EAST   "+score(w.base[1]),std::string(w.config().name)+"   "+clockText(w.tick)+"    TICK  "+to_string(w.tick));
    } else if (p==Page::loading || p==Page::saving)
        info(f.backup?"PREVIOUS COPIES":"COPPER CROSSING   /   SAVES","3 SLOTS   /   ONE BACKUP EACH",
             "GAME SECONDS   /   RULE   /   SEED",p==Page::saving?"SAVE REPLACES CURRENT SLOT":"LOAD RESUMES PAUSED");
    else if (p==Page::custom)
        info("NO CUSTOM MISSIONS","NO MAPS ARE INSTALLED.","BUILT-IN MISSIONS ARE IN STORY.","CUSTOM IMPORT PLANNED FOR T07");
    else if (p==Page::missions || p==Page::story)
        info("RIDGEWATCH   /   T05","DEFEND THE WEST RELAY.","D TO DEPLOY   /   SPACE TO START","SEPARATE SAVE   /   ESC TO RETURN");
    else if (p==Page::confirm) {
        const auto now=SDL_GetTicks();
        info("DISPLAY TEST","KEEP ONLY IF THE SCREEN IS CLEAR.",
             "RESTORING IN "+to_string(now<f.deadline?(f.deadline-now+999)/1000:0)+" SECONDS","ESC RESTORES PREVIOUS MODE.");
    } else if (p==Page::video)
        info("DISPLAY AND ACCESSIBILITY","PICK A MODE THEN RUN THE TEST.","KEEP TO SAVE OR ESC TO RESTORE.","THE TEST TIMES OUT IN 12 SEC.");
    else if (p==Page::keys || p==Page::moreKeys)
        info("SKIRMISH CONTROLS","CHOOSE A ROW AND PRESS A KEY.","DUPLICATE KEYS ARE SWAPPED.","ESC CANCELS   /   0-9 FOR GROUPS");
    else if (p==Page::sound)
        info("AUDIO MIXER","CLICK TO CHANGE IN 25% STEPS.","MASTER CONTROLS ALL CHANNELS.","0% MUTES THE CHANNEL.");
    else if (p==Page::setup) {
        const bool classic=f.rule==Rule::classic;
        const auto cfg=rulesFor(f.rule);
        if (profiled(f.rule)) {
            info(std::string(cfg.name)+"   /   T-29 BROADSWORD",
                 classic?"TURN THEN MOVE   /   HALT TO FIRE":"STEER AND FIRE   /   REROUTE",
                 "450 CR   /   16 SEC   /   QUEUE "+to_string(cfg.queueMax),
                 "125 HP   /   RANGE 3   /   HQ 500");
        } else info("T06   /   ORIGINAL TRIAL","4D AND 8D USE GRID MOVES.","CONTINUOUS ADDS TURN AND BRAKE.","SAVED GAMES KEEP THEIR RULES.");
        c.label(84,662,"ARTWORK",aqua,2);
        if (f.art.active()) {
            f.art.headquarters(130,730,false,cfg.baseHP,cfg.baseHP,0);
            f.art.tank(203,731,0,1,0,false,0);
            f.art.tank(272,731,1800,-1,0,true,0);
            c.label(321,714,"HQ AND LIGHT TANK",ivory,2);
            c.label(321,744,"LOCAL PNG   /   73 FRAMES",muted);
        } else {
            c.label(84,704,f.art.enabled?"USING BUILT-IN ART":"CLASSIC ART IS OFF",ivory,2);
            c.label(84,742,"LINK THE CLASSIC FOLDER IN CLASSIC-PATH.TXT",muted);
        }
    }
    else if (p==Page::options)
        info("LOCAL SETTINGS","SPEED APPLIES TO NEW MATCHES.","CHANGES ARE SAVED AUTOMATICALLY.","SAVED GAMES KEEP THEIR RULES.");
    else if (p==Page::help || p==Page::pause)
        info("FIELD GUIDE","SHIFT + RIGHT CLICK ADDS A STOP",
             f.hot(selectAll)+" ALL   "+f.hot(automatic)+" AUTO   "+f.hot(cancel)+" CANCEL",
             f.hot(attack)+" ATTACK  "+f.hot(train)+" TRAIN  "+f.hot(hold)+" HOLD");
    else info("01    /    COPPER FORD","CAPTURE THE TWO OIL WELLS.","DESTROY THE EAST COMMAND POST.","1 PLAYER   /   1 COMPUTER");
    c.label(84,856,SDL_GetTicks()<f.until?f.note:"UP / DOWN     ENTER SELECT     ESC BACK",muted,1);
}

void landscape(Canvas& c,const World& w,const ClassicArt& art) {
    const auto cfg=w.config();
    c.box(left-3,top-3,cols*tile+6,rows*tile+6,edge);
    for (int j=0;j<rows;++j) for (int i=0;i<cols;++i) {
        const auto u=left+tile*i,v=top+tile*j;
        int n=(i*197+j*113+i*j*11)%211;
        const bool road=j==4 || j==10;
        const bool bridge=i==12 && std::abs(j-7)>=2 && std::abs(j-7)<=4;
        if (i==12 && !bridge) {
            c.box(u,v,42,42,0x1e4959);
            for (int k=0;k<4;++k) c.box(u+float((n+3*k)%23),v+8+9.f*k,12,2,0x407481);
            c.box(u,v,3,42,0x78917c); c.box(u+39,v,3,42,0x77927d);
        } else if (!terrain().open(i,j)) {
            c.box(u,v,42,42,0x413633);
            c.box(u+2,v+1,39,35,0x835340);
            c.box(u+4,v+1,34,23,0xb97850);
            c.box(u+6,v+3,26,5,0xde9c65);
            c.box(u+14,v+17,21,5,0x985b3d);
        } else {
            constexpr Color colors[]{0x514635,0x564935,0x514738,0x524637};
            c.box(u,v,tile,tile,bridge?0x766348:road?0x69563b:colors[n%4]);
            if (road) for (float d:{6.f,31.f}) {
                c.box(u,v+d,42,3,0x453f32); c.box(u,v+d+3,42,2,0x89714a);
            }
            if (bridge) for (int k=0;k<6;++k) c.box(u+7*k,v,2,42,0x413931);
            else {
                c.box(u+n%33,v+n%31,5,3,0x3b382e);
                c.box(u+n%33,v+n%31,4,1,0x907457);
                if (!road && !(n%11)) {
                    c.box(u+6,v+17,20,7,0x39382d);
                    c.box(u+9,v+9,10,10,0x707844);
                    c.box(u+15,v+7,9,8,0x959352);
                }
            }
        }
        if (!w.sees(0,{i,j})) {
            client::require(SDL_SetRenderDrawColor(c.r,7,20,29,109));
            SDL_FRect shade{u,v,tile,tile};
            client::require(SDL_RenderFillRect(c.r,&shade));
        }
    }
    for (int k=0;k<2;++k) {
        const auto u=x(hq[k]),v=y(hq[k]);
        const Color color=k?red:aqua;
        if (art.active()) art.headquarters(u,v,k!=0,w.base[k].hp,cfg.baseHP,w.tick);
        else {
            c.box(u-22,v-20,46,45,ink);
            c.box(u-18,v-19,36,36,0x668182);
            for (int z=0;z<3;++z) c.box(u-15,v-13+z*8.f,30,5,0x2b4241);
            c.box(u-15,v+10,30,5,color);
            c.box(u+8,v-37,3,23,ivory); c.box(u+8,v-37,12,9,color);
        }
        c.box(u-38,v+23,76,24,ink);
        c.label(u-28,v+26,k?"EAST HQ":"WEST HQ",color);
        bar(c,u-35,v+38,70,w.base[k].hp,cfg.baseHP,color);
        const auto a=x(pump[k]),b=y(pump[k]);
        const auto owned=w.owner[k];
        const Color tone=owned==0?aqua:owned==1?red:amber;
        c.mark(a,b,21,tone); c.mark(a,b,20,tone);
        c.box(a-12,b-13,25,25,ink);
        c.box(a-8,b-10,16,19,tone);
        c.box(a-8,b-5,16,3,edge); c.box(a-8,b+3,16,3,edge);
        const auto caption=std::string(k?"SOUTH +":"NORTH +")+to_string(cfg.well);
        const float half=float(caption.size())*4;
        c.box(a-half-5,b-51,half*2+10,27,ink);
        c.label(a-half,b-46,caption,tone);
        bar(c,a-half,b-34,half*2,std::abs(w.control[k]),90,w.control[k]<0?red:aqua);
    }
}
// Render poses and picking share this interpolation. No samples feed back
// into the command tape, occupancy, or the world fingerprint.
SDL_FPoint center(const Vehicle& a,Word tick) {
    if (a.motor.moving()) {
        float t=float(a.motor.distance)/a.leg();
        return {x(a.at)+(x(a.motor.to)-x(a.at))*t,y(a.at)+(y(a.motor.to)-y(a.at))*t};
    }
    float t=tick?float(1+(tick-1)%beat)/beat:1.f;
    return {x(a.from)+(x(a.at)-x(a.from))*t,y(a.from)+(y(a.at)-y(a.from))*t};
}
void chassis(Canvas& c,float u,float v,float radians,bool friendly,Color stripe) {
    const float co=std::cos(radians),si=std::sin(radians);
    auto patch=[&](float a,float b,float width,float height,Color shade) {
        const SDL_FColor color{float(shade>>16)/255.f,float((shade>>8)&255)/255.f,float(shade&255)/255.f,1.f};
        auto vertex=[&](float i,float j) {
            return SDL_Vertex{{u+co*i-si*j,v+si*i+co*j},color,{0,0}};
        };
        const SDL_Vertex quad[]{vertex(a,b),vertex(a+width,b),vertex(a+width,b+height),vertex(a,b+height)};
        const int order[]{0,1,2,0,2,3};
        client::require(SDL_RenderGeometry(c.r,nullptr,quad,4,order,6));
    };
    patch(-13,-10,30,23,0x272725);
    for (float d:{-12.f,7.f}) {
        patch(-15,d,30,6,ink);
        for (int n=0;n<6;++n) patch(-14+n*5.f,d+1,3,4,0x566166);
    }
    patch(-14,-7,28,15,ink);
    patch(-13,-7,26,12,friendly?0x397c73:0xa34e40);
    patch(-11,-7,22,3,stripe);
    patch(10,-5,3,3,ivory);
    patch(10,3,3,3,ivory);
}
void vehicles(Canvas& c,Front& f) {
    const auto& g=f.game;
    const auto& w=g.world;
    f.shown={};
    for (int i=0;i<total;++i) {
        const auto& a=w.units[i];
        const bool friendly=i<capacity;
        if (!a.active() || (!friendly && !w.sees(0,a.location()))) continue;
        const auto cur=center(a,w.tick);
        float u=cur.x,v=cur.y;
        float yaw=float(a.motor.yaw);
        if (f.previousTick+1==w.tick && f.fraction<1 && !f.paused &&
            f.previous[i].serial==a.serial && (friendly || w.sees(0,f.previous[i].location()))) {
            const auto& old=f.previous[i];
            const auto p=center(old,f.previousTick);
            const float amount=1-f.fraction;
            u+=(p.x-u)*amount; v+=(p.y-v)*amount;
            yaw-=float((a.motor.yaw-old.motor.yaw+5400)%3600-1800)*amount;
        }
        if (!friendly && !w.sees(0,at(u,v))) continue;
        const bool selected=friendly && (g.selected&(1u<<i));
        const Color color=friendly?(f.prefs.contrast?0x64ddff:aqua):(f.prefs.contrast?0xffad47:red);
        if (friendly) f.shown[i]={{u,v},a.serial};
        if (friendly && (f.highlight&(1u<<i)) && SDL_GetTicks()<f.pulse)
            c.mark(u,v,24+float((f.pulse-SDL_GetTicks())%320)/40,amber);
        if (selected) {
            c.mark(u,v,19,color);
            if (a.job==Order::move) {
                for (int n=1;n<18;++n)
                    c.box(u+(x(a.target)-u)*n/18,v+(y(a.target)-v)*n/18,2,2,ivory);
                c.mark(x(a.target),y(a.target),13,aqua);
                for (int k=0;k<a.pending;++k) {
                    auto start=k?a.route[k-1]:a.target;
                    c.line(x(start),y(start),x(a.route[k]),y(a.route[k]),amber);
                    c.mark(x(a.route[k]),y(a.route[k]),10,amber);
                }
            }
        }
        const bool shot=a.fired && w.tick-a.fired<8 && w.sees(0,a.aim);
        if (shot) {
            c.line(u,v,x(a.aim),y(a.aim),amber);
            c.box(x(a.aim)-4,y(a.aim)-4,8,8,amber);
        }
        const Cell aim=a.fired && w.tick-a.fired<30?a.aim:a.target;
        float dx=float(aim.x-a.at.x),dy=float(aim.y-a.at.y);
        if (motorized(w.rule) && !shot) {
            const float r=yaw*0.00174532925f;
            dx=std::cos(r); dy=std::sin(r);
        }
        if (!dx && !dy) dx=friendly?1.f:-1.f;
        const float len=std::hypot(dx,dy);
        dx*=19/len; dy*=19/len;
        if (f.art.active()) {
            if (!motorized(w.rule)) yaw=std::atan2(dy,dx)*572.957795f;
            f.art.tank(u,v,yaw,dx,dy,!friendly,shot?(w.tick-a.fired<4?1:2):0);
            c.box(u-6,v+15,12,3,color);
        } else {
            chassis(c,u,v,yaw*0.00174532925f,friendly,color);
            c.line(u,v,u+dx,v+dy,ink); c.line(u,v-1,u+dx,v+dy-1,ivory);
            c.box(u-7,v-8,14,14,ink);
            c.box(u-6,v-7,12,10,a.hit && w.tick-a.hit<9?ivory:color);
            c.box(u-4,v-5,5,4,slate);
            if (shot) c.box(u+dx-2,v+dy-2,5,5,ivory);
        }
        if (f.prefs.bars || selected) bar(c,u-15,v-22,30,a.hp,w.config().unitHP,color);
    }
    const auto cursor=at(f.mouse.x,f.mouse.y);
    if (!f.tape && !f.drag && g.selected && cursor!=off) {
        const bool legal=terrain().open(cursor.x,cursor.y) && cursor!=hq[0];
        c.mark(x(cursor),y(cursor),19,!legal?red:cursor==hq[1]?amber:ivory);
    }
    if (f.prefs.bigPointer && cursor!=off) {
        c.mark(f.mouse.x,f.mouse.y,16,ivory);
        c.mark(f.mouse.x,f.mouse.y,17,ink);
    }
    if (f.drag) {
        const auto a=f.press,b=f.mouse;
        c.line(a.x,a.y,b.x,a.y,ivory); c.line(b.x,a.y,b.x,b.y,ivory);
        c.line(a.x,b.y,b.x,b.y,ivory); c.line(a.x,b.y,a.x,a.y,ivory);
    }
}
void board(Canvas& c,Front& f) {
    const auto& g=f.game;
    const auto& w=g.world;
    const auto& b=w.base[0];
    const auto cfg=w.config();
    auto metric=[&](float u,const char* title,std::string value,Color color) {
        c.label(u,25,title,muted);
        c.label(u,48,value,color,2);
    };
    c.box(0,0,1440,94,slate);
    c.box(35,24,6,48,amber);
    c.label(57,25,"COPPER FORD",ivory,3);
    std::string status=w.rule==Rule::drive?"CONTINUOUS   /   WEST":"SKIRMISH   /   WEST COMPANY";
    if (profiled(w.rule)) status=std::string(cfg.name)+"   /   WEST   /   "+(f.art.active()?"CLASSIC ART":"BUILT-IN");
    if (f.tape) status="REPLAY   /   "+f.hot(replayKey)+" RETURN";
    c.label(57,62,status,f.tape?amber:muted);
    metric(365,"WEST HQ",to_string(b.hp)+"/"+to_string(cfg.baseHP),aqua);
    metric(553,"CREDITS",to_string(b.credits),amber);
    metric(705,"VEHICLES",to_string(std::popcount(w.live()))+"/12",ivory);
    metric(883,"EAST HQ",to_string(w.base[1].hp)+"/"+to_string(cfg.baseHP),red);
    metric(1080,"ELAPSED",clockText(w.tick),ivory);
    metric(1260,"SPEED",f.paused?"PAUSED":to_string(g.speed)+"X",f.paused?amber:aqua);
    landscape(c,w,f.art);
    vehicles(c,f);
    c.box(1110,121,296,268,slate);
    c.label(1129,142,"FIELD ORDERS",ivory,2);
    c.label(1129,180,"TAKE BOTH OIL WELLS",muted);
    c.label(1129,199,"DESTROY THE EAST HQ",muted);
    c.label(1129,235,"INCOME +"+to_string(w.income(0))+"/SEC",amber,2);
    c.label(1129,278,"SELECTED   "+to_string(std::popcount(g.selected)),aqua,2);
    c.label(1129,319,"FACTORY   "+to_string(b.queue)+" / "+to_string(cfg.queueMax),ivory,2);
    bar(c,1129,351,254,b.work,cfg.buildTicks,amber);
    if (cfg.installments && b.queue) {
        const bool stalled=b.work<cfg.buildTicks && b.credits<cfg.paid(b.work+1)-cfg.paid(b.work);
        c.label(1129,368,b.work==cfg.buildTicks?"WAITING FOR SPACE":stalled?"WAITING FOR FUNDS":
            "PAID "+to_string(cfg.paid(b.work))+" / "+to_string(cfg.cost)+"   "+to_string((cfg.buildTicks-b.work+59)/60)+"S",stalled?red:muted);
    }
    const std::string labels[]{"TRAIN   -"+to_string(cfg.cost),std::string("AUTO    ")+(b.automatic?"ON":"OFF"),"ATTACK HQ","HOLD","CANCEL"};
    for (int i=0;i<5;++i) {
        const auto q=actionY+i*56.f;
        c.box(panelX,q,296,48,i==1 && b.automatic?0x225044:slate);
        c.box(panelX+12,q+8,32,32,ink);
        const auto key=f.hot(i);
        c.label(panelX+28-float(key.size())*(key.size()==1?8:4),q+(key.size()==1?16:20),key,i==1?aqua:amber,key.size()==1?2:1);
        c.label(panelX+59,q+16,labels[i],ivory,2);
    }
    c.box(panelX,700,296,50,edge);
    c.label(1130,717,"ESC   MENU",ivory,2);
    c.box(34,777,1372,1,edge);
    std::string hint="Right-click a well. "+f.hot(automatic)+" toggles automatic production.";
    if (w.owner[0]==0 && w.owner[1]==0) hint="Both wells secured. "+f.hot(selectAll)+" selects all. "+f.hot(attack)+" attacks the east HQ.";
    if (f.paused) hint=f.hot(pause)+(w.tick?" to resume. Esc opens the match menu.":" to start. Send vehicles to the two amber wells.");
    if (f.tape) hint="Playing recorded orders. "+f.hot(replayKey)+" returns to the live match.";
    if (SDL_GetTicks()<f.until) hint=f.note;
    c.label(35,802,hint,ivory,2);
    c.label(35,860,f.hot(selectAll)+" ALL    CTRL + 1-0 GROUP    SHIFT + RMB WAYPOINT    "+f.hot(replayKey)+" REPLAY    "+f.hot(saveKey)+
        " SAVE    "+f.hot(loadKey)+" LOAD    "+f.hot(pause)+" PAUSE    "+f.hot(rateKey)+" SPEED    ESC MENU",muted);
}
}
void Front::draw(SDL_Renderer* r,SDL_Texture* infantry) {
    if (page==Page::sandbox) { field->present(fraction); field->draw(r); return; }
    if (page==Page::ridge) { ridge.shown=watch::ui::draw(r,infantry,ridge); return; }
    if (page==Page::setup || page==Page::combat) art.ensure(r,folder);
    Canvas c(r);
    c.color(ink); client::require(SDL_RenderClear(r));
    if (page==Page::combat) board(c,*this);
    else menuDraw(c,*this);
}
}
