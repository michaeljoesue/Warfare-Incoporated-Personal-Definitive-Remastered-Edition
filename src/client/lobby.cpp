#include "front.hpp"
#include "canvas.hpp"
#include <cmath>
#include <stdexcept>

namespace wi::ui {
namespace {
using namespace basin;
using std::to_string;
constexpr Color ink=0x0a171d,slate=0x142a32,edge=0x26454c,paper=0xfff3d6,
                mint=0x63e4c6,muted=0xa4c1bf,honey=0xffb65b,dim=0x66858b;
constexpr float west=56,span=782,previewX=904,previewY=207,step=7;
constexpr int backId=28;
constexpr const char* terrain[]{"GRASSLAND","SNOW","DESERT"};
constexpr const char* headers[]{"CONTROLLER","DIFFICULTY","COLOR","TEAM","START"};
constexpr int credits[]{3000,5000,10000};
bool inside(SDL_FRect r,float x,float y) {
    return x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h;
}
int choices(const Setup& s,int editing) {
    const int count[]{3,3,8,5,s.capacity()};
    return count[(editing-8)%5];
}
bool enabled(const Setup& s,int id) {
    if (id<8 || id==backId) return true;
    const int row=(id-8)/5,col=(id-8)%5;
    if (row>=s.capacity()) return false;
    const auto role=s.seats[row].role;
    return !col || (role!=closed && (col!=1 || role==computer));
}
SDL_FRect marker(int map,int j) {
    const int p=pads[map][j];
    return {previewX+step*(col(p)+2)-18,previewY+step*(row(p)+2)-18,36,36};
}
void center(Canvas& c,SDL_FRect r,const std::string& label,Color tint,int scale=2) {
    c.label(r.x+std::floor((r.w-8*scale*label.size())/2),r.y+std::floor((r.h-8*scale)/2),label,tint,scale);
}
int current(const Setup& s,int id) {
    const auto& p=s.seats[(id-8)/5];
    switch ((id-8)%5) {
        case 0:return p.role;
        case 1:return p.skill<0?s.level:p.skill;
        case 2:return p.color;
        case 3:return p.team;
        default:return p.spawn;
    }
}
}
std::filesystem::path Front::installedMaps() {
    const char* base=SDL_GetBasePath();
    if (!base) throw std::runtime_error("game directory");
    const std::string path(base);
    return std::filesystem::path(std::u8string(path.begin(),path.end()));
}
void Front::previewMap(int index) {
    const int previous=setup.capacity();
    setup.map=index;
    if (previous!=setup.capacity()) {
        const int player=setup.seatFor(0);
        if (player<0) {
            for (auto& p:setup.seats) if (p.role==human) p.role=computer;
            setup.seats[0].role=human;
        }
        for (int j=0;j<4;++j) setup.seats[j].spawn=j;
    }
    editing=10+5*std::max(0,setup.seatFor(0));
    hover=-1;
    overview=std::make_unique<basin::World>();
    try { if (basin::battlefield(installedMaps(),index,*overview)) return; }
    catch (const std::exception&) {}
    overview.reset();
    tell("MAP MISSING OR INVALID");
}
SDL_FRect Front::lobbyRect(int id) const {
    if (!id) return {876,783,504,68};
    if (id==backId) return {west,783,158,68};
    if (id<=3) return {west+(id-1)*264,139,254,77};
    if (id<=7) return {west+(id-4)*198,669,188,72};
    if (id>=30) {
        const float unit=(span+6)/choices(setup,editing);
        return {west+(id-30)*unit,551,unit-6,52};
    }
    constexpr float x[]{44,240,429,592,695,790};
    const int j=(id-8)%5;
    return {west+x[j],281+59.f*((id-8)/5),x[j+1]-x[j]-8,50};
}
void Front::lobbySelect(int id,int value) {
    using namespace basin;
    if (!enabled(setup,id)) return;
    if (id==backId) { back(); return; }
    if (id==0) {
        if (!overview) tell("MAP MISSING OR INVALID");
        else if (const auto* reason=setup.problem()) tell(reason);
        else start(setup);
        return;
    }
    if (id<=3) { previewMap(id-1); return; }
    if (id==4) { setup.funds=setup.funds==credits[0]?credits[1]:setup.funds==credits[1]?credits[2]:credits[0]; return; }
    if (id==5) { setup.fog=3-setup.fog; return; }
    if (id==6) { setup.growth=(setup.growth+1)%3; return; }
    if (id==7) {
        setup.level=(setup.level+1)%3;
        for (auto& p:setup.seats) p.skill=-1;
        return;
    }
    editing=id;
    if (value<0) return;
    auto& p=setup.seats[(id-8)/5];
    switch ((id-8)%5) {
        case 0: {
            const int player=setup.seatFor(0);
            if (value==human && player>=0 && p.role!=human) setup.seats[player].role=computer;
            if (p.role==human && value!=human) {
                for (int i=0;i<setup.capacity();++i) if (&p!=&setup.seats[i]) {
                    setup.seats[i].role=human;
                    break;
                }
            }
            p.role=value;
            break;
        }
        case 1:p.skill=value; break;
        case 2:
            for (auto& other:setup.seats) if (other.color==value) { std::swap(other.color,p.color); return; }
            p.color=value; break;
        case 3:p.team=value; break;
        case 4:
            for (auto& other:setup.seats) if (other.spawn==value) { std::swap(other.spawn,p.spawn); return; }
            break;
    }
}
void Front::lobbyEvent(const SDL_Event& e) {
    if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        const auto k=e.key.key;
        if (k==SDLK_ESCAPE) { back(); return; }
        if (k==SDLK_UP || k==SDLK_DOWN || k==SDLK_TAB) {
            do { focus=(focus+(k==SDLK_UP?28:1))%29; } while (!enabled(setup,focus));
            if (focus>=8 && focus<backId) editing=focus;
            hover=-1;
        } else if (k==SDLK_RETURN || k==SDLK_LEFT || k==SDLK_RIGHT) {
            if (focus>=8 && focus<backId) {
                const int n=choices(setup,focus);
                lobbySelect(focus,(current(setup,focus)+n+(k==SDLK_LEFT?-1:1))%n);
            } else if (focus>=1 && focus<=3 && k!=SDLK_RETURN) {
                focus=1+(setup.map+(k==SDLK_LEFT?2:1))%3; lobbySelect(focus);
            } else lobbySelect(focus);
        }
        return;
    }
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT;
    if (!down && e.type!=SDL_EVENT_MOUSE_MOTION) return;
    const float x=(down?e.button.x:e.motion.x)-std::floor((screen.w-1440)/2);
    const float y=(down?e.button.y:e.motion.y)-std::floor((screen.h-900)/2);
    hover=-1;
    for (int j=0;j<setup.capacity();++j) if (inside(marker(setup.map,j),x,y)) {
        hover=40+j;
        if (down) {
            const int selected=(editing-8)/5;
            focus=12+5*(setup.seats[selected].role==basin::closed?setup.seatFor(0):selected);
            lobbySelect(focus,j);
        }
        return;
    }
    for (int i=0;i<30+choices(setup,editing);++i) {
        if (i==29 || (i<backId && !enabled(setup,i)) || !inside(lobbyRect(i),x,y)) continue;
        hover=i;
        if (down) {
            if (i>=30) lobbySelect(editing,i-30);
            else { focus=i; lobbySelect(i); }
        }
        return;
    }
}
void Front::lobbyDraw(SDL_Renderer* r) const {
    using namespace basin;
    Canvas c(r,screen.density);
    c.move(std::floor((screen.w-1440)/2),std::floor((screen.h-900)/2));
    c.box(0,0,1440,900,ink);
    for (int i=0;i<32;++i) c.line(760.f+i*24,0,602.f+i*24,112,0x12262e);
    c.box(west,42,7,57,honey);
    c.label(82,40,"SKIRMISH",paper,5);
    c.label(83,90,"SINGLE PLAYER    /    BATTLE SETUP",mint);
    c.label(1072,61,"64 X 64",paper,2);
    c.box(1210,48,170,44,edge);
    center(c,{1210,48,170,44},"RICH ORE",honey);
    c.box(west,117,1324,2,edge);
    const auto labels=menu();
    auto fieldBox=[&](int id,bool active=false) {
        auto b=lobbyRect(id);
        c.box(b.x,b.y,b.w,b.h,hover==id?0x31535a:active?0x214349:slate);
        if (focus==id || active || hover==id)
            c.box(b.x,b.y+b.h-3,b.w,3,focus==id?honey:mint);
        return b;
    };
    for (int i=0;i<fields;++i) {
        const bool on=setup.map==i;
        const auto b=fieldBox(i+1,on);
        c.label(b.x+15,b.y+15,fieldNames[i],on?mint:paper,2);
        c.label(b.x+15,b.y+47,std::string(i?"4P    /    ":"2P    /    ")+terrain[i],muted);
        if (on) c.box(b.x+225,b.y+46,11,11,mint);
    }
    for (int i=0;i<5;++i) c.label(lobbyRect(8+i).x+8,252,headers[i],muted);
    const int slotIndex=(editing-8)/5;
    for (int j=0;j<4;++j) {
        const auto& p=setup.seats[j];
        const float y=lobbyRect(8+j*5).y;
        const bool available=j<setup.capacity();
        c.label(west+5,y+17,to_string(j+1),!available?dim:j==slotIndex?mint:paper,2);
        if (!available) {
            c.box(west+44,y,738,50,0x102127);
            for (int t=0;t<44;++t) c.line(108.f+t*16,y+32,120.f+t*16,y+17,0x19333a);
            continue;
        }
        for (int k=0;k<5;++k) {
            const int id=8+j*5+k;
            const auto b=fieldBox(id,editing==id);
            if (!enabled(setup,id)) { center(c,b,"-",dim); continue; }
            const bool paint=k==2;
            if (paint) c.box(b.x+12,b.y+14,22,22,palette[p.color]);
            c.label(b.x+(paint?43:14),b.y+17,labels[id],!k && p.role==human?mint:paper,2);
        }
    }
    c.label(west,526,"SLOT "+to_string(slotIndex+1)+"   /   "+headers[(editing-8)%5],mint);
    const int n=choices(setup,editing),selected=current(setup,editing);
    const char* roles[]{"PLAYER","COMPUTER","CLOSED"};
    for (int i=0;i<n;++i) {
        const auto b=fieldBox(30+i,i==selected);
        if ((editing-8)%5==2) {
            c.box(b.x+6,b.y+6,b.w-12,20,palette[i]);
            center(c,{b.x,b.y+26,b.w,23},colorNames[i],paper,1);
        } else {
            const std::string label=(editing-8)%5==0?roles[i]:(editing-8)%5==1?levelNames[i]:
                (editing-8)%5==3?(i?"TEAM "+to_string(i):"SOLO"):"START "+to_string(i+1);
            center(c,b,label,i==selected?mint:paper);
        }
    }
    c.label(west,635,"MATCH RULES",muted);
    const char* rules[]{"START CREDITS","FOG OF WAR","ORE REGROWTH","ALL COMPUTERS"};
    bool mixed=false;
    for (int j=0;j<setup.capacity();++j) {
        const auto& p=setup.seats[j];
        if (p.role==computer && p.skill>=0 && p.skill!=setup.level) mixed=true;
    }
    for (int i=0;i<4;++i) {
        const auto b=fieldBox(4+i);
        c.label(b.x+15,b.y+13,rules[i],muted);
        c.label(b.x+15,b.y+36,i==3 && mixed?"CUSTOM":labels[4+i],paper,2);
        c.label(b.x+b.w-24,b.y+39,">",mint);
    }
    c.box(876,139,504,602,slate);
    c.label(previewX,164,fieldNames[setup.map],paper,2);
    c.label(1256,168,to_string(setup.players())+" / "+to_string(setup.capacity())+" IN",mint);
    c.box(previewX-2,previewY-2,452,452,edge);
    if (overview) {
        const auto& w=*overview;
        constexpr Color ground[]{0x48674d,0xa5c3cf,0xb97d4e};
        constexpr Color cliff[]{0x263e36,0x506b80,0x714533};
        for (int p=0;p<tiles;++p) {
            const char type=w.surface(p);
            const float x=previewX+step*col(p),y=previewY+step*row(p);
            const Color tint=type=='~'?0x195373:type=='#'?cliff[setup.map]:type=='+'?0xd7bc94:
                type=='='?0xffefd2:ground[setup.map];
            c.box(x,y,step+.6f,step+.6f,tint);
            if (w.vein[p]) c.box(x+1,y+1,5,5,0xffca52);
            if (type=='~' && (p*7+row(p))%5==0) c.box(x,y+3,5,1,0x3482a1);
            if (type=='#' && row(p)>0 && w.surface(p-width)!='#') c.box(x,y,7,2,0x91a098);
        }
        for (int j=0;j<setup.capacity();++j) {
            auto b=marker(setup.map,j);
            int seat=-1;
            for (int k=0;k<setup.capacity();++k) if (setup.seats[k].spawn==j && setup.seats[k].role!=closed) seat=k;
            if (hover==40+j || seat==slotIndex) c.box(b.x-4,b.y-4,44,44,paper);
            c.box(b.x,b.y,b.w,b.h,ink);
            if (seat>=0) c.box(b.x+2,b.y+2,32,32,palette[setup.seats[seat].color]);
            const bool bright=seat>=0 && (setup.seats[seat].color>=2 && setup.seats[seat].color!=5);
            center(c,b,to_string(j+1),bright?ink:paper);
        }
    } else center(c,{previewX,previewY,448,448},"MAP UNAVAILABLE",honey);
    c.box(previewX,678,10,10,0xffca52);
    c.label(923,679,"ORE",paper);
    c.box(979,678,10,10,0x3482a1);
    c.label(998,679,"WATER",paper);
    c.box(1074,678,10,10,0xd7bc94);
    c.label(1093,679,"ROAD",paper);
    c.label(previewX,708,"CLICK A NUMBER TO ASSIGN THE SELECTED SLOT",muted);
    center(c,fieldBox(backId),"BACK",paper);
    c.label(241,797,"ESC   BACK     TAB   NEXT     ENTER   SELECT",muted);
    const auto* problem=setup.problem();
    c.label(241,824,SDL_GetTicks()<until?note:problem?problem:"ONE CONSTRUCTION YARD PER PLAYER",problem?honey:mint);
    const auto go=lobbyRect(0);
    c.box(go.x,go.y,go.w,go.h,problem || !overview?edge:hover==0?paper:honey);
    center(c,go,"START BATTLE  >",problem || !overview?muted:ink,3);
    if (focus==0) c.box(go.x,go.y-5,go.w,3,paper);
}
}
