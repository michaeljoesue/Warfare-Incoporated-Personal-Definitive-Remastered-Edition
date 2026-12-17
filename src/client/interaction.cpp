#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace wi::client {
void Scene::presentedNow() {
    if (squad) presented = std::move(pending);
}

void Scene::cancelPan() {
    velocity_ = {};
    focusTarget_.reset();
    cameraTime_.reset();
}

void Scene::cancelInput() {
    dragging = selecting = false;
    pressed_ = 0;
    arrows_.fill(false);
    cancelPan();
    lastGroup_.reset();
    presented = {};
    pending = {};
}

void Scene::focusOn(Point center) {
    cancelPan();
    auto dest = view;
    const double w = view.content.width/view.pixelsPerCell;
    const double h = view.content.height/view.pixelsPerCell;
    dest.origin = {center.x-w/2,center.y-h/2};
    dest = *viewport::constrain(dest);
    if (std::hypot((dest.origin.x-view.origin.x)/w,(dest.origin.y-view.origin.y)/h)>1.5)
        view = dest;
    else focusTarget_ = dest.origin;
}

void Scene::moveCamera(Nanoseconds now) {
    const double dt = cameraTime_ && now>*cameraTime_
        ? std::min(0.1,double(now-*cameraTime_)*1e-9) : 0;
    cameraTime_ = now;
    if (!valid || !focused || minimized || dragging || selecting || !dt) return;
    const double x = (cursor.x*view.dpi.x-left)/scale;
    const double y = (cursor.y*view.dpi.y-top)/scale;
    Point axis{double(arrows_[1])-arrows_[0],double(arrows_[3])-arrows_[2]};
    if (over(board)) {
        if (axis.x==0) axis.x = (x<8) ? -1 : (x>board.width-8 ? 1 : 0);
        if (axis.y==0) axis.y = (y<board.top+8) ? -1 : (y>board.top+board.height-8 ? 1 : 0);
    }
    const double mag = std::hypot(axis.x,axis.y);
    if (mag>0) focusTarget_.reset();
    if (focusTarget_) {
        const double blend = 1-std::exp(-dt/0.070);
        const auto target = *focusTarget_;
        auto& p = view.origin;
        p.x += (target.x-p.x)*blend;
        p.y += (target.y-p.y)*blend;
        if (std::hypot(target.x-p.x,target.y-p.y)*view.pixelsPerCell<0.25) {
            p = target;
            focusTarget_.reset();
        }
        return;
    }
    const double speed = 610*scale/std::max(1.0,mag);
    const double decay = std::exp(-dt/0.060);
    auto integrate = [&](double& v, double target) {
        const double old = v;
        v = target + (v-target)*decay;
        return target*dt + (old-target)*0.060*(1-decay);
    };
    const double dx = integrate(velocity_.x,axis.x*speed);
    const double dy = integrate(velocity_.y,axis.y*speed);
    const auto old = view.origin;
    pan(dx,dy);
    if (std::abs((view.origin.x-old.x)*view.pixelsPerCell-dx)>1e-6) velocity_.x=0;
    if (std::abs((view.origin.y-old.y)*view.pixelsPerCell-dy)>1e-6) velocity_.y=0;
}

// Consume squad events before the single-rover adapter. Clicks refer to the
// last presented frame even when a pending zoom has changed the live camera.
bool Scene::squadInput(const SDL_Event& e, Nanoseconds now, SDL_Keymod mods) {
    const bool shift = (mods & SDL_KMOD_SHIFT)!=0;
    if (e.type==SDL_EVENT_KEY_DOWN || e.type==SDL_EVENT_KEY_UP) {
        const bool down = e.type==SDL_EVENT_KEY_DOWN;
        const auto k = e.key.key;
        const SDL_Keycode keys[] = {SDLK_LEFT,SDLK_RIGHT,SDLK_UP,SDLK_DOWN};
        for (unsigned i=0;i<4;++i) if (k==keys[i]) { arrows_[i]=down; return true; }
        if (!down || e.key.repeat) return true;
        if (fleet() && (k==SDLK_F6 || k==SDLK_F9)) {
            checkpoint(k==SDLK_F6,shift,now);
            return true;
        }
        if (k>=SDLK_0 && k<=SDLK_9) {
            const unsigned slot = k-SDLK_0;
            if (mods & SDL_KMOD_CTRL) {
                squad->assign(slot);
                lastGroup_.reset();
            } else if (const auto center = squad->recall(slot)) {
                if (lastGroup_==slot && now>=groupAt_ && now-groupAt_<=400'000'000)
                    focusOn(*center);
                groupAt_=now;
                lastGroup_=slot;
            }
            return true;
        }
        if (k==SDLK_A || k==SDLK_B) { order(k==SDLK_A?beaconA:beaconB,shift); return true; }
        if (k==SDLK_EQUALS || k==SDLK_MINUS) cancelPan();
        return false;
    }
    if (e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT && selecting) {
        selecting = false;
        cursor = {e.button.x,e.button.y};
        const double dx = (cursor.x-anchor.x)*view.dpi.x;
        const double dy = (cursor.y-anchor.y)*view.dpi.y;
        const bool box = std::hypot(dx,dy)>4*scale;
        const auto mask = box ? presented.within(anchor,cursor) :
            (double_ && pressed_ ? presented.onScreen() : pressed_);
        squad->select(presented,mask,toggle_);
        return true;
    }
    if (e.type!=SDL_EVENT_MOUSE_BUTTON_DOWN) return false;
    if (dragging || selecting) return true;
    cursor = {e.button.x,e.button.y};
    if (e.button.button==SDL_BUTTON_LEFT && over(radar)) {
        const auto c = viewport::minimapCell(pixels(radar),view.map,cursor,view.dpi);
        if (c) focusOn({c->x+0.5,c->y+0.5});
        return true;
    }
    if (!over(board)) {
        if (e.button.button==SDL_BUTTON_LEFT && (over(sendA) || over(sendB))) {
            order(over(sendA)?beaconA:beaconB,shift);
            return true;
        }
        return false;
    }
    if (e.button.button==SDL_BUTTON_MIDDLE) { cancelPan(); return false; }
    if (presented.epoch!=squad->epoch()) return true;
    if (e.button.button==SDL_BUTTON_LEFT) {
        cancelPan();
        selecting = true;
        anchor = cursor;
        pressed_ = presented.pick(cursor);
        toggle_ = shift;
        double_ = e.button.clicks==2;
    } else if (e.button.button==SDL_BUTTON_RIGHT) {
        if (const auto c=viewport::pick(presented.view,cursor)) {
            if (fleet() && (mods & SDL_KMOD_CTRL)) editBarrier(*c,now);
            else order(*c,shift);
        }
    }
    return true;
}
} // namespace wi::client
