#include "wi/basin.hpp"
#include <algorithm>
#include <fstream>
#include <locale>
#include <sstream>
#include <string_view>

namespace wi::basin {
namespace fs=std::filesystem;

char World::surface(int p) const {
    if (!valid(p)) return ' ';
    if (!land.empty() && land[p]=='~') return '~';
    if (rock[p]) return '#';
    if (!land.empty()) return land[p];
    // Route the old link through the two gaps between the outpost ridges.
    int x=col(p),y=row(p);
    if (y>=32) { x=width-1-x; y=height-1-y; }
    // The yard stands on the first four tiles of the old link.
    if ((y==11 && x>=7) || (x==12 && y>11 && y<=17) || (y==17 && x>=12 && x<=23) ||
        (x==23 && y>=17 && y<=31) || (y==31 && x>=23 && x<=32)) return '+';
    return '.';
}
bool World::horizontalBridge(int p) const {
    if (surface(p)!='=') return false;
    auto approach=[&](int dx,int dy) {
        int q=p;
        do { q=offset(q,dx,dy); } while (surface(q)=='=');
        const char c=surface(q);
        return c=='+'?3:c=='.'?1:0;
    };
    return approach(1,0)+approach(-1,0)>=approach(0,1)+approach(0,-1);
}
bool World::landscape(int p,char material) {
    if (!valid(p) || std::string_view(".+~=#").find(material)==std::string_view::npos) return false;
    if (material=='=' && surface(p)!='~' && surface(p)!='=') return false;
    if (vein[p] && material!='.') return false;
    std::string initial;
    if (land.empty()) {
        initial.assign(tiles,'.');
        for (int q=0;q<tiles;++q) if (surface(q)=='+') initial[q]='+';
    }
    if (!paint(p,material=='~' || material=='#'?-1:0)) return false;
    if (land.empty()) land=std::move(initial);
    land[p]=material=='#'?'.':material;
    return true;
}

namespace {
// A map describes starting positions. It deliberately contains no active
// orders, reservations, selection, animation cursors or simulation clock.
std::string layout(const World& w) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    for (int p=0;p<tiles;++p) {
        out<<w.surface(p);
        if (col(p)==width-1) out<<'\n';
    }
    out<<(w.sides()==4?"setup4 ":"setup ")<<w.fog<<' '<<w.regrowth;
    // The second number per side once set research. It is kept as 0 so the
    // layout of the line stays the same.
    for (auto& team:w.team) out<<' '<<team.credits<<" 0";
    out<<'\n';
    if (w.light!=Daylight{}) out<<"light "<<w.light.start<<' '<<w.light.minutes<<'\n';
    for (int p=0;p<tiles;++p) if (w.vein[p])
        out<<"ore "<<col(p)<<' '<<row(p)<<' '<<w.ore[p]<<' '<<w.vein[p]<<'\n';
    for (const auto& a:w.all) if (a.ready()) {
        out<<"unit "<<a.side<<' '<<a.def().image<<' '<<col(a.pos)<<' '<<row(a.pos);
        if (rotatable(a.kind) && a.facing>=0) out<<" face "<<90*a.facing;
        out<<'\n';
    }
    return out.str();
}
bool parse(const std::string& bytes,World& out) {
    World w;
    w.land.assign(tiles,'.');
    std::istringstream text(bytes);
    std::string line;
    int y=0,span=0;
    bool setup=false,metadata=false,started=false,light=false;
    while (std::getline(text,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.empty() || line.size()>160) return false;
        if (line.find(' ')==std::string::npos) {
            if (metadata || y>=height || line.size()>width) return false;
            if (!span) span=int(line.size());
            if (int(line.size())!=span) return false;
            for (int x=0;x<span;++x) {
                const char c=line[x];
                const int p=cell(x,y);
                // Old Atlas test layouts can supply terrain. Their goal and
                // convoy symbols are open cells, not Basin spawn commands.
                if (std::string_view(".#+~=ABS1234@").find(c)==std::string_view::npos) return false;
                if (c=='+' || c=='~' || c=='=') w.land[p]=c;
                w.rock[p]=c=='#' || c=='~';
            }
            ++y;
            continue;
        }
        if (y!=height || span!=width) return false;
        metadata=true;
        std::istringstream fields(line);
        fields.imbue(std::locale::classic());
        std::string op,extra;
        fields>>op;
        if ((op=="setup" || op=="setup4") && !setup && !started) {
            setup=true;
            if (op=="setup4") w.team.resize(4);
            if (!(fields>>w.fog>>w.regrowth) || w.fog<0 || w.fog>2 || w.regrowth<0 || w.regrowth>2) return false;
            for (auto& t:w.team)
                if (int research=0;!(fields>>t.credits>>research) || t.credits<0 || t.credits>100000000 || research<0 || research>3) return false;
        } else if (op=="light" && !started && !light) {
            light=true;
            if (!(fields>>w.light.start>>w.light.minutes) || !w.light.validAt(0)) return false;
        } else if (op=="ore" && !started) {
            int x,r,n,max;
            if (!(fields>>x>>r>>n>>max) || max<=0 || max>50 || n<0 || n>max || n%10 || max%10) return false;
            const int p=cell(x,r);
            if (!valid(p) || w.rock[p] || w.land[p]=='=' || w.vein[p]) return false;
            w.ore[p]=n; w.vein[p]=max;
        } else if (op=="start" || op=="unit") {
            int side,kind=-1,x,r;
            if (op=="unit") {
                std::string name;
                if (!(fields>>side>>name>>x>>r)) return false;
                for (int k=0;k<count;++k) if (name==spec[k].image) kind=k;
                // Retired buildings in older maps are left out.
                if (kind<0 && name!="CommandCenter" && name!="Replicator") return false;
            } else {
                // Older maps number the kinds. Agents, the Surveillance
                // Center, the R&D Center, the Command Center and the
                // Replicator are gone and left out.
                constexpr int older[]{guard,trooper,raider,-1,-1,eagle,broadsword,hydra,liberator,cyclops,bullpup,dominion,
                    hrc,processor,generator,hq,-1,-1,vts,warehouse,wall,-1,-1,gatling,rocket};
                if (!(fields>>side>>kind>>x>>r) || kind<0 || kind>=int(std::size(older))) return false;
                kind=older[kind];
            }
            started=true;
            if (kind<0) { if (fields>>extra) return false; continue; }
            int facing=-1;
            if (fields>>extra) {
                int angle=-1;
                if (!rotatable(kind) || op!="unit" || extra!="face" || !(fields>>angle) ||
                    angle<0 || angle>270 || angle%90) return false;
                facing=angle/90;
            }
            const int id=w.spawn(side,kind,cell(x,r),facing);
            if (!id) return false;
            if (kind==bullpup) w.get(id)->action=seek;
        } else return false;
        if (fields>>extra) return false;
    }
    if (span!=width || y!=height) {
        // Only the historical test sizes are padded. A truncated 64x64
        // layout must never be mistaken for a complete map.
        if (!((span==40 && y==18) || (span==30 && y==17))) return false;
        for (int p=0;p<tiles;++p) if (col(p)>=span || row(p)>=y) w.rock[p]=1;
    }
    w.reveal(); w.settle();
    if (!w.safe()) return false;
    out=std::move(w);
    return true;
}
bool load(const fs::path& file,World& w) {
    auto size=fs::file_size(file);
    if (size>256*1024 || !size) return false;
    std::string bytes(std::size_t(size),'\0');
    std::ifstream in(file,std::ios::binary);
    return in.read(bytes.data(),std::streamsize(size)) && parse(bytes,w);
}
}
bool readMap(const fs::path& file,World& w) {
    try { return file.extension()==".map" && load(file,w); }
    catch (...) { return false; }
}
bool writeMap(const fs::path& file,const World& w) {
    try {
        if (file.extension()!=".map" || !w.light.validAt(w.ticks)) return false;
        const auto data=layout(w);
        World test;
        if (!parse(data,test) || layout(test)!=data) return false;
        auto tmp=file,old=file;
        tmp+=".new"; old+=".bak";
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        out<<data; out.close();
        if (!out || !load(tmp,test) || layout(test)!=data) return false;
        if (fs::exists(file)) fs::copy_file(file,old,fs::copy_options::overwrite_existing);
        fs::rename(tmp,file);
        return true;
    } catch (...) { return false; }
}
}
