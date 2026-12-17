#include "atlas_view.hpp"
#include <cstdio>
#include <iostream>
#include <vector>
#include <sstream>

namespace wi::atlas::ui {
namespace {
void verify(bool flag,const std::string& reason) {
    if (!flag) throw std::runtime_error(reason);
}

void snap(Canvas& c,const View& v,const char* name) {
    verify(c.draw(v,1440,900)==int(v.fleet.units().size()),"offscreen");
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> pixels(
        SDL_RenderReadPixels(c.r,nullptr),SDL_DestroySurface);
    require(pixels && SDL_SavePNG(pixels.get(),name));
    require(SDL_RenderPresent(c.r));
}
using Times=std::vector<Uint64>;
struct Frame {
    int phase,active,visible,steps;
    Uint64 ns,sim,draw,present,cost,dispatch;
};
Uint64 pct(const Times& v,int p) {
    return v.empty()?0:v[(v.size()*p+99)/100-1]/1000;
}
void summarize(int n,int w,int rep,int p,const std::vector<Frame>& frames,const Times& steps) {
    Times intervals=steps,fs,orders;
    int over=0,minVisible=n,peak=0;
    for (auto& a:frames) if (p<0 || p==a.phase) {
        fs.push_back(a.ns);
        if (a.dispatch) orders.push_back(a.dispatch);
        minVisible=std::min(minVisible,a.visible);
        peak=std::max(peak,a.active);
        over+=a.ns>16666667;
    }
    std::sort(fs.begin(),fs.end());
    std::sort(intervals.begin(),intervals.end());
    std::sort(orders.begin(),orders.end());
    verify(!fs.empty() && minVisible==n,"empty sample or hidden units");
    if (p==1 || p==2) verify(peak==(p==1?n/2:n),"incomplete formation");
    if (p==3) verify(orders.size()>=12,"missing redirects");
    std::cout<<"FRAME TEST n="<<n<<" width="<<w<<" rep="<<rep<<" phase="<<p
             <<" frames="<<fs.size()<<" visible="<<minVisible<<" peak="<<peak
             <<" p50="<<pct(fs,50)<<" p95="<<pct(fs,95)<<" p99="<<pct(fs,99)
             <<" max="<<pct(fs,100)<<" over="<<over<<" steps="<<intervals.size()
             <<" sim95="<<pct(intervals,95)<<" simMax="<<pct(intervals,100)
             <<" orders="<<orders.size()<<" order95="<<pct(orders,95)<<std::endl;
}
Fleet parade(int n,int active) {
    Fleet f(Terrain(std::vector<std::string>(80,std::string(140,'.'))));
    for (int i=0;i<n;++i) {
        const int col=i/36,row=i%36;
        verify(f.add(4+col*2,4+row*2,Kind(i%4),i<n-active),"formation");
    }
    return f;
}

void measure(int n,int w,int h,int rep,std::ofstream& csv,std::ofstream& logic) {
    // Render directly into the full-size framebuffer. No compositor or
    // present wait. SDL still rasterizes the terrain, all units and HUD.
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> fb(
        SDL_CreateSurface(w,h,SDL_PIXELFORMAT_XRGB8888),SDL_DestroySurface);
    require(bool(fb));
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(fb.get()),SDL_DestroyRenderer);
    require(bool(renderer));
    Canvas canvas(renderer.get());
    View v;
    v.mode=n==100?2:n==500?3:4;
    v.seed=unsigned(rep);
    v.fleet=exercise(n,v.seed);
    const bool shortRun=w!=1920;
    std::vector<Frame> frames;
    Times steps[4],whole;
    frames.reserve(60000);
    const Uint64 second=1000000000ull;
    Uint64 lastEnd=0,epoch=SDL_GetTicksNS(),start=0,prior=epoch,acc=0,orderAt=0;
    int phase=-1,direction=1,offset=0;
    while (true) {
        const Uint64 now=SDL_GetTicksNS();
        if (!start && (shortRun?now-epoch>=second:now-epoch>=10*second)) {
            start=prior=now; acc=0;
        }
        if (start && (shortRun?frames.size()>=120:now-start>=60*second)) break;
        const int part=!start?-1:shortRun?3:int((now-start)/(15*second));
        const Uint64 dt=now-prior;
        prior=now;
        if (phase!=part) {
            phase=part; ++v.revision; direction=1; offset=0;
            v.fleet=phase==3?exercise(n,v.seed):parade(n,phase==1?n/2:n);
            orderAt=now;
        }
        bool ordered=false;
        if (phase==3 && now>=orderAt) {
            const auto& t=v.fleet.terrain();
            int goal=(v.fleet.metrics().changes%2)?6:t.height()-7;
            verify(v.fleet.order(t.width()-4,goal),"order");
            orderAt+=second; ordered=true;
        }
        acc+=dt*60;
        Uint64 sim=0;
        int count=0;
        while (acc>=second) {
            const auto before=SDL_GetTicksNS();
            if ((phase==1 || phase==2) && !v.fleet.travelling()) {
                if (offset>=72) direction=-1;
                if (offset<=0) direction=1;
                offset+=direction*2;
                verify(v.fleet.translate(direction*2,0),"translate");
            }
            v.fleet.tick(); ++count; acc-=second;
            const auto cost=SDL_GetTicksNS()-before;
            if (start) { steps[phase].push_back(cost); whole.push_back(cost); }
            sim+=cost;
        }
        const auto painting=SDL_GetTicksNS();
        int visible=canvas.draw(v,w,h);
        const auto presenting=SDL_GetTicksNS();
        require(SDL_RenderPresent(renderer.get()));
        const auto end=SDL_GetTicksNS();
        if (start) frames.push_back({phase,v.fleet.metrics().moving,visible,count,
            frames.empty()?end-now:end-lastEnd,sim,presenting-painting,end-presenting,end-now,ordered?end-now:0});
        lastEnd=end;
    }
    summarize(n,w,rep,-1,frames,whole);
    if (!shortRun) for (int p=0;p<4;++p) summarize(n,w,rep,p,frames,steps[p]);
    for (const auto& a:frames)
        csv<<w<<','<<rep<<','<<a.phase<<','<<a.visible<<','<<a.active<<','<<a.steps<<','<<a.ns<<','
           <<a.sim<<','<<a.draw<<','<<a.present<<','<<a.cost<<','<<a.dispatch<<'\n';
    for (int p=0;p<4;++p) for (auto ns:steps[p]) logic<<w<<','<<rep<<','<<p<<','<<ns<<'\n';
}
}

