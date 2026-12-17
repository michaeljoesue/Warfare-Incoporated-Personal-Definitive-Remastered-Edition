#include "front.hpp"
#include "atlas_view.hpp"
#include "art.hpp"
#include <algorithm>

namespace wi::copper::ui {
namespace {
bool inside(SDL_FPoint p) { return p.x>=80 && p.y>=120 && p.x<1360 && p.y<760; }
constexpr unsigned paper=0xf6eed2,muted=0x98b4b1,aqua=0x59e2bd,amber=0xffb85d,slate=0x132832;
}
void Front::inspectEvent(const SDL_Event& e) {
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN;
    const auto k=e.type==SDL_EVENT_KEY_DOWN?e.key.key:SDLK_UNKNOWN;
    if (k==SDLK_ESCAPE || (down && e.button.button==SDL_BUTTON_RIGHT)) {
        if (example) { example=false; ground.reset(); }
        back(); return;
    }
    int dx=int(k==SDLK_RIGHT)-int(k==SDLK_LEFT),dy=int(k==SDLK_DOWN)-int(k==SDLK_UP);
    if (down && e.button.button==SDL_BUTTON_LEFT && inside(mouse)) {
        drag=true; press=mouse;
    }
    if (e.type==SDL_EVENT_MOUSE_BUTTON_UP) drag=false;
    if (drag && e.type==SDL_EVENT_MOUSE_MOTION) {
        dx=int((press.x-mouse.x)/zoom); dy=int((press.y-mouse.y)/zoom);
        press.x-=float(dx*zoom); press.y-=float(dy*zoom);
    }
    area.x=std::clamp(area.x+dx,0,cols-area.w);
    area.y=std::clamp(area.y+dy,0,rows-area.h);
    if (k==SDLK_TAB) cycleTerrain();
    if (k==SDLK_SPACE) frozen=!frozen;
    if (k==SDLK_G) gridLines=!gridLines;
    if (k==SDLK_E) { example=!example; ground.reset(); }
    if (k==SDLK_R) ground.reset();
}
void Front::drawInspector(SDL_Renderer* r) {
    using std::to_string;
    atlas::ui::Canvas c(r);
    c.box(0,0,1440,90,slate);
    c.box(80,26,6,36,amber);
    c.label(105,25,terrainLabel(),paper,3);
    c.label(105,58,"NATIVE SIZE   /   128 PX PER CELL",muted);

    c.label(1160,36,frozen?"PAUSED":"LIVE",frozen?amber:aqua,2);
    c.box(77,117,1286,646,0x315052);
    ground.draw(r,folder,prefs.theme,inspectTick,previewX,previewY,zoom,area,example?&samplePath:nullptr);
    c.label(720,36,example && !ground.failed()?"BEACON EXAMPLE":ground.status(),ground.failed()?amber:aqua,2);
    if (gridLines) {
        client::require(SDL_SetRenderDrawColor(r,12,23,32,115));
        for (int j=0;j<area.h;++j) for (int i=0;i<area.w;++i) {
            const SDL_FRect box{float(previewX+zoom*i),float(previewY+zoom*j),zoom,zoom};
            client::require(SDL_RenderRect(r,&box));
        }
    }
    std::string label="MOVE THE POINTER OVER A CELL";
    if (inside(mouse)) {
        const int i=(int(mouse.x)-previewX)/zoom,j=(int(mouse.y)-previewY)/zoom;
        c.mark(float(previewX+zoom*i+64),float(previewY+zoom*j+64),62,amber);
        const auto key=ground.keyAt(area.x+i,area.y+j);
        label=to_string(area.x+i)+","+to_string(area.y+j)+"    "+land::materials[int(key.kind)]
            +"   MASK "+to_string(key.mask)+"   VAR "+to_string(key.variant);
        label+=terrain().open(area.x+i,area.y+j)?"   OPEN":"   BLOCKED";
    }
    c.label(80,790,label,paper,2);
    c.label(1040,790,"ORIGIN "+to_string(area.x)+","+to_string(area.y),aqua,2);
    c.box(80,834,1280,1,0x315052);
    c.label(80,855,"DRAG / ARROWS   PAN     TAB   THEME     SPACE   FREEZE     G   GRID     E   EXAMPLE     R   RELOAD     ESC   BACK",muted);
}
}
