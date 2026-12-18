#include "front.hpp"
#include <algorithm>
#include <tuple>

namespace wi::ui {
void Front::tell(std::string s) { note=std::move(s); until=SDL_GetTicks()+2100; }
void Front::visit(Page dest) {
    stack.emplace_back(page,focus);
    page=dest; focus=0; until=0;
}
void Front::back() {
    if (stack.empty()) return;
    std::tie(page,focus)=stack.back();
    stack.pop_back();
    until=0;
}
void Front::play(bool saved) {
    auto next=std::make_unique<basin::ui::View>(folder);
    next->reset(1);
    if (saved && !next->restore(false)) { tell("NO SAVED GAME"); return; }
    next->speed=prefs.speed;
    field=std::move(next);
    visit(Page::sandbox);
}
void Front::choose(int i) {
    const auto rows=menu();
    if (i<0 || i>=int(rows.size())) return;
    focus=i;
    if (rows[i]=="BACK") { back(); return; }
    if (page==Page::quit) running=false;
    else if (page!=Page::home) settings(i);
    else if (i<2) play(i==1);
    else visit(i==2?Page::options:Page::quit);
}
bool Front::consumeTime(Uint64& debt) {
    if (!rate()) return false;
    // The accumulator counts elapsed nanoseconds times 60. Five pulses
    // span one 60 Hz tick and 24 span one 80 ms sandbox update. Consume
    // fractional ticks too, so interpolation never runs past a step and
    // then snaps forward on the following frame.
    constexpr Uint64 pulseCost=200000000;
    const int n=int(std::min<Uint64>(5,debt/pulseCost));
    if (!n) return false;
    tick(n);
    debt-=n*pulseCost;
    return true;
}
void Front::event(const SDL_Event& e) {
    if (e.type==SDL_EVENT_QUIT) { running=false; return; }
    if (page==Page::sandbox) {
        if (e.type==SDL_EVENT_RENDER_DEVICE_RESET) {
            field->art=basin::ui::Art{};
            if (field->playback) field->playback->art=basin::ui::Art{};
        }
        SDL_Event input=e;
        if (e.type==SDL_EVENT_KEY_DOWN) {
            for (int i=0;i<bindCount;++i) if (prefs.key[i]==e.key.key) {
                input.key.key=defaults[i]; break;
            }
        }
        field->event(input);
        if (field->exitRequested) { field.reset(); back(); }
        return;
    }
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) {
        rebind=-1;
        if (page==Page::confirm) cancelPreview();
        return;
    }
    const bool key=e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat;
    if (rebind>=0) {
        if (key) bind(e.key.key);
        return;
    }
    const int n=int(menu().size());
    if (key) {
        const auto k=e.key.key;
        if (k==SDLK_ESCAPE) {
            if (page==Page::confirm) cancelPreview();
            else if (page==Page::home) visit(Page::quit);
            else back();
        }
        if (k==SDLK_UP) focus=(focus+n-1)%n;
        if (k==SDLK_DOWN) focus=(focus+1)%n;
        if (k==SDLK_RETURN) choose(focus);
        return;
    }
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (!down && e.type!=SDL_EVENT_MOUSE_MOTION) return;
    const float x=down?e.button.x:e.motion.x,y=down?e.button.y:e.motion.y;
    if (x<mx || x>=mx+mw) return;
    for (int i=0;i<n;++i) if (y>=my+i*pitch && y<my+i*pitch+mh) {
        focus=i;
        if (down && e.button.button==SDL_BUTTON_LEFT && e.button.clicks<=1) choose(i);
        break;
    }
}
}
