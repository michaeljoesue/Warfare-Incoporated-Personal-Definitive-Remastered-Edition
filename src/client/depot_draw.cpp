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
    const auto& d=v.sim;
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
    const auto& d=v.sim;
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
    const auto& d=v.sim;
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
}

void draw(SDL_Renderer* r,const View& v) {
    Canvas c(r);
    const auto& d=v.sim;
    const auto& a=d.account();
    c.color(ink);
    atlas::ui::require(SDL_RenderClear(r));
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
    c.label(36,848,"F1 SHARED    F2 D02    SPACE PAUSE    TAB SPEED    R RESET    ESC EXIT",fog,2);
}
}