void loadTest(int n) {
    verify(n==100 || n==500 || n==1000,"expected 100 / 500 / 1000");
    std::ofstream csv("atlas-frames.csv"),logic("atlas-steps.csv");
    csv<<"width,rep,phase,visible,active,ticks,interval_ns,sim_ns,draw_ns,present_ns,total_ns,order_ns\n";
    logic<<"width,rep,phase,step_ns\n";
    for (int r=1;r<=3;++r) measure(n,1920,1080,r,csv,logic);
    measure(n,2560,1440,1,csv,logic);
    measure(n,3840,2160,1,csv,logic);
    csv.close(); logic.close();
    verify(bool(csv) && bool(logic),"timing output");
}

void smoke(Canvas& c) {
    View v;
    const auto key=[&](SDL_Keycode k) {
        SDL_Event e{}; e.type=SDL_EVENT_KEY_DOWN; e.key.key=k;
        v.event(e,Camera(v.fleet.terrain(),1440,900));
    };
    key(SDLK_F1); v.fleet.tick();
    verify(v.fleet.route().size()>2,"solo");
    snap(c,v,"atlas-route.png");
    key(SDLK_F5); v.fleet.tick();
    verify(v.fleet.holding(),"wall must hold");
    key(SDLK_G);
    for (int i=0;i<300;++i) v.fleet.tick();
    verify(!v.fleet.holding(),"gate");
    snap(c,v,"atlas-gate.png");
    key(SDLK_F6);
    for (int i=0;i<1200 && !v.fleet.done();++i) v.fleet.tick();
    verify(v.fleet.done() && v.fleet.metrics().yields,"yield");
    key(SDLK_F7);
    verify(v.mode==7 && v.fleet.units().size()==24,"import");
    for (int i=0;i<5000 && !v.fleet.done();++i) v.fleet.tick();
    verify(v.fleet.done(),"custom");
    std::istringstream ragged("1..\n.@");
    try { readMap(ragged); throw std::runtime_error("bad import"); }
    catch (const std::invalid_argument&) {}
    key(SDLK_F3); key(SDLK_TAB);
    verify(v.speed==2,"speed");
    for (int i=0;i<1801;++i) v.fleet.tick();
    snap(c,v,"atlas-500.png");
    key(SDLK_F4);
    auto cam=Camera(v.fleet.terrain(),1440,900);
    SDL_Event e{}; e.type=SDL_EVENT_MOUSE_BUTTON_DOWN; e.button.button=SDL_BUTTON_RIGHT;
    e.button.x=cam.x(32*150+16); e.button.y=cam.y(32*9+16);
    v.event(e,cam);
    verify(v.fleet.target()==centre(150,9),"rally mapping");
    for (int i=0;i<2017;++i) v.fleet.tick();
    snap(c,v,"atlas-1000.png");
    key(SDLK_SPACE); verify(v.paused,"pause");
    key(SDLK_N); verify(v.seed==2 && !v.paused,"new seed");
    for (int n:{100,500,1000}) for (int active:{n/2,n}) {
        auto f=parade(n,active);
        for (int x:{2,-2}) {
            verify(f.translate(x,0) && f.metrics().moving==active,"formation");
            for (int i=0;i<24;++i) f.tick();
        }
    }
    std::cout<<"ATLAS window passed: solo, mixed, gate, pullout, import, input, formations and 1000 visible"<<std::endl;
}
}
