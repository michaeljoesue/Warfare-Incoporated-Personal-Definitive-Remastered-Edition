#include "wi/landscape.hpp"
#include <algorithm>
#include <stdexcept>

namespace wi::land {
namespace {
using Byte=std::uint8_t;
Pixel word(const Byte* p) {
    return Pixel(p[0]) | (Pixel(p[1])<<8) | (Pixel(p[2])<<16) | (Pixel(p[3])<<24);
}
Pixel rgb565(unsigned v) {
    const unsigned r=v>>11,g=(v>>5)&63,b=v&31;
    return 0xff000000u|(((r<<3)|(r>>2))<<16)|(((g<<2)|(g>>4))<<8)|((b<<3)|(b>>2));
}
Pixel mix(Pixel a,Pixel b,unsigned x,unsigned y) {
    Pixel out=0xff000000u;
    for (int i=0;i<24;i+=8)
        out|=((((a>>i)&255u)*x+((b>>i)&255u)*y)/(x+y))<<i;
    return out;
}
void decodeBlock(Image& out,int x,int y,const Byte* p,bool bc3) {
    unsigned alpha[8]{};
    std::uint64_t bits=0;
    if (bc3) {
        alpha[0]=p[0]; alpha[1]=p[1];
        const unsigned n=p[0]>p[1]?7:5;
        alpha[6]=0; alpha[7]=255;
        for (unsigned i=1;i<n;++i) alpha[i+1]=((n-i)*alpha[0]+i*alpha[1])/n;
        for (int i=0;i<6;++i) bits|=std::uint64_t(p[2+i])<<(8*i);
        p+=8;
    }
    const unsigned a=p[0]+256u*p[1],b=p[2]+256u*p[3];
    Pixel palette[]{rgb565(a),rgb565(b),0,0};
    if (bc3 || a>b) {
        palette[2]=mix(palette[0],palette[1],2,1);
        palette[3]=mix(palette[0],palette[1],1,2);
    } else palette[2]=mix(palette[0],palette[1],1,1);
    auto selectors=word(p+4);
    for (int i=0;i<16;++i,selectors>>=2,bits>>=3) {
        const int u=x+i%4,v=y+i/4;
        if (u>=out.width || v>=out.height) continue;
        Pixel color=palette[selectors&3u];
        if (bc3) color=(color&0xffffffu)|(alpha[bits&7u]<<24);
        out.pixels[v*out.width+u]=color;
    }
}
}
Image decodeDDS(std::span<const Byte> bytes) {
    if (bytes.size()<128) throw std::runtime_error("short DDS");
    auto get=[&](int i) { return word(bytes.data()+i); };
    if (get(0)!=0x20534444 || get(4)!=124 || get(76)!=32 || get(112)!=0 ||
        get(24)>1 || !get(12) || !get(16) || get(12)>1024 || get(16)>1024)
        throw std::runtime_error("expected 2D DDS up to 1024");
    const bool bc1=(get(80)&4) && get(84)==0x31545844;
    const bool bc3=(get(80)&4) && get(84)==0x35545844;
    const bool bgra=(get(80)&0x45u)==0x41 && get(88)==32 && get(92)==0xff0000 &&
                    get(96)==0xff00 && get(100)==0xff && get(104)==0xff000000u;
    if (!bc1 && !bc3 && !bgra) throw std::runtime_error("unsupported DDS pixel format");
    const auto count=std::max(1u,get(28));
    const int width=int(get(16)),height=int(get(12));
    if (count>11 || (bgra && (get(8)&8u) && get(20)!=get(16)*4))
        throw std::runtime_error("invalid DDS levels or pitch");
    int w=width,h=height;
    std::size_t size=128;
    for (unsigned level=0;level<count;++level) {
        size+=bgra?w*h*4:((w+3)/4)*((h+3)/4)*(bc1?8:16);
        if (w==1 && h==1 && level+1<count) throw std::runtime_error("extra DDS level");
        w=std::max(1,w/2); h=std::max(1,h/2);
    }
    if (size!=bytes.size()) throw std::runtime_error("DDS length mismatch");
    Image out{width,height,std::vector<Pixel>(width*height)};
    const Byte* p=bytes.data()+128;
    if (bgra) {
        for (auto& color:out.pixels) { color=word(p); p+=4; }
    } else {
        for (int y=0;y<height;y+=4) for (int x=0;x<width;x+=4) {
            decodeBlock(out,x,y,p,bc3);
            p+=bc3?16:8;
        }
    }
    return out;
}
}
