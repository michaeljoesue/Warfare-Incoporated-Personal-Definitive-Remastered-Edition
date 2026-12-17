#include "wi/landscape.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

// Original 128 px field swatches. Only the art seed is used here.
// Edges share a periodic noise field so neighbouring cells can join.
namespace wi::land {
namespace {
using Color=std::uint32_t;
struct Palette {
    Color grass,lit,path,dust,stone,edge,bush,leaf,deep,shallow;
};
constexpr Palette schemes[]{
    {0x667647,0x9d9a55,0x957856,0xc2a474,0x6d5343,0xc6a277,0x305135,0x97ae57,0x245368,0x459385},
    {0xb8ccd2,0xf2f4e6,0x818b94,0xc5cac4,0x4a5668,0xd2e4ec,0x2a4a50,0x73928a,0x254361,0x5797ad},
    {0xb97641,0xeabc72,0x905634,0xc28e51,0x793d28,0xe49952,0x715030,0xab9046,0x235458,0x71a988}
};
unsigned hash(unsigned a) {
    a^=a>>16; a*=0x7feb352du; a^=a>>15; a*=0x846ca68bu;
    return a^(a>>16);
}
Color tint(Color col,int v) {
    Color value=0xff000000u;
    for (int s=0;s<24;s+=8) value|=Color(std::clamp(int((col>>s)&255)+v,0,255))<<s;
    return value;
}
Color blend(Color a,Color b,int ratio) {
    Color out=0xff000000u;
    const int r=std::clamp(ratio,0,256);
    for (int s=0;s<24;s+=8)
        out|=(((((a>>s)&255)*(256-r)+((b>>s)&255)*r)>>8)<<s);
    return out;
}
int field(int x,int y,int scale,unsigned seed) {
    auto point=[&](int u,int v) { return int(hash(seed+unsigned(u%(128/scale)+137*(v%(128/scale))))&255); };
    const int u=x/scale,v=y/scale,i=x%scale,j=y%scale;
    return ((point(u,v)*(scale-i)+point(u+1,v)*i)*(scale-j)+
            (point(u,v+1)*(scale-i)+point(u+1,v+1)*i)*j)/(scale*scale);
}
struct Brush {
    Image image{128,128,std::vector<Pixel>(128*128)};
    unsigned seed=1;
    int roll(int n) { seed=hash(seed+97); return int(seed%unsigned(n)); }
    void oval(int x,int y,int w,int h,Color col,int opacity=256) {
        for (int j=std::max(-h,-y);j<=std::min(h,127-y);++j)
            for (int i=std::max(-w,-x);i<=std::min(w,127-x);++i)
                if (i*i*h*h+j*j*w*w<=w*w*h*h) {
                    auto& pixel=image.pixels[(y+j)*128+x+i];
                    pixel=blend(pixel,col,opacity);
                }
    }
    void boulder(int x,int y,int w,int h,const Palette& p) {
        oval(x+4,y+6,w+3,h+1,0x231f24,110);
        oval(x,y+3,w,h,tint(p.stone,-23));
        oval(x,y,w,h,p.stone);
        oval(x-1,y-3,w-1,h-2,blend(p.stone,p.edge,152));
        oval(x-3,y-h/2-1,w*2/3,std::max(1,h/3),p.edge);
        oval(x+w/2,y,w/3,h/3,p.stone,90);
    }
    void shrub(int x,int y,int size,const Palette& p,bool snow) {
        oval(x+3,y+4,size+3,size-1,0x202521,87);
        oval(x,y,size,size-2,tint(p.bush,-14));
        for (int q=0;q<14;++q) {
            int a=x+roll(size*2-3)-size+1,b=y+roll(size*2-4)-size+1;
            int r=3+roll(size/2);
            oval(a,b,r,r-1,p.bush);
            oval(a-1,b-2,r-1,r-2,blend(p.bush,p.leaf,80+roll(148)));
            oval(a-2,b-3,r-2,2,snow?0xe2f1ee:p.leaf);
        }
    }
};
}
Image paint(Theme theme,Key key,int frame) {
    const auto& p=schemes[int(theme)];
    Brush brush;
    const bool snow=theme==Theme::snow,sand=theme==Theme::desert;
    const int mask=key.mask;
    const unsigned style=unsigned(key.variant)*103u;
    brush.seed=209+style;
    const int phase=frame%8;
    for (int y=0;y<128;++y) for (int x=0;x<128;++x) {
        int fine=int(hash(unsigned((y/2)*97+x/2))%15)-7;
        const int texture=field(x,y,8,9),slope=field(x,y,32,100);
        const int fade=std::min({x,y,127-x,127-y,24});
        const int shape=field(x,y,32,418+style);
        int light=(slope+texture)/2;
        light+=(shape-light)*fade/26;
        if (sand) {
            const int ridge=(y*2+(x-64)*(x-64)/96+int(style))%64;
            light+=(ridge-32)*fade/40;
        } else if (snow) light=96+light/2;
        Pixel color=tint(blend(p.grass,p.lit,light),fine);
        if (key.kind==Kind::road) {
            int dist=std::max(std::abs(x-64),std::abs(y-64));
            if ((x<64 && (mask&8)) || (x>=64 && (mask&2))) dist=std::min(dist,std::abs(y-64));
            if ((y<64 && (mask&1)) || (y>=64 && (mask&4))) dist=std::min(dist,std::abs(x-64));
            const int rim=44+(texture-128)/18;
            const int rut=std::min(std::abs(dist-26),std::abs(dist-21));
            auto road=tint(blend(p.path,p.dust,(slope+texture)/2),fine+(rut<2?-16:rut==2?7:0));
            color=blend(color,road,(rim-dist)*22+96);
        } else if (key.kind==Kind::water) {
            int coast=100;
            if (!(mask&1)) coast=std::min(coast,y);
            if (!(mask&2)) coast=std::min(coast,127-x);
            if (!(mask&4)) coast=std::min(coast,127-y);
            if (!(mask&8)) coast=std::min(coast,x);
            coast+=(slope-128)/16+(texture-128)/19;
            int wave=field(x,(y+phase*16)%128,16,17);
            int curl=field((x+phase*16)%128,(y*4)%128,16,109);
            auto water=blend(p.deep,p.shallow,213-4*coast+wave/3);
            color=tint(water,fine/2+(curl-128)/9);
            if (curl>208 && wave>128) color=blend(color,0xc8eee3,119);
            if (coast<20 && coast>14+wave/85) color=blend(color,0xbaeae0,122);
            if (coast<=15) color=tint(snow?p.lit:p.dust,fine-(coast>12?31:0));
            if (coast<7) color=tint(p.grass,fine);
        } else if (key.kind==Kind::bridge) {
            const bool vertical=(mask&5) && !(mask&10);
            const int along=vertical?y:x,across=vertical?x:y;
            const int d=std::min(across,127-across);
            const bool border=across<64?!(mask&(vertical?8:1)):!(mask&(vertical?2:4));
            color=tint(blend(p.path,0x956442,112),fine+int(hash(along/12)%24)-12);
            if (along%12==0 || along%12==11) color=blend(color,0x211e20,126);
            if (across%32==3) color=blend(color,p.dust,69);
            if (border && d<13) {
                color=d<2 || d>9?0xFF302D30u:tint(0x66615a,d==3?72:0);
                if (along%32<9 && d>=2 && d<=9) color=tint(0xedb15e,d<5?30:-23);
            }
        } else if (key.kind==Kind::cliff) color=blend(color,p.stone,110);
        brush.image.pixels[y*128+x]=color;
    }
    if (key.kind==Kind::ground) {
        for (int i=0;i<72;++i) {
            const int x=5+brush.roll(118),y=5+brush.roll(118);
            brush.oval(x,y,2+brush.roll(4),1,tint(p.grass,-24),76);
            brush.oval(x-1,y-2,2,1,p.lit,138);
        }
        if (key.variant==1 && !snow) {
            for (int q=0;q<7;++q) {
                const int a=brush.roll(36),b=brush.roll(28);
                brush.oval(65+a,70+b,3,2,sand?0xdba561:0xf6cf6c,185);
            }
        }
        if (key.variant==3 || key.variant==5) {
            const int x=key.variant==3?32:80,y=key.variant==3?75:35;
            if (sand) {
                brush.boulder(x,y,11,7,p);
                if (key.variant==3) brush.boulder(x+18,y+4,6,4,p);
            } else if (snow) {
                brush.oval(x+7,y+7,20,12,0x345c6d,90);
                for (int n=0;n<5;++n) {
                    int base=y+14-8*n,width=19-3*n;
                    for (int j=0;j<19;++j) {
                        int half=(19-j)*width/19;
                        brush.oval(x,base-j,half,1,j<5?p.bush:j<10?0x6c9090:0xe4f4ff);
                    }
                }
            } else {
                brush.shrub(x,y,key.variant==3?15:10,p,false);
                if (key.variant==3) brush.shrub(x+18,y+12,9,p,false);
            }
            for (int j=0;j<6;++j) {
                int a=x+brush.roll(26),b=y+brush.roll(24);
                brush.oval(a,b,2,2,snow?0xffffff:sand?0x99622f:0xffcb66);
            }
        }
    } else if (key.kind==Kind::cliff) {
        for (int y=0;y<4;++y) for (int x=0;x<4;++x) {
            int a=x*32+14+brush.roll(9),b=y*32+12+brush.roll(6);
            const int width=15+brush.roll(10),height=13+brush.roll(7);
            brush.boulder(a,b,width,height,p);
        }
        for (int j=0;j<7;++j) {
            const int x=brush.roll(128),y=brush.roll(128);
            brush.boulder(x,y,8,6,p);
        }
        // Highlight only exposed ledges, never an interior seam.
        for (int y=0;y<128;++y) for (int x=0;x<128;++x) {
            int d=field(x,y,16,81)/27;
            auto& px=brush.image.pixels[y*128+x];
            if ((!(mask&4) && y>=111+d) || (!(mask&2) && x>=115+d)) px=tint(px,-36);
            if ((!(mask&1) && y<=d) || (!(mask&8) && x<=d)) px=blend(px,p.edge,140);
        }
    }
    return std::move(brush.image);
}
}
