#include "art.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace wi::client {
namespace {
using Color=Uint32;
using Pose=ux::FootPose;
constexpr unsigned poses=4+6*Pose::samples,columns=16;
constexpr int w=64,h=72,width=columns*w,height=h*((poses*8+columns-1)/columns);
constexpr Color dark=0x111c29,deep=0x1f3040,slate=0x354c64,blue=0x52728a,
                steel=0x7e99a7,light=0xbcd0cf,cream=0xeff4df,
                teal=0x167b82,aqua=0x41dfcb,glint=0xbffff1,amber=0xffb95a;
struct P { double x,y; };
P operator+(P a,P b) { return {a.x+b.x,a.y+b.y}; }
P mix(P a,P b,double t) { return {std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t)}; }

struct Canvas {
    std::vector<Color>& pixels;
    int x0,y0;
    void oval(P p,double xRadius,double yRadius,Color ink,Color opacity=255) {
        const auto top=std::max(0,int(std::floor(p.y-yRadius)));
        const auto bottom=std::min(h-1,int(std::ceil(p.y+yRadius)));
        for (int y=top;y<=bottom;++y) {
            const double dy=(y+.5-p.y)/yRadius;
            if (std::abs(dy)>=1) continue;
            const double dx=xRadius*std::sqrt(1-dy*dy);
            const int last=std::min(w-1,int(std::floor(p.x+dx-.5)));
            for (int x=std::max(0,int(std::ceil(p.x-dx-.5)));x<=last;++x)
                pixels[(y+y0)*width+x+x0]=(opacity<<24)|ink;
        }
    }
    void line(P a,P b,double radius,Color ink) {
        const int n=std::max(1,int(std::ceil(std::hypot(b.x-a.x,b.y-a.y)*1.35)));
        for (int i=0;i<=n;++i) oval(mix(a,b,double(i)/n),radius,radius,ink);
    }
    void joint(P a,P b,double radius,Color fill,Color rim) {
        line(a,b,radius+1.25,dark);
        line(a,b,radius,fill);
        line(a+P{-1,-1},mix(a,b,.63)+P{-1,-1},radius*.54,rim);
    }

