#include "depot_view.hpp"
#include <memory>
#include <stdexcept>

namespace wi::depot::ui {
namespace {
void verify(bool value,const char* error) {
    if (!value) throw std::runtime_error(error);
}
void press(View& v,SDL_Keycode key) {
    SDL_Event e{};
    e.type=SDL_EVENT_KEY_DOWN;
    e.key.key=key;
    v.event(e);
}
void click(View& v,Uint8 which,float mx,float my) {
    SDL_Event e{};
    e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button=which;
    e.button.x=mx;
    e.button.y=my;
    v.event(e);
}
void capture(SDL_Renderer* r,View& v,const char* path) {
    v.expires=0;
    const auto before=v.sim;
    const auto base=v.yard;
    draw(r,v);
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> frame(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
    verify(frame && frame->w>0 && frame->h>0 && SDL_SavePNG(frame.get(),path),"capture");
    verify(SDL_RenderPresent(r) && before==v.sim && base==v.yard,"presentation changed state");
}
}

void smoke(SDL_Renderer* r) {
    View v;
    auto pos=position(v.sim,1);
    click(v,SDL_BUTTON_LEFT,pos.x,pos.y);
    verify(v.selected==1,"pick vehicle");
    click(v,SDL_BUTTON_RIGHT,x(dock(0)),y(dock(0)));
    verify(v.message==feedback(Answer::empty),"empty order feedback");
    for (int t=0;t<1500 && v.sim.account().room();++t) v.sim.tick();
    verify(v.sim.account().balance==111 && v.sim.truck(1).cargo==5,"partial deposit");
    for (int t=0;t<300;++t) v.sim.tick();
    v.hover=-1;
    capture(r,v,"depot-full.png");
    press(v,SDLK_E);
    for (int t=0;t<3600 && !v.sim.done();++t) v.sim.tick();
    verify(v.sim.done() && v.sim.account().balance==140,"expand");
    press(v,SDLK_F2);
    verify(v.selected==2 && v.paused && !v.sim.clock(),"D02 reset");
    click(v,SDL_BUTTON_RIGHT,x(dock(1))+35,y(dock(1)));
    verify(v.sim.truck(2).plant==1 && !v.sim.clock(),"paused override");
    press(v,SDLK_SPACE);
    verify(!v.paused,"resume");
    for (int t=0;t<240;++t) v.sim.tick();
    v.hover=-1;
    capture(r,v,"depot-split.png");
    for (int t=0;t<2000 && !v.sim.done();++t) v.sim.tick();
    int far=0;
    for (const auto& receipt:v.sim.ledger()) if (receipt.plant) far+=receipt.amount;
    verify(v.sim.done() && far==8 && v.sim.account().balance==124,"D02 final");
    press(v,SDLK_F3);
    verify(v.base && !v.paused && v.yard.funds().balance==100,"base reset");
    press(v,SDLK_D);
    click(v,SDL_BUTTON_RIGHT,x({2,11}),y({2,11}));
    verify(!v.placing && v.yard.commands().empty(),"cancel click leaked");
    press(v,SDLK_B);
    press(v,SDLK_ESCAPE);
    verify(!v.placing && v.running,"placement escape");
    auto place=[&](SDL_Keycode key,Cell c) {
        press(v,key);
        click(v,SDL_BUTTON_LEFT,x(c),y(c));
    };
    place(SDLK_D,{2,11});
    place(SDLK_W,{3,12});
    verify(v.placing && v.yard.funds().reserved==16,"overlap billed");
    click(v,SDL_BUTTON_LEFT,x({7,11}),y({7,11}));
    place(SDLK_B,{15,11});
    verify(!v.placing && v.yard.funds().reserved==60,"sites not reserved");
    for (int t=0;t<110;++t) v.update();
    capture(r,v,"yard-build.png");
    for (int t=110;t<240;++t) v.update();
    click(v,SDL_BUTTON_RIGHT,x({25,11}),y({25,11}));
    press(v,SDLK_G);
    SDL_Event train{};
    train.type=SDL_EVENT_KEY_DOWN;
    train.key.key=SDLK_T;
    train.key.mod=SDL_KMOD_SHIFT;
    v.event(train);
    verify(v.yard.queue().size()==5 && v.yard.rally()==Cell{25,11},"batch or rally");
    for (int t=0;t<180;++t) v.update();
    verify(v.yard.queue().front().ready() && !v.yard.produced(),"blocked exit");
    auto snapshot=v.yard.save();
    press(v,SDLK_G);
    for (int t=0;t<800;++t) v.update();
    verify(v.yard.complete() && v.yard.vehicles().front().at()==Cell{25,11},"parking");
    capture(r,v,"yard-rally.png");
    auto result=v.yard;
    verify(v.yard.restore(snapshot),"restore");
    press(v,SDLK_G);
    for (int t=0;t<800;++t) v.update();
    verify(result==v.yard,"resumed dispatch");
    press(v,SDLK_F1);
    press(v,SDLK_G);
    press(v,SDLK_P);
    press(v,SDLK_2);
    press(v,SDLK_S);
    verify(!v.sim.plant(0).online && v.sim.plant(0).gateClosed && v.sim.truck(1).job==Job::stopped,"controls");
    press(v,SDLK_A);
    press(v,SDLK_TAB);
    verify(v.speed==2 && v.sim.truck(1).job==Job::outbound,"resume truck");
}
}
