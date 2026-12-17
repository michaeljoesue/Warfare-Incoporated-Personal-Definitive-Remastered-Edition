#include "wi/landscape.hpp"
#include <algorithm>
#include <chrono>
#include <climits>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace wi::land;
void check(bool ok,const char* message) {
    if (!ok) throw std::runtime_error(message);
}
template<class F> void reject(F f) {
    try { f(); } catch (const std::exception&) { return; }
    throw std::runtime_error("accepted invalid input");
}
void geometry() {
    for (int m=0;m<16;++m) {
        Layout layout({std::string(".")+(m&1?"=":".")+".",std::string(m&8?"+":".")+"="+(m&2?"+":"."),
                       std::string(".")+(m&4?"=":".")+"."});
        check(layout.at(1,1).mask==m,"road mask");
    }
    std::vector<std::string> grid(256,std::string(256,'.'));
    grid[8]=std::string(256,'=');
    grid[8][8]='+';
    grid[7][9]='~'; grid[6][9]='~';
    Layout scene(grid,6);
    auto a=scene.visible({0,0,16,16});
    check(a[8*16+7].key.mask==10 && a[8*16+8].key.mask==10,"edge seam");
    check(a[7*16+9].key.mask==1,"water mask");
    check(scene.visible({-8,-8,24,24})==a && scene.reused()==4,"reuse");
    check(scene.visible({INT_MAX,4,INT_MAX,1}).empty(),"window overflow");
    for (int i=0;i<256;i+=8) {
        auto p=scene.visible({i,i,16,16});
        check(scene.resident()<=6 && !p.empty(),"budget");
        for (const auto& t:p) check(scene.at(t.x,t.y)==t.key,"cache key");
    }
    check(scene.visible({0,0,16,16})==a && scene.resident()==6 && scene.built()>6,"rebuild");
    reject([]{ Layout bad({"...", ".."}); });
    reject([]{ Layout bad({"..?"}); });
    reject([]{ Layout bad({"."},0); });
    std::cout<<"TERRAIN masks=16 viewport=256x256 retained="<<scene.resident()
             <<" builds="<<scene.built()<<" hits="<<scene.reused()<<" seams=ok\n";
}
using Data=std::vector<std::uint8_t>;
void put(Data& d,int offset,Pixel value) {
    for (int i=0;i<4;++i) d[offset+i]=std::uint8_t(value>>(8*i));
}
Data dds(Pixel format,int w,int h,int size) {
    Data d(128+size);
    put(d,0,0x20534444); put(d,4,124); put(d,8,0x1007); put(d,12,h); put(d,16,w);
    put(d,28,1); put(d,76,32); put(d,80,4); put(d,84,format); put(d,108,0x1000);
    return d;
}
void pixels() {
    auto a=dds(0x31545844,5,3,16);
    put(a,128,0x001ff800); put(a,132,0xe4);
    put(a,136,0xffff0000); put(a,140,0xffffffff);
    auto rgb=decodeDDS(a);
    check(rgb.width==5 && rgb.height==3 && rgb.pixels.size()==15 &&
          rgb.pixels[0]==0xffff0000 && rgb.pixels[1]==0xff0000ff &&
          rgb.pixels[2]==0xffaa0055 && rgb.pixels[3]==0xff5500aa && rgb.pixels[4]==0,"BC1 edge");
    for (std::size_t n=0;n<a.size();++n)
        reject([&]{decodeDDS(std::span<const std::uint8_t>(a.data(),n));});
    put(a,28,2); reject([&]{ decodeDDS(a); });
    a.resize(a.size()+8);
    check(decodeDDS(a).pixels==rgb.pixels,"mip");
    put(a,16,0xffffffffu); reject([&]{ decodeDDS(a); });
    auto b=dds(0x35545844,4,4,16);
    b[128]=0; b[129]=255; b[130]=62;
    put(b,136,0xffff0000); put(b,140,15);
    auto rgba=decodeDDS(b);
    check(rgba.pixels[0]==0x00aaaaaa && rgba.pixels[1]==0xffaaaaaa,"BC3 transparency");
    b[128]=240; b[129]=30; b[130]=2;
    check(decodeDDS(b).pixels.front()>>24==210,"BC3 weights");
    auto c=dds(0,1,1,4);
    put(c,80,0x41); put(c,88,32); put(c,92,0xff0000); put(c,96,0xff00);
    put(c,100,255); put(c,104,0xff000000); put(c,128,0xaa998877);
    check(decodeDDS(c).pixels[0]==0xaa998877,"BGRA8");
    put(c,112,0x200); reject([&]{ decodeDDS(c); });
    reject([]{decodeDDS(dds(0x30315844,8,8,64));}); // DX10 header
    reject([]{decodeDDS(dds(0x33545844,4,4,16));}); // unsupported BC2
    reject([]{decodeDDS(dds(0x31545844,0,4,8));});
    Sheet sheet;
    auto region=sheet.insert(rgb);
    auto& data=sheet.pixels;
    check(region.x==1 && region.y==1 && data[0]==rgb.pixels.front() &&
          data[4*Sheet::side+6]==rgb.pixels.back(),"gutter");
    Image large{1024,1024,std::vector<Pixel>(1024*1024)};
    sheet.insert(large); reject([&]{ sheet.insert(large); });
    reject([&]{ sheet.insert({2048,2048,{}}); });
    Clip clip{6,0,0,{{1,0,2,2},{5,0,2,2}}};
    check(clip.frame(5).x==1 && clip.frame(6).x==5 && clip.frame(12).x==1,"timing");
    std::cout<<"TERRAIN dds=BC1+BC3+BGRA8 partial=ok prefix_rejections=144 mips=ok gutters=ok\n";
}
void packs() {
    auto dir=std::filesystem::path("land-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(std::filesystem::create_directory(dir),"test directory");
    check(readManifest(dir).empty(),"first run");
    auto path=dir/"tiles.wi";
    for (const char* row:{"water 0 0 1 0 0 ../escape.dds","bog 2 0 1 0 0 a.dds","road 16 0 1 0 0 a.dds",
            "ground 1 0 1 0 0 a.dds","cliff 0 0 0 0 0 a.dds","ground 0 0 1 -1 0 a.dds",
            "water 0 0 1 0 0 a.dds\nwater 0 0 2 0 0 b.dds","water 1 0 3 0 0"}) {
        std::ofstream(path)<<"WI-TILES-1\n"<<row<<"\n";
        reject([&]{readManifest(dir);});
    }
    std::ofstream(path)<<"WI-TILES-1\n# water test\nwater 5 0 6 0 0 a.dds b.dds\n";
    auto manifest=readManifest(dir);
    check(manifest.at({Kind::water,5,0}).files.size()==2,"pack");
    reject([&]{ loadFrame(dir,"a.dds"); });
    auto sample=dds(0x31545844,4,4,8);
    std::ofstream(dir/"a.dds",std::ios::binary).write(reinterpret_cast<const char*>(sample.data()),sample.size());
    check(loadFrame(dir,"a.dds").width==4,"read dds");
    std::filesystem::remove(dir/"a.dds"); std::filesystem::remove(path); std::filesystem::remove(dir);
    std::cout<<"TERRAIN packs=ok invalid=8 fallback=ok\n";
}
void art() {
    for (Theme theme:{Theme::temperate,Theme::snow,Theme::desert}) {
        auto wave=paint(theme,{Kind::water,5},0);
        check(wave.pixels==paint(theme,{Kind::water,5},8).pixels &&
              wave.pixels!=paint(theme,{Kind::water,5},1).pixels,"animated cycle");
        for (int v=0;v<8;++v) {
            auto frame=paint(theme,{Kind::ground,0,v},0);
            check(frame.pixels.size()==16384 && std::all_of(frame.pixels.begin(),frame.pixels.end(),
                [](Pixel c){return (c>>24)==255;}),"ground alpha");
        }
    }
    std::cout<<"TERRAIN themes=3 loop=8 opaque=ok\n";
}
}
int main() {
    try { geometry(); pixels(); packs(); art(); }
    catch (const std::exception& error) { std::cerr<<"TERRAIN error "<<error.what()<<"\n"; return 1; }
}