    // Oblique 2D drawings. All eight bearings share one ground anchor.
    // Depth order flips with the facing, including the pack and glove.
    void paint(Pose pose) {
        const auto dir=ux::compass[pose.facing];
        const double len=std::hypot(dir.x,dir.y),dx=dir.x/len,dy=dir.y/len;
        const auto at=[&](double ahead,double side,double up) {
            return P{32+dx*ahead-dy*side,52+dy*ahead+dx*side-up};
        };
        const double turn=pose.slot>=7 ? double(pose.slot-6)/3 : 0;
        const auto left=ux::shoe(pose,false),right=ux::shoe(pose,true);
        const double lift=left.lift+right.lift;
        const double roll=pose.walking()?(left.forward-right.forward)*2:0;
        const double bob=lift*13+turn*.7;
        const int far=dx>=0?-1:1;
        const auto shoe=[&](int side){return side>0?right:left;};
        const auto sole=[&](int side) {
            const auto foot=shoe(side);
            return at(foot.forward*52,side*4.5,foot.lift*52+1.6);
        };
        oval(at(1,0,-1)+P{3,1},14,5,dark,83);
        for (int s:{-1,1}) {
            const auto foot=shoe(s);
            oval(at(foot.forward*52+1,s*4.5,-1),5,2.3,dark,foot.lift>0?55:130);
        }
        const auto leg=[&](int s) {
            const auto foot=shoe(s);
            const P hip=at(0,s*3.5,16+bob),ankle=sole(s),toe=at(foot.forward*52+3,s*4.5,foot.lift*52+1.4);
            const P knee=at(foot.forward*23+2+foot.lift*41,s*4.25,9.2+bob+foot.lift*27);
            joint(hip,knee,3.75,s==far?slate:blue,s==far?blue:steel);
            joint(knee,ankle,3.15,deep,slate);
            oval(knee,3.45,3.2,dark);
            oval(knee+P{-.45,-.7},2.6,2.25,s==far?blue:steel);
            joint(ankle,toe,2.85,deep,blue);
        };
        const bool leftBehind=sole(-1).y<sole(1).y;
        leg(leftBehind?-1:1);
        leg(leftBehind?1:-1);
        const P waist=at(0,roll*.55,17+bob),chest=at(1.2,roll,27+bob);
        const auto pack=[&]() {
            const P base=at(-6.2,roll,21+bob),top=at(-6.2,roll,29+bob);
            joint(base,top,6.7,slate,steel);
            line(base,top,4.6,deep);
            line(top+P{-3,-1},top+P{3,-1},1.4,teal);
            line(top+P{-3,-1},top+P{1,-1},.8,aqua);
            line(base+P{-2,0},base+P{1,0},.9,amber);
        };
        const auto arm=[&](int s) {
            const double swing=shoe(-s).forward*35;
            const P armTop=at(.8,roll+s*7.6,28+bob);
            const P elbow=at(swing*.68-1,s*9.3,21+bob);
            const P glove=at(3+swing+turn*3,s*(8.6-turn),16+bob+std::max(0.,swing*.32)+(s>0?turn*12:0));
            joint(armTop,elbow,3.3,blue,steel);
            joint(elbow,glove,2.8,slate,blue);
            oval(glove,3.35,3.4,dark);
            oval(glove+P{-.4,-.65},2.5,2.2,slate);
            oval(armTop,4.5,4.8,dark);
            oval(armTop+P{0,-.45},3.6,3.8,teal);
            oval(armTop+P{-.5,-1.5},3.2,2.45,aqua);
            oval(armTop+P{-1.3,-2.4},1.7,.85,glint);
        };
        arm(far);
        if (dy>=0) pack();
        joint(waist,chest,7.3,slate,blue);
        oval(chest,9,6,steel);
        oval(chest+P{0,1},8,5.5,blue);
        line(at(4,roll-4,23+bob),at(4,roll+4,23+bob),1.7,teal);
        oval(at(4,roll,23+bob),1.9,1.35,glint);
        oval(waist,8,3.25,dark);
        for (int s:{-1,1}) oval(at(1,roll+s*5,17+bob),2.8,2.55,slate);
        oval(at(3,roll,17+bob),2,1.5,light);
        if (dy<0) pack();
        arm(-far);
        const P head=at(1.55,roll+turn*1.45,36.5+bob);
        oval(head,10.4,9.8,dark);
        oval(head+P{0,-.8},9.25,8.45,blue);
        // Recessed visor, bright upper shell and a small team stripe.
        if (dy>=0) {
            const P glass=head+P{dx*4.3,3+dy*.5};
            oval(glass,dx==0?7.9:5.3,4.0,dark);
            oval(glass+P{0,-.3},dx==0?6.8:4.4,2.7,teal);
            oval(glass+P{-.4,-1.2},dx==0?5.9:3.9,1.45,aqua);
            oval(glass+P{-1.4,-1.5},2.3,.75,glint);
        } else {
            oval(head+P{0,4.5},6,2,slate);
            oval(head+P{0,4.5},3,.8,aqua);
        }
        oval(head+P{-.4,-3.2},9.1,6.3,steel);
        oval(head+P{-1.1,-4.3},8,5,light);
        oval(head+P{-3,-6},4.8,2.2,cream);
        const P stripe=head+P{dx*3,-4+dy*1.2};
        line(stripe+P{-dx*4,-dy*2.7},stripe+P{dx*4,dy*2.7},1.55,teal);
        oval(stripe+P{dx*3,dy*2},1.5,1.2,aqua);
        if (dx!=0) {
            const P ear=head+P{-dx*5.5,2.4};
            oval(ear,3.05,3.6,dark);
            oval(ear,2.12,2.55,steel);
            oval(ear,1.1,1.4,deep);
        }
    }
};
} // namespace

SDL_FRect infantryClip(ux::FootPose p) {
    const unsigned frame=p.walking()?4+(p.slot-1)*Pose::samples+p.sub:p.slot?p.slot-6:0;
    const unsigned index=p.facing*poses+frame;
    return {float((index%columns)*w),float((index/columns)*h),float(w),float(h)};
}

Texture infantryAtlas(SDL_Renderer* r) {
    std::vector<Color> pixels(width*height);
    for (unsigned angle=0;angle<8;++angle) for (unsigned key=0;key<10;++key) {
        Pose p{angle,key};
        const unsigned count=p.walking()?Pose::samples:1;
        for (p.sub=0;p.sub<count;++p.sub) {
            const auto box=infantryClip(p);
            Canvas{pixels,int(box.x),int(box.y)}.paint(p);
        }
    }
    Texture atlas(SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,width,height),
                  SDL_DestroyTexture);
    require(atlas && SDL_UpdateTexture(atlas.get(),nullptr,pixels.data(),width*4));
    require(SDL_SetTextureBlendMode(atlas.get(),SDL_BLENDMODE_BLEND));
    require(SDL_SetTextureScaleMode(atlas.get(),SDL_SCALEMODE_NEAREST));
    return atlas;
}
} // namespace wi::client
