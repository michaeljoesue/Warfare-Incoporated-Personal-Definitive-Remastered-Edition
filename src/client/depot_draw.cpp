#include "depot_view.hpp"
#include "atlas_view.hpp"

namespace wi::depot::ui {
namespace {
using atlas::ui::Color;
using atlas::ui::Canvas;
using atlas::ui::ink;
using atlas::ui::paper;
using atlas::ui::teal;
using atlas::ui::amber;
using atlas::ui::fog;
using atlas::ui::red;
using atlas::ui::panel;
using atlas::ui::rule;
using atlas::ui::green;
using std::to_string;
constexpr Color tags[]{0xffbc5b,0x6be3d3,0xb1b4ff};
const char* status(const Hauler& a) {
    constexpr const char* labels[]{"TO PIT","MINING","RETURN","QUEUED","DOCKING","UNLOAD",
                                    "EXIT","HOME","PARKED","STOPPED"};
    constexpr const char* waits[]{"","IN LINE","FULL","GATE","NO PLANT","YIELD"};
    return a.waiting==Wait::none?labels[int(a.job)]:waits[int(a.waiting)];
}
void field(Canvas& c,const Depot& d) {
    static const auto land=site();
    c.box(left-2,top-2,1024,548,rule);
    for (int j=0;j<16;++j) for (int i=0;i<30;++i) {
        const float u=left+i*tile,v=top+j*tile;
        const int n=(i*71+j*43+i*j*5)%83;
        if (!land.open(i,j)) {
            c.box(u,v,34,34,0x212c30);
            c.box(u+1,v,31,29,0x674e40);
            c.box(u+2,v+1,28,21,0x876950);
            c.box(u+4,v+2,16,3,0xb19670);
            c.line(u+21,v+21,u+30,v+14,0x524336);
            continue;
        }
        const bool lane=(j==3 || j==7 || j==11) && i>=3 && i<15;
        c.box(u,v,34,34,lane?0x37494b:n%4?0x293f41:0x2c4244);
        if (lane) {
            for (float off:{6.f,26.f}) c.box(u,v+off,34,2,0x304245);
            c.box(u+14,v+16,6,1,0x658082);
        }
        c.box(u+3+n%26,v+1+n%31,3,2,0x49605a);
        c.box(u+5+n%23,v+5+n%21,2,2,0x1c3335);
        if (!(j%4) && !(i%4)) { c.box(u,v,4,1,0x607574); c.box(u,v,1,4,0x607574); }
    }
    for (int i=0;i<d.size();++i) {
        const auto p=pit(i);
        const float u=x(p),v=y(p);
        const int ore=d.truck(i).ore;
        c.box(u-63,v-27,39,54,0x223439);
        for (int k=0;k<ore;++k) {
            float a=u-58+(k%4)*8.f,b=v+16-(k/4)*9.f;
            c.box(a,b,6,7,0xb96234);
            c.box(a,b,5,3,0xffcf7e);
            c.box(a+1,b+3,2,3,amber);
        }
        c.mark(u,v,15,tags[i]);
        c.label(u-62,v+36,"PIT 0"+to_string(i+1)+"   "+to_string(ore),ore?paper:fog);
    }
    if (d.plantCount()==1) {
        c.box(918,521,58,76,ink);
        for (int i=0;i<3;++i) {
            c.box(923,526+i*23.f,48,19,0x638087);
            c.box(927,529+i*23.f,40,4,fog);
        }
        c.label(921,604,"STORAGE",fog);
    }
}
void station(Canvas& c,const View& v,int p) {
    const auto& d=v.base?v.yard.depot():v.sim;
    const auto& s=d.plant(p);
    const auto pad=dock(p);
    const float u=x(pad),b=y(pad);
    const Color lamp=!s.online?red:s.owner>=0?amber:teal;
    for (int i=0;i<d.size();++i) {
        const auto a=berth(p,i);
        c.mark(x(a),y(a),14,d.truck(i).plant==p?tags[i]:0x526d6b);
    }
    c.box(u-16,b-16,101,67,0x182b31);
    c.box(u-13,b-13,29,29,0x465a5b);
    for (int i=0;i<5;++i) c.line(u-14+i*6,b+15,u-11+i*6,b+11,amber);
    c.mark(u,b,14,lamp);
    c.box(u+17,b-49,66,95,0x334750);
    c.box(u+21,b-45,58,84,0x7e9599);
    c.box(u+25,b-40,50,42,0x415760);
    c.box(u+27,b-38,46,2,0xb4cdd1);
    for (int i=0;i<5;++i) c.box(u+30,b-32+6.f*i,40,3,0x192e36);
    c.box(u+25,b+9,50,25,0x253b46);
    c.box(u+29,b+12,13,19,lamp);
    c.label(u+49,b+14,p?"B":"A",paper,2);
    c.box(u+62,b-60,11,24,ink);
    c.box(u+64,b-57,7,20,0xb96948);
    c.box(u+64,b-52,7,4,paper);
    c.box(u-17,b-73,76,16,ink);
    c.label(u-13,b-69,!s.online?"OFFLINE":s.owner<0?"READY":"DOCK 0"+to_string(s.owner+1),lamp);
    c.box(u-14,b+26,28,14,s.gateClosed?red:0x2a6259);
    c.label(u-12,b+29,s.gateClosed?" X ":"OUT",paper);
    if (v.hover==p)
        c.mark(u+34,b,53,d.preview(v.selected,Command::deliver,p)==Answer::accepted?teal:red);
}
void vehicle(Canvas& c,const View& v,int i) {
    const auto& d=v.base?v.yard.depot():v.sim;
    const auto& a=d.truck(i);
    const auto [u,b]=position(d,i);
    const auto tag=tags[i];
    const float dir=a.next.x<a.at.x || (a.next.x==a.at.x && (a.job==Job::home || a.job==Job::outbound))?-1.f:1.f;
    if (v.selected==i) {
        auto goal=d.target(i);
        if (goal!=a.at) {
            const auto gu=x(goal),gb=y(goal);
            for (int j=1;j<28;++j) c.box(u+(gu-u)*j/28,b+(gb-b)*j/28,2,2,tag);
            c.mark(gu,gb,11,tag);
        }
        c.mark(u,b,18,paper);
    }
    c.box(u-14,b-8,31,20,0x192c31);
    for (int e:{-1,1}) for (int f:{-1,1}) c.box(u+8*e-4,b+9*f-3,8,6,0x0a161e);
    c.box(u-14,b-8,28,16,tag);
    c.box(u+9*dir-3,b-6,6,12,0x2a424d);
    c.box(u+10*dir-1,b-4,2,8,0xbad8da);
    const float tray=u-4*dir-8;
    c.box(tray,b-6,16,12,0x24373a);
    for (int n=0;n<a.cargo;++n) c.box(tray+1+4*(n%4),b-5+5*(n/4),3,4,amber);
    c.box(u-9,b-30,18,13,ink);
    c.label(u-8,b-28,"0"+to_string(i+1),tag);
}

void sidebar(Canvas& c,const View& v) {
    const auto& d=v.base?v.yard.depot():v.sim;
    c.box(1080,110,324,576,panel);
    c.label(1098,126,"DISPATCH    /    "+to_string(d.size())+" HAULERS",fog);
    for (int i=0;i<d.size();++i) {
        const auto& a=d.truck(i);
        const float b=153+82.f*i;
        c.box(1080,b,324,78,i==v.selected?0x27424a:0x18333c);
        c.box(1080,b,4,78,i==v.selected?tags[i]:rule);
        c.label(1098,b+13,"0"+to_string(i+1),tags[i],2);
        c.label(1150,b+13,status(a),a.waiting!=Wait::none?amber:paper,2);
        if (a.plant>=0) c.label(1352,b+14,a.plant?"B":"A",teal,2);
        for (int j=0;j<8;++j) c.box(1098+14.f*j,b+47,11,9,j<a.cargo?tags[i]:rule);
        c.label(1226,b+48,to_string(a.cargo)+"/8   WAIT "+to_string(a.total),fog);
    }
    c.label(1098,418,"RECEIPTS   /   LAST 7",teal);
    c.label(1098,449,"TICK      TRUCK   BAY   IN    BANK",fog);
    const auto& book=d.ledger();
    if (book.empty()) c.label(1098,490,"AWAITING DELIVERY",fog);
    int row=0;
    for (auto k=book.size()>7?book.size()-7:0;k<book.size();++k) {
        const auto& a=book[k];
        float b=476+row++*28.f;
        c.label(1098,b,to_string(a.tick),paper);
        c.label(1178,b,"0"+to_string(a.truck+1),tags[a.truck]);
        c.label(1242,b,a.plant?"B":"A",paper);
        c.label(1290,b,"+"+to_string(a.amount),green);
        c.label(1338,b,to_string(a.balance),paper);
    }
}
void drawYard(Canvas& c,const View& v) {
    const auto& yrd=v.yard;
    const auto& d=yrd.depot();
    const auto& bank=yrd.funds();
    const auto& q=yrd.queue();
    const auto num=[](auto n) { return std::to_string(n); };
    c.box(0,0,width,90,panel);
    c.box(36,20,6,48,amber);
    c.label(56,20,"FOUNDRY",paper,3);
    c.label(57,56,"T04    /    INDUSTRIAL DISTRICT",fog);
    auto meter=[&](float u,const char* title,std::string value,Color tone) {
        c.label(u,21,title,fog);
        c.label(u,45,value,tone,2);
    };
    meter(354,"BANK / CAPACITY",num(bank.balance)+" / "+num(bank.capacity),paper);
    meter(563,"AVAILABLE",num(bank.available()),green);
    meter(720,"HELD / PAID",num(bank.reserved)+" / "+num(bank.refundable),amber);
    meter(896,"POWER / NEED",num(yrd.supply())+" / "+num(yrd.demand()),yrd.powered()?teal:red);
    meter(1070,"DEPLOYED",num(yrd.produced()),paper);
    meter(1210,"CLOCK",v.paused?"PAUSED":num(d.clock()/60)+"s  "+num(v.speed)+"X",v.paused?amber:teal);
    c.label(left,110,"F3   /   IRON BASIN",paper,2);
    for (int i=0;i<2;++i) {
        const auto& a=d.truck(i);
        c.label(436+214.f*i,114,"0"+num(i+1)+"  "+status(a)+"  "+num(a.cargo)+"/8",tags[i]);
    }
    c.label(867,114,"ORE SALES   +"+num(192-d.truck(0).ore-d.truck(1).ore-d.truck(0).cargo-d.truck(1).cargo),green);
    field(c,d);
    station(c,v,0);
    for (int i=0;i<d.size();++i) vehicle(c,v,i);

    auto grid=[&](int ox,int oy,int w,int h,Color shade) {
        for (int i=ox;i<ox+w;++i) for (int j=oy;j<oy+h;++j)
            c.box(x({i,j})-17,y({i,j})-17,33,33,shade);
    };
    c.box(left,top+11*tile,20*tile,5*tile,0x172933);
    c.box(left+20*tile,top+6*tile,10*tile,10*tile,0x142735);
    grid(1,11,13,4,0x304549);
    grid(15,11,3,4,0x57483c);
    grid(21,7,9,9,0x23465a);
    c.label(left+18,top+15*tile+10,"UTILITIES   /   D  GENERATOR      W  SILO",fog);
    c.label(left+15*tile,top+15*tile+10,"B  FACTORY",amber);
    c.label(left+21*tile,top+6*tile+12,"RALLY FIELD   /   RIGHT CLICK",0x9ecfee);
    const auto door=yrd.door();
    c.box(x(door)-17,y(door)-13,96,26,0x49575a);
    for (int i=0;i<6;++i) c.box(x(door)-13+16.f*i,y(door)-1,8,2,amber);
    if (yrd.gateClosed()) {
        for (int i=-2;i<=2;++i) c.box(x(door)-4,y(door)+i*7.f,9,7,i%2?paper:red);
        c.label(x(door)-12,y(door)-29,"STOP",red);
    }
    auto footprint=[&](Cell cell,Product k,Color color) {
        const float u=x(cell)-16,b=y(cell)-16,w=spec(k).width*tile-2;
        c.box(u,b,w,2,color); c.box(u,b+64,w,2,color);
        c.box(u,b,2,66,color); c.box(u+w-2,b,2,66,color);
    };
    for (const auto& t:yrd.buildings()) {
        const float u=x(t.cell)-16,b=y(t.cell)-16,w=spec(t.kind).width*tile-2;
        Color tone=t.kind==Product::silo?teal:t.kind==Product::factory?amber:green;
        c.box(u,b,w,66,ink);
        footprint(t.cell,t.kind,tone);
        if (!t.ready()) {
            for (float z=7;z<w-5;z+=10) c.box(u+z,b+7,2,34,rule);
            c.box(u+6,b+51,(w-12)*t.progress/spec(t.kind).ticks,7,tone);
            c.label(u+8,b+24,num(t.progress*100/spec(t.kind).ticks)+"%",paper);
        } else {
            c.box(u+5,b+5,w-10,38,0x425860);
            if (t.kind==Product::silo) {
                for (int j=0;j<3;++j) {
                    c.box(u+8+17.f*j,b+9,15,29,0x779698);
                    c.box(u+8+17.f*j,b+9,15,4,paper);
                    c.box(u+8+17.f*j,b+27,15,4,teal);
                }
            } else if (t.kind==Product::factory) {
                for (int j=0;j<5;++j) c.box(u+9+11.f*j,b+10,8,28,0x9b7955);
                c.box(u+65,b+10,23,30,ink);
                c.box(u+69,b+13,15,5,yrd.powered()?green:red);
            } else {
                for (int j=0;j<5;++j) c.box(u+10,b+10+6.f*j,46,3,0x1c3134);
                c.line(u+38,b+6,u+23,b+25,green);
                c.line(u+23,b+25,u+39,b+20,green);
                c.line(u+39,b+20,u+27,b+42,green);
            }
            c.label(u+7,b+49,t.kind==Product::silo?"SILO":t.kind==Product::factory?"FACTORY":"POWER",tone);
        }
    }
    if (v.placing) {
        const bool factory=*v.placing==Product::factory;
        const float u=left+(factory?15:1)*tile;
        const float w=(factory?3:13)*tile;
        for (int j=0;j<2;++j) {
            c.box(u,top+(11+4*j)*tile,w,2,amber);
            c.box(u+w*j,top+11*tile,2,4*tile,amber);
        }
        if (v.cursor.x>=0 && v.cursor.x+spec(*v.placing).width<=30 && v.cursor.y>=0 && v.cursor.y<=14)
            footprint(v.cursor,*v.placing,yrd.preview({Act::place,*v.placing,v.cursor})==Result::ok?green:red);
    }
    if (yrd.count(Product::factory)) {
        const auto f=yrd.rally();
        c.mark(x(f),y(f),15,teal);
        c.line(x(f),y(f),x(f),y(f)-17,paper);
        c.box(x(f)+1,y(f)-17,13,8,teal);
    }
    for (const auto& a:yrd.vehicles()) {
        const auto start=a.at();
        const auto end=a.parked()?start:a.path[a.elapsed/a.interval()+1];
        const float k=float(a.elapsed%a.interval())/a.interval();
        const float u=x(start)+(x(end)-x(start))*k,b=y(start)+(y(end)-y(start))*k;
        const bool tank=a.kind==Product::tank;
        const auto tone=tank?amber:teal;
        const float r=tank?11.f:8.f;
        c.box(u-r-1,b-r-1,2*r+2,2*r+3,ink);
        c.box(u-r,b-r,r*2,2*r,tone);
        c.box(u-r+3,b-r+3,r*2-6,2*r-6,0x23393f);
        c.box(u-3,b-3,6,6,tone);
        if (tank) c.box(u,b-1,15,3,paper);
    }
    c.box(1080,110,324,576,panel);
    c.label(1096,126,"ASSEMBLY   /   "+num(q.size())+" OF 50",fog);
    c.label(1096,155,q.empty()?"IDLE":q.front().kind==Product::scout?"SCOUT":"TANK",paper,2);
    c.label(1280,159,yrd.repeating()?"LOOP ON":"LOOP OFF",yrd.repeating()?green:fog);
    c.box(1096,190,290,8,rule);
    if (!q.empty()) c.box(1096,190,290.f*q.front().progress/spec(q.front().kind).ticks,8,amber);
    c.label(1096,218,!yrd.gridOn()?"BLACKOUT  /  P TO RECONNECT":!yrd.powered()?"LOW POWER  /  BUILD GENERATOR":
            yrd.gateClosed()?"EXIT BLOCKED  /  G TO CLEAR":!q.empty() && q.front().ready()?"WAITING FOR FREE SPACE":
            yrd.repeating() && q.empty()?"WAITING FOR CREDITS":"SHIFT + ORDER   /   5 UNITS",amber);
    for (int j=0;j<int(q.size());++j)
        c.box(1096+5.7f*j,246,4,10,q[j].kind==Product::scout?teal:amber);
    for (int i=0;i<7;++i) {
        const float b=buttonTop+i*buttonStep;
        bool active=v.placing && ((i==0 && *v.placing==Product::generator) ||
            (i==1 && *v.placing==Product::silo) || (i==2 && *v.placing==Product::factory));
        c.box(1090,b,304,47,active?0x355d5d:0x203b43);
        c.label(1102,b+15,buttons[i],i>=5?fog:active?green:paper,2);
    }
    c.label(1097,656,"V LOOP   L LEDGER   F6 SAVE  F9 LOAD",fog);
    if (v.showLog) {
        constexpr const char* names[]{"HOLD","CHARGE","REFUND","RELEASE","CREDIT","COMMIT"};
        const auto& rows=yrd.log();
        c.box(45,150,616,324,ink);
        c.box(45,150,616,3,teal);
        c.label(65,168,"CASH JOURNAL    /    L TO CLOSE",paper,2);
        c.label(65,207,"TICK        ITEM          ID      CHANGE      BANK      HELD      PAID",fog);
        int row=0;
        for (auto i=rows.size()>10?rows.size()-10:0;i<rows.size();++i) {
            const auto& line=rows[i];
            const float b=232+23.f*row++;
            c.label(65,b,num(line.tick),fog);
            c.label(161,b,names[int(line.type)],paper);
            c.label(273,b,num(line.source),fog);
            const int delta=line.type==Line::charge?-line.amount:
                line.type==Line::refund || line.type==Line::income?line.amount:0;
            c.label(337,b,delta>0?"+"+num(delta):num(delta),delta<0?red:delta?green:fog);
            c.label(433,b,num(line.balance),paper);
            c.label(513,b,num(line.reserved),amber);
            c.label(593,b,num(line.refundable),teal);
        }
    }
    std::string hint="D + click lower plots to build a generator. Add W silo and B factory.";
    if (yrd.count(Product::factory)) hint="Right-click blue field for rally. Shift + T builds five scouts.";
    if (yrd.complete()) hint="Objective complete. The yard remains open for more orders.";
    if (!yrd.powered()) hint=yrd.gridOn()?"Demand exceeds supply. Build a generator with D.":"Blackout. Press P to restore power.";
    if (yrd.gateClosed()) hint="Production exit blocked. G reopens it. X cancels the first order.";
    if (yrd.gridOn() && d.plant(0).gateClosed) hint="Processor exit blocked. H reopens it.";
    if (v.placing) hint=*v.placing==Product::factory?"Click the left edge of the amber pad. Right-click cancels.":
        "Click a green 2 x 2 outline in the utility area. Right-click cancels.";
    if (SDL_GetTicks()<v.expires) hint=v.message;
    c.box(36,714,1368,55,panel);
    c.label(54,733,hint,teal,2);
    c.label(36,795,"F1 SHARED   F2 DUAL   F3 BASE    G EXIT   H DOCK   P GRID   S STOP   A AUTO",paper,2);
    c.label(36,849,"SPACE PAUSE    TAB SPEED    R RESET    ESC EXIT       GOAL  3 BUILDINGS + 5 UNITS",fog,2);
}
}

void draw(SDL_Renderer* r,const View& v) {
    Canvas c(r);
    const auto& d=v.base?v.yard.depot():v.sim;
    const auto& a=d.account();
    c.color(ink);
    atlas::ui::require(SDL_RenderClear(r));
    if (v.base) { drawYard(c,v); return; }
    c.box(0,0,width,89,panel);
    c.box(36,21,6,49,amber);
    c.label(57,21,"ORE RUN",paper,3);
    c.label(58,57,"T04.1    /    FIELD OPERATIONS",fog);
    auto meter=[&](int u,const char* title,const std::string& value,Color color) {
        c.label(float(u),22,title,fog);
        c.label(float(u),45,value,color,2);
    };
    meter(364,"CREDITS / LIMIT",to_string(a.balance)+" / "+to_string(a.capacity),a.room()?paper:amber);
    meter(602,"DELIVERED","+"+to_string(a.balance-openingBalance),green);
    meter(792,"TICK",to_string(d.clock()),paper);
    meter(996,"SPEED",to_string(v.speed)+"X",fog);
    const bool full=!a.room() && a.balance<openingBalance+(d.size()==2?40:24);
    meter(1154,"STATUS",d.done()?"COMPLETE":v.paused?"PAUSED":full?"STORAGE FULL":"RUNNING",full?amber:teal);
    c.label(left,111,v.mode==Trial::shared?"F1   /   SHARED DOCK":"F2   /   D02   TWO PROCESSORS",paper,2);
    c.label(736,116,"[  ]  WAITING BAY      X  CLOSED EXIT",fog);
    field(c,d);
    for (int p=0;p<d.plantCount();++p) station(c,v,p);
    for (int i=0;i<d.size();++i) vehicle(c,v,i);
    sidebar(c,v);
    std::string hint="Select a truck and right-click a plant to deliver its cargo.";
    if (d.done()) hint="All ore credited. Press R to repeat or F1 / F2 to switch trial.";
    else if (full) hint="Storage full. Press E to add 32 slots and resume delivery.";
    else if (!d.plant(0).online) hint="Plant A offline. Press P to restore service.";
    else if (d.plant(0).gateClosed) hint="Exit A closed. Press G to clear the gate.";
    else if (v.paused) hint=v.mode==Trial::d02?"SPACE for auto, or right-click B with truck 03 selected, then SPACE.":"Press SPACE to resume.";
    if (v.hover>=0) {
        auto answer=d.preview(v.selected,Command::deliver,v.hover);
        hint=answer==Answer::accepted?"Right-click to deliver to plant "+std::string(v.hover?"B":"A"):feedback(answer);
    }
    if (SDL_GetTicks()<v.expires) hint=v.message;
    c.box(36,714,1368,55,panel);
    c.label(54,733,hint,full?amber:teal,2);
    c.label(36,796,"1-3 SELECT    S STOP    A AUTO    E EXPAND    G GATE A    P PLANT A",paper,2);
    c.label(36,848,"F1 SHARED    F2 D02    F3 BASE    SPACE PAUSE    TAB SPEED    R RESET    ESC EXIT",fog,2);
}
}
