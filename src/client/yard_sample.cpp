#include "yard_sample.hpp"
#include "relight.hpp"
#include "sound_bank.hpp"
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include <span>
#include <future>
#include <sstream>
#ifdef _MSC_VER
#include <execution>
#endif
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <compressapi.h>
#endif

namespace wi::basin::ui {
namespace {
using std::string;
using std::vector;
using F=SurfaceFrame;
void need(bool ok,const string& what) {
    if (!ok) throw std::runtime_error((Relight::yardC? "R1-C: ":"R1-B: ")+what);
}

// The verified yard selects a complete study. Never guess a cohort from filenames.
// Check the entire archive before interpreting even the first length.
// A re-export, mixed channels, an incomplete ZIP or the reference bank
// must all fail closed. The normal game doesn't touch this file.
struct Specimen { const char* asset;std::size_t size;std::string_view sha; };
constexpr Specimen sites[]{
    {"Generator-T69",1586449,"021f94c8745df5af852ec6b77a185e9ef55e548fa6cd9645838ad2ca0b6c90fa"},
    {"Barracks-T65",2278688,"904e7f967e764dc0f7d364f785c9a05f3340f4f6574a27f4d682d602cb190cff"},
    {"WarFactory-T34",5236879,"a144e132b0e6383628fb485e850d86f1c40b9792fb2aa0e5ec86535e46fe21c5"}
};
constexpr Specimen approvedSites[]{
    {"Generator-T01",1554997,"93fc76220da64a15147b3754a71a71ae4b65dfcae46260a90688565293ba77f2"},
    {"Barracks-T01",2167510,"70e8bd1a202fa7de7afe0b7202e94963ae19a37f301424f9013b147ce1292df9"},
    {"WarFactory-T01",5228513,"183ca0c1e8f1c6295b3788ee8ca3af877e35b211845939f0e5a3bc23ea4a4b15"}
};
constexpr Specimen integratedSites[]{
    {"Generator-T04",1555052,"b5f036b249569260fb8f376acbaca2ed184c1f02cfb58d03dae7ba96ebed58d7"},
    {"Barracks-T04",2167673,"3c4e8d04921f00781306816e444892be7951084bd9851966af33b6b91c353f94"},
    {"WarFactory-T04",5308401,"e685c23b6c6bcb77bf1eb978ef01e71ca2dc3d935b9f2ae3a1122daad6d37a90"}
};
constexpr Specimen fieldSites[]{
    {"Generator-T06",1555051,"4aba03855ad1b35246e066beb1320a53c16943ec31275d211c9afc566088744f"},
    {"Barracks-T06",2167672,"47e5e210fdac1445d643208bf9372820953856c3a96f8ea197c1b056d7245aa4"},
    {"WarFactory-T06",5308399,"43bca46f10ce087b2c7b2842debd74b043a2c303e7d3eb5e6f2230b24272bcc0"}
};
constexpr Specimen latestSites[]{
    {"Generator-T10",1555052,"324e5a8eb8d4f08414c1a9daefac7083f59ba43ebbb24f0f3c5b869946c0b636"},
    {"Barracks-T10",2159031,"e0cd93c1328d6574cf684ccb503b9badc7b318cd1969da81ffb07334764e3078"},
    {"WarFactory-T10",5307625,"6b22bdd502676d1bd4d960830864bc8d27a0fb0e4d6e647c4e90e0f77521633a"}
};
constexpr Specimen assemblyFiles[]{
    {"ConstructionYard-T10",1862793,"75b4da739f0b11f33543ba560e551cb629af727c1e9ab02bee6fc77966c30a45"},
    {"Generator-T10",1435472,"6c614fce50bd93b0fa7400614d90894d3f38d2ed5201d4c25149f06b309e4e72"},
    {"Barracks-T10",2076036,"4369178973787327b7416e3770487e77f0722a7f5e40eb2cc37339cb6fe86c34"},
    {"WarFactory-T10",4373455,"48fadf7e901894767746ccc61729366641ad794316816ea13ff22b720f9e4a90"}
};
struct Study {
    Specimen yard;
    const char* version;
    const Specimen* stations;
    const char* versions;
    std::string_view catalog{};
    SunPath sunPath=SunPath::original;
    bool integrated() const {return !catalog.empty() && stations!=approvedSites;}
};
constexpr Study studies[]{
    {{"ConstructionYard-T10",43642470,"ccf2bce9dfffb20ba213d6089c6b600b3cc81b8870e68c0e25fa727be912600f"},"T10",latestSites,"T10 T10 T10 T10",
        "8f9663c65a46a5444eb84492b159974bb0f7b231486ed33ff371cc5c0fee79df",SunPath::northUp},
    {{"ConstructionYard-T06",43642423,"bf94788c35252da60ea2c607b582e9f979ec6247232001e183d1a23ace34c12b"},"T06",fieldSites,"T06 T06 T06 T06",
        "bddfa68669bf8c4a41cb143fca6dc54e8a354ab47d34a6311b9712d3f974871c",SunPath::northUp},
    {{"ConstructionYard-T04",43637854,"652aa1ad463a2d97d4653a09cdfd6739e029050b3ce89e105e269803811946de"},"T04",integratedSites,"T04 T04 T04 T04",
        "2c8007754213c176a14e6f15dc88c6a0f29f762346c0917446ef3943d37e75b2"},
    {{"ConstructionYard-T69",41084167,"70a0fa4172b89f0f4772ec2e39b5077104b84dedef00475f0afeda9b973bc2d9"},"T69",nullptr,""},
    {{"ConstructionYard-T71",43352417,"0063d5dbf084f7e031ac07e009fa7c1bc2b1ab0274f315f768532be97a2a0335"},"T71",sites,"T71 T69 T65 T34"},
    {{"ConstructionYard-T01",43516767,"34dbffd32ec7c67c0ccc6b26bc11cc84f8a11ef79876bab5731723ae52d685bd"},"T01",approvedSites,"T01 T01 T01 T01",
        "bb7c70ddfc61b3c1b72219fd4240fd0c4635702f34fe01d8ed3d94c10c9b7ac6"}
};

string archiveDigest(string& bytes) {
#ifdef _WIN32
    unsigned char digest[32]{};
    BCRYPT_ALG_HANDLE api{};
    need(BCryptOpenAlgorithmProvider(&api,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0,"SHA-256 unavailable");
    const auto rc=BCryptHash(api,nullptr,0,reinterpret_cast<PUCHAR>(bytes.data()),ULONG(bytes.size()),digest,32);
    BCryptCloseAlgorithmProvider(api,0);
    need(!rc,"SHA-256 failed");
    constexpr char hex[]="0123456789abcdef";
    string hash;
    for (auto value:digest) {hash+=hex[value>>4];hash+=hex[value&15];}
    return hash;
#else
    (void)bytes;
    need(false,"the locked study requires the Windows build");
    return {};
#endif
}

// Narrow reader for the canonical, unescaped R1-A index. Strings and
// numbers refer to the verified index buffer until construction completes.
struct Node {
    std::string_view value;
    std::map<string,Node,std::less<>> fields;
    vector<Node> elements;
    const Node& at(std::string_view key) const {
        const auto it=fields.find(key);
        if (it==fields.end()) need(false,"missing "+string(key));
        return it->second;
    }
    const Node& operator[](std::size_t i) const {return elements.at(i);}
    float number() const {
        float n{};
        const auto end=value.data()+value.size();
        auto [p,err]=std::from_chars(value.data(),end,n);
        need(err==std::errc{} && p==end && std::isfinite(n),"number");
        return n;
    }
    int integer() const {return int(number());}
};
struct Reader {
    std::string_view text;
    std::size_t pos=0;
    bool take(char c) {
        if (text.at(pos)!=c) return false;
        ++pos;return true;
    }
    std::string_view token() {
        const bool quote=take('"');
        const auto start=pos;
        pos=quote?text.find('"',pos):text.find_first_of(",]}",pos);
        need(pos!=text.npos,"index token");
        auto s=text.substr(start,pos-start);
        if (quote) ++pos;
        return s;
    }
    Node parse(int depth=0) {
        need(depth<32,"index nesting");
        Node n;
        if (take('{')) {
            if (!take('}')) {
                do {
                    string key(token());
                    need(take(':'),"index key");
                    need(n.fields.emplace(key,parse(depth+1)).second,"duplicate key");
                } while (take(','));
                need(take('}'),"object");
            }
        } else if (take('[')) {
            if (!take(']')) {
                do n.elements.push_back(parse(depth+1)); while (take(','));
                need(take(']'),"array");
            }
        } else n.value=token();
        return n;
    }
};
struct Bank {
    struct Entry {std::size_t offset,packed,full;};
    string data,index;
    std::map<string,Entry> entries;
    Node root;
    const Study* study=nullptr;
    explicit Bank(const std::filesystem::path& file,const Specimen* site=nullptr) {
        std::ifstream in(file,std::ios::binary|std::ios::ate);
        need(bool(in),site?string("missing ")+site->asset:"missing assets/r1b/yard.r1a");
        const auto length=std::streamoff(in.tellg());
        if (site) need(length==std::streamoff(site->size),string(site->asset)+" wrong size or version");
        else {
            bool known=false;
            for (const auto& item:studies) known|=length==std::streamoff(item.yard.size);
            need(known,"wrong size or version of assets/r1b/yard.r1a");
        }
        data.resize(std::size_t(length));
        need(bool(in.seekg(0).read(data.data(),std::streamsize(data.size()))),"short read");
        const auto hash=archiveDigest(data);
        if (site) need(hash==site->sha,string(site->asset)+" different version or corrupt channels");
        else {
            for (const auto& item:studies)
                if (item.yard.size==data.size() && item.yard.sha==hash) study=&item;
            need(study!=nullptr,"different version or corrupt channels in assets/r1b/yard.r1a");
        }
        auto word=[&](std::size_t i,int count=4) {
            unsigned n=0;
            for (int j=0;j<count;++j) n|=unsigned(Uint8(data.at(i+j)))<<(j*8);
            return n;
        };
        std::size_t i=0;
        while (word(i)==0x04034b50) {
            const auto len=word(i+26,2);
            Entry e{i+30+len+word(i+28,2),word(i+18),word(i+22)};
            need(word(i+6,2)==0 && word(i+8,2)==8 && e.offset+e.packed<=data.size() &&
                 e.full<=64u<<20 && entries.emplace(data.substr(i+30,len),e).second,"ZIP entry");
            i=e.offset+e.packed;
        }
        need(word(i)==0x02014b50,"ZIP directory");
        index=decode("index.json");
        Reader r{index};
        root=r.parse();
        need(r.pos==index.size() && root.at("asset").value==
             (site?site->asset:study->yard.asset) &&
             root.at("format").value=="r1a.study.1" && root.at("part").value=="yard","study version");
    }
    string decode(const string& key) const {
        const auto& x=entries.at(key);
        return wi::ui::inflate(data.substr(x.offset,x.packed),x.full);
    }
    template<class T> vector<T> read(const string& name,std::string_view dtype,int width=0) const {
        auto& d=root.at("arrays").at(name);
        auto& shape=d.at("shape");
        int n=1;
        for (const auto& item:shape.elements) n*=item.integer();
        need(n>0 && d.at("dtype").value==dtype && (!width || (shape[0].integer()==width && n==width*width)),name);
        const int scalar=dtype.back()-'0';
        need((n*scalar)%sizeof(T)==0,name);
        n=int(n*scalar/sizeof(T));
        vector<T> result(n);
        if (d.fields.contains("zero")) return result;
        auto bytes=decode(string(d.at("sha256").value));
        if (!d.fields.contains("box")) {
            need(bytes.size()==sizeof(T)*n,name);
            std::memcpy(result.data(),bytes.data(),bytes.size());
        } else {
            const auto& b=d.at("box");
            const int x=b[0].integer(),y=b[1].integer(),w=b[2].integer()-x,h=b[3].integer()-y;
            need(x>=0 && y>=0 && w>0 && h>0 && x+w<=width && y+h<=width && sizeof(T)*w*h==bytes.size(),name);
            for (int j=0;j<h;++j) std::memcpy(&result[(y+j)*width+x],bytes.data()+j*w*sizeof(T),w*sizeof(T));
        }
        return result;
    }
};
float half(Uint16 h) {
    const auto a=h&32767u;
    const float v=a<1024?a*0x1p-24f:std::bit_cast<float>((a<<13)+(112u<<23));
    return h&32768?-v:v;
}
struct V {
    float x,y,z;
    V operator+(V b) const {return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b) const {return {x-b.x,y-b.y,z-b.z};}
    V operator*(float s) const {return {x*s,y*s,z*s};}
    float dot(V b) const {return x*b.x+y*b.y+z*b.z;}
    V cross(V b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    V unit() const {return *this*(1/std::sqrt(std::max(.0000001f,dot(*this))));}
};
V vec(const Node& n) {return {n[0].number(),n[1].number(),n[2].number()};}
struct Matrix {
    float m[3][4];
    V row(int i) const {return {m[i][0],m[i][1],m[i][2]};}
    V point(V p) const {return {row(0).dot(p)+m[0][3],row(1).dot(p)+m[1][3],row(2).dot(p)+m[2][3]};}
};
struct Transform {
    Matrix matrix;
    V nx,ny,nz;
    void set(Matrix a) {
        matrix=a;
        const V x=a.row(0),y=a.row(1),z=a.row(2);
        const float det=x.dot(y.cross(z));
        need(std::abs(det)>1e-14f,"singular rig");
        const float sign=det<0?-1.f:1.f;
        nx=y.cross(z)*sign;ny=z.cross(x)*sign;nz=x.cross(y)*sign;
    }
    V normal(V p) const {return V{nx.dot(p),ny.dot(p),nz.dot(p)}.unit();}
};
Uint8 byte(float f) {return Uint8(std::clamp(f,0.f,1.f)*255.f+.5f);}
SDL_Color rgb(V c,Uint8 a,float scale=1) {
    return {byte(std::sqrt(c.x*scale)),byte(std::sqrt(c.y*scale)),byte(std::sqrt(c.z*scale)),a};
}
struct Finish {SDL_Color paint,orm,glow;};
struct Lamp {
    F::Socket s{};
    F::Emitter source{};
    explicit Lamp(const Node& lamp) {
        const auto p=vec(lamp.at("relative")),c=vec(lamp.at("color"));
        const auto g=lamp.at("group").value;
        const int group=g=="powered"?0:g=="grid"?1:g=="beacon"?2:g=="entrance"?3:4;
        need(group!=4 || g=="weld","unknown circuit");
        s={p.x,p.y,p.z,lamp.at("radius").number(),c.x,c.y,c.z,lamp.at("gain").number(),group,lamp.at("ground").value=="true"};
        if (group==4) {
            const auto dir=vec(lamp.at("direction"));
            source={4,p.x,p.y,p.z,dir.x,dir.y,dir.z,lamp.at("particleGain").number()};
        }
    }
};
struct Tri {Uint32 i,j,k;};
struct Vertex {V pos,normal;float height;};
static_assert(sizeof(Tri)==12 && sizeof(V)==12 && sizeof(Matrix)==48);

// Rasterize in canvas space for visibility and in the ground plane for
// the shared sun projection. The two planes have different origins.
// With MSVC the standard parallel backend uses the system worker pool.
// Only disjoint CPU memory is touched here. SDL stays on the render thread.
template<class Fn> void distribute(bool parallel,Fn fn) {
    constexpr std::array<int,9> bands{0,1,2,3,4,5,6,7,8};
#ifdef _MSC_VER
    if (parallel) {
        std::for_each(std::execution::par,bands.begin(),bands.end(),fn);
        return;
    }
#else
    (void)parallel;
#endif
    for (int i:bands) fn(i);
}
template<class Fn> void raster(V a,V b,V c,int n,Fn pixel,int first=0,int rowEnd=0) {
    const V u=b-a,v=c-a;
    const float d=u.x*v.y-u.y*v.x;
    if (std::abs(d)<.0001f) return;
    const int x0=std::max(0,int(std::min({a.x,b.x,c.x}))),y0=std::max(0,int(std::min({a.y,b.y,c.y})));
    const int x1=std::min(n-1,int(std::max({a.x,b.x,c.x}))),y1=std::min(n-1,int(std::max({a.y,b.y,c.y})));
    const int begin=std::max(first,y0),end=rowEnd?std::min(rowEnd-1,y1):y1;
    const float inv=1/d;
    const auto scan=[&](int y,int left,int right) {
        for (int x=left;x<=right;++x) {
            const float dx=x+.5f-a.x,dy=y+.5f-a.y;
            const float s=(dx*v.y-dy*v.x)*inv,t=(dy*u.x-dx*u.y)*inv;
            if (s>=0 && t>=0 && s+t<=1) pixel(x,y,s,t,a.z+s*u.z+t*v.z);
        }
    };
    // Thin diagonal arms and cables span large, mostly empty rectangles.
    // Bound the scanline conservatively and keep the original pixel test,
    // including along horizontal and shared edges.
    if (x1-x0<10 || y1-y0<3) {
        for (int y=begin;y<=end;++y) scan(y,x0,x1);
        return;
    }
    V lo=a,mid=b,hi=c;
    if (lo.y>mid.y) std::swap(lo,mid);
    if (mid.y>hi.y) std::swap(mid,hi);
    if (lo.y>mid.y) std::swap(lo,mid);
    const auto slope=[](V p,V q) {return q.y==p.y?0.f:(q.x-p.x)/(q.y-p.y);};
    const float whole=slope(lo,hi),top=slope(lo,mid),bottom=slope(mid,hi);
    for (int y=begin;y<=end;++y) {
        const float yc=y+.5f;
        if (yc<lo.y || yc>hi.y) continue;
        const float l=lo.x+(yc-lo.y)*whole;
        const float r=yc<mid.y?lo.x+(yc-lo.y)*top:mid.x+(yc-mid.y)*bottom;
        scan(y,std::max(x0,int(std::min(l,r))-1),std::min(x1,int(std::max(l,r))+1));
    }
}
constexpr float lift=.61566148f,down=.78801075f;
struct Camera {
    V right,away;
    float scale,cx,cy,span,bias=.033f;
    V normal(V v) const {return {right.dot(v),-away.dot(v),v.z};}
    float height(float z) const {return std::max(0.f,(z+bias)*scale*span);}
    V project(V p,float n) const {
        const float y=away.dot(p);
        return {(cx+right.dot(p)*scale)*n,(cy-(down*y+lift*p.z)*scale)*n,lift*y-down*p.z};
    }
    V foot(V p,const F& f,int side) const {
        return {side*.5f+(cx-f.ax/f.n+right.dot(p)*scale)*span,
                side*.5f+(cy-f.ay/f.n-down*away.dot(p)*scale)*span,height(p.z)};
    }
};
SDL_Color nh(V n,float elevation) {
    return {byte(.5f+.5f*n.x),byte(.5f+.5f*n.y),byte(.5f+.5f*n.z),byte(elevation/64)};
}
struct Spot {int x,y;SDL_Color light;V linear;};
struct Patch {
    int group;
    float x,y,gain;
    vector<Spot> points;
    int left,top,right,bottom;
};
struct Layer {
    F base;
    vector<float> depth;
    vector<Patch> patches;
    vector<std::pair<int,Uint8>> header;
};
// Contiguous source ranges only. Never reorder coincident edges or move
// a fan across a work triangle. A stamp contains no lighting or actor state.
struct Slice {
    std::size_t begin=0,end=0,first=0,last=0;
};
struct Stamp {
    // A 1024² tier needs 20 bits. Preserve full precision for Z and
    // the authored normal while sharing the index word with the finish.
    struct Pixel {
        unsigned x:10,y:10,material:12;
        float z;
        SDL_Color normal;
    };
    static_assert(sizeof(Pixel)==12);
    std::array<vector<Pixel>,9> parts;
    YardSample::Changes bounds{};
    struct Shadow { Uint16 cell; Uint8 vertex,face; };
    vector<Shadow> shadow;
    bool ready=false,declined=false;
    std::size_t bytes() const {
        auto size=shadow.capacity()*sizeof(Shadow);
        for (const auto& band:parts) size+=band.capacity()*sizeof(Pixel);
        return size;
    }
};
struct Stamps {
    Stamp parked,idle;
    std::array<Stamp,60> rotors;
    std::map<int,Stamp> doors;
};
struct Track {
    vector<Uint16> objects;
    vector<Matrix> poses;
    void load(const Bank& b,const string& prefix,int ticks) {
        objects=b.read<Uint16>(prefix+"/objects","<u2");
        poses=b.read<Matrix>(prefix+"/matrices","<f4");
        need(poses.size()==ticks*objects.size(),prefix+" track");
    }
    void apply(vector<Transform>& t,int tick) const {
        for (std::size_t i=0;i<objects.size();++i) t.at(objects[i]).set(poses.at(tick*objects.size()+i));
    }
};
}

struct YardSample::Data {
    Camera camera{};
    Track work,fan;
    vector<V> pos,norm;
    vector<Uint16> object,material;
    vector<Tri> faces;
    vector<Finish> finishes;
    vector<Transform> transforms;
    vector<Vertex> projected;
    vector<V> feet;
    std::array<vector<Tri>,9> strips;
    std::array<vector<Uint8>,9> tops;
    vector<float> depth;
    vector<float> beacon,entrance;
    vector<vector<Lamp>> rig;
    std::map<int,Lamp> arcs;
    Layer layers[3];
    vector<V> response; // Reuse only the small rectangle around the active torch.

    // Identify the invariant prefix from the actual matrices in the locked
    // work loop. If packing changes, the whole-mesh path remains valid.
    Slice parked,rotors;
    std::array<Stamps,3> cache;
    // A crane follows paid work, whereas fans follow elapsed time. Retain
    // geometry only, never team colour, power, arc response or the final image.
    struct CachedPose { Stamp stamp; std::list<int>::iterator age; };
    std::map<int,CachedPose> poses;
    std::list<int> recent;
    std::size_t poseBytes=0;
    static constexpr std::size_t poseBudget=16u*1024*1024;
    void trimPoses() {
        while (poseBytes+cachedBytes>poseBudget && !recent.empty()) {
            auto oldest=poses.find(recent.back());
            poseBytes-=oldest->second.stamp.bytes();
            poses.erase(oldest);
            recent.pop_back();
        }
    }
    vector<int> seen;
    std::size_t cachedBytes=0;
    int holdFirst=0,holdLast=-1;
    vector<int> doorKey;
    bool independent=false;

    // Specialist banks are packed in submission order: doors, then fans.
    // Reuse a door only for byte-identical transforms of every leaf. Never
    // combine the two clocks into a Cartesian product of complete atlases.
    void splitSite() {
        vector<bool> blade(transforms.size());
        for (auto j:fan.objects) blade.at(j)=true;
        const auto vert=std::find_if(object.begin(),object.end(),[&](auto j){return blade.at(j);});
        const auto tail=std::size_t(vert-object.begin());
        for (auto j=vert;j!=object.end();++j) need(blade.at(*j),"fan layout");
        std::size_t face=0;
        while (face<faces.size() && faces[face].i<tail) ++face;
        for (std::size_t i=0;i<faces.size();++i) {
            const auto& t=faces[i];
            for (auto j:{t.i,t.j,t.k})
                need(j<object.size() && (j<tail)==(i<face),"split triangle");
        }
        rotors={tail,object.size(),face,faces.size()};
        const auto count=work.objects.size();
        for (std::size_t i=0;i<rig.size();++i) {
            std::size_t j=0;
            for (;j<i;++j) {
                std::size_t k=0;
                while (k<count && !std::memcmp(work.poses[i*count+k].m,work.poses[j*count+k].m,
                                               sizeof(work.poses.front().m))) ++k;
                if (k==count) break;
            }
            doorKey.push_back(int(j));
        }
        independent=true;
    }
    void partition(const Node& clock) {
        const auto& range=clock.at("work").at("weld");
        const int lo=range[0].integer(),hi=range[1].integer();
        if (lo<0 || hi<=lo || hi>=720) return;
        vector<int> kind(transforms.size());
        for (std::size_t j=0;j<work.objects.size();++j) {
            const auto& m=work.poses[lo*work.objects.size()+j];
            bool still=true;
            for (int k=lo+1;k<=hi && still;++k)
                still=std::memcmp(m.m,work.poses[k*work.objects.size()+j].m,sizeof(m.m))==0;
            if (still) kind.at(work.objects[j])=1;
        }
        for (auto j:fan.objects) kind.at(j)=2;
        std::size_t front=0,back=object.size();
        while (front<back && kind.at(object[front])==1) ++front;
        while (back>front && kind.at(object[back-1])==2) --back;
        if (!front || back==object.size()) return;
        std::size_t left=0,right=faces.size();
        while (left<right && faces[left].i<front) ++left;
        while (right>left && faces[right-1].i>=back) --right;
        const auto inside=[](std::size_t i,std::size_t a,std::size_t b) {
            return i<a?0:(i<b?1:2);
        };
        for (std::size_t i=0;i<faces.size();++i) {
            const auto& t=faces[i];
            for (auto vertex:{t.i,t.j,t.k})
                if (inside(vertex,front,back)!=inside(i,left,right)) return;
        }
        parked={0,front,0,left};
        rotors={back,object.size(),right,faces.size()};
        holdFirst=lo;holdLast=hi;
    }

    static void shadow(F& f,const Camera& cam,vector<V> points,const vector<Tri>& tris) {
        const int n=int(std::ceil(f.span));
        f.columns.resize(n*n);
        for (auto& p:points) p=cam.foot(p,f,n);
        for (auto tr:tris) raster(points[tr.i],points[tr.j],points[tr.k],n,[&](int x,int y,float,float,float z) {
            auto& cell=f.columns[y*n+x];
            const auto low=Uint8(std::floor(z)),high=Uint8(std::ceil(z));
            if (!cell.high || low<cell.low) cell.low=low;
            cell.high=std::max(cell.high,high);
        });
    }
    // The study uses sparse isolated local responses only. Never composite
    // a daylight beauty pass, or a captured crane silhouette, onto the game.
    void patch(const Bank& b,Layer& layer,int tick,const string& lamp,F::Socket origin) {
        const int n=layer.base.n;
        const auto prefix=std::to_string(n)+"/local/Night/"+std::to_string(tick)+"/"+lamp+"/";
        vector<V> sum(n*n);
        for (string part:{"Surface","Floor","Lens","Glow"}) {
            auto r=b.read<Uint16>(prefix+part+".R","<f2",n);
            auto g=b.read<Uint16>(prefix+part+".G","<f2",n);
            auto blue=b.read<Uint16>(prefix+part+".B","<f2",n);
            for (int j=0;j<n*n;++j) sum[j]=sum[j]+V{half(r[j]),half(g[j]),half(blue[j])};
        }
        auto& patch=layer.patches.emplace_back(Patch{origin.group,origin.x,origin.y,origin.gain,{},n,n,0,0});
        for (int j=0;j<n*n;++j) {
            const V s=sum[j];
            if (s.x+s.y+s.z<=.0005f) continue;
            const int x=j%n,y=j/n;
            patch.points.push_back({x,y,rgb(s,Uint8(origin.group),.4f),s});
            patch.left=std::min(patch.left,x); patch.right=std::max(patch.right,x+1);
            patch.top=std::min(patch.top,y); patch.bottom=std::max(patch.bottom,y+1);
        }
        if (origin.group==4) need(origin.gain>0 && !patch.points.empty(),"empty weld calibration");
    }

    static void bindReturn(const Bank& b,F& f) {
        const int n=f.n;
        const auto key=std::to_string(n)+"/return";
        if (!b.root.at("arrays").fields.contains(key)) return;
        const auto band=b.read<SDL_Color>(key,"|u1");
        need(band.size()==std::size_t(n*n),"first bounce extent");
        for (int i=0;i<n*n;++i) {
            const int j=i+(i/n)*n;
            auto& e=f.atlas[j+2*n*n+n];
            if (!f.atlas[j].a || e.a || e.r || e.g || e.b) continue;
            const auto p=band[i];
            if (p.r || p.g || p.b || p.a)
                e={Uint8((int(p.r)+p.b+1)/2),p.g,p.a,31};
        }
    }
    void loadShell(const Bank& b,const Node& view,Layer& layer,bool authored) {
        auto& f=layer.base;
        f.n=view.at("size").integer();
        const int n=f.n;
        f.cols=f.rows=4;f.rect={0,0,n,n};f.span=camera.span;f.maxZ=64;
        f.ax=view.at("anchor")[0].number();f.ay=view.at("anchor")[1].number();
        const string stem=std::to_string(n)+"/shell/";
        auto get=[&](const string& name){return b.read<Uint16>(stem+name,"<f2",n);};
        const auto alpha=get("Coverage"),z=get("World.Z"),d=get("Depth"),team=get("Team");
        const auto r=get("BaseColor.R"),g=get("BaseColor.G"),blue=get("BaseColor.B");
        const auto x=get("Normal.X"),y=get("Normal.Y"),nz=get("Normal.Z");
        const auto sky=get("Occlusion.Sky"),rough=get("Roughness"),metal=get("Metalness");
        const auto er=get("Emission.R"),eg=get("Emission.G"),eb=get("Emission.B");
        const auto group=b.read<Uint8>(stem+"Lamp.ID","|u1",n);
        layer.depth.resize(n*n);
        f.atlas.resize(4*n*n);
        for (int i=0;i<n*n;++i) {
            layer.depth[i]=half(alpha[i])>.5f?half(d[i]):10000.f;
            if (!alpha[i]) continue;
            const int j=i+n*(i/n);
            f.atlas[j]=rgb({half(r[i]),half(g[i]),half(blue[i])},byte(half(alpha[i])));
            f.atlas[j+n]=nh(camera.normal({half(x[i]),half(y[i]),half(nz[i])}),camera.height(half(z[i])));
            f.atlas[j+2*n*n]={byte(half(sky[i])),byte(half(rough[i])),byte(half(metal[i])),byte(half(team[i]))};
            f.atlas[j+2*n*n+n]=rgb({half(er[i]),half(eg[i]),half(eb[i])},group[i]);
        }
        bindReturn(b,f);
        const auto& rigData=b.root.at("metadata").at("rig");
        for (const auto& s:rigData.at("static").elements) f.sockets.push_back(Lamp(s).s);
        for (const auto& vent:rigData.at("vents").elements) {
            const auto p=vec(vent.at("relative")),v=vec(vent.at("direction"));
            f.emitters.push_back({1,p.x,p.y,p.z,v.x,v.y,v.z,vent.at("gain").number()});
        }
        if (!authored) return;
        patch(b,layer,394,"Entrance",f.sockets.front());
        patch(b,layer,394,"Beacon",rig.at(394).at(1).s);
        for (int tick:{367,394,447}) patch(b,layer,tick,"Weld",arcs.at(tick).s);
    }
    // Reuse the exact material atlas, depth rasterizer, shadow projection
    // and draw-time light gates from the yard. No beauty frames on disk.
    void loadSite(const Bank& b,const Node& m,const Node& sockets,bool debris) {
        const int cells=m.at("body")[0].integer();
        camera.bias=0;
        if (!debris) {
            const auto& obj=m.at("mesh");
            if (obj.at("work").integer()) work.load(b,"work",obj.at("work").integer());
            if (obj.at("fan").value=="true") fan.load(b,"fan",60);
            rig.resize(std::max<std::size_t>(1,obj.at("work").integer()));
        }
        const int side=int(std::ceil(camera.span));
        const auto high=b.read<Uint8>("column","|u1",side);
        for (int i=0;i<3;++i) {
            auto& layer=layers[i];
            auto& f=layer.base;
            const auto& tierView=m.at("views")[i];
            const int n=f.n=tierView.at("size").integer();
            need(n==(64*cells<<i),"site tier");
            f.cols=f.rows=cells;f.rect={0,0,n,n};f.span=camera.span;f.maxZ=64;
            f.ax=tierView.at("anchor")[0].number();f.ay=tierView.at("anchor")[1].number();
            const auto stem=std::to_string(n);
            f.atlas=b.read<SDL_Color>(stem+"/atlas","|u1");
            need(f.atlas.size()==std::size_t(4*n*n),"atlas extent");
            if (debris) bindReturn(b,f);
            if (!debris && cells==4 && b.root.at("arrays").fields.contains(stem+"/header")) {
                const auto groups=b.read<Uint8>(stem+"/header","|u1",n);
                for (int j=0;j<n*n;++j) {
                    const bool header=f.atlas[j+(j/n)*n+2*n*n+n].a==11;
                    need(header ? (groups[j]==13 || groups[j]==14) : groups[j]==0,"header source");
                    if (header) layer.header.emplace_back(j,groups[j]);
                }
            } else if (cells==4) {
                // Restore the original warm lenses when a job finishes.
                // Split the four header positions along the projected rail.
                int left=n,right=0;
                for (int j=0;j<n*n;++j) if (f.atlas[j+(j/n)*n+2*n*n+n].a==11) {
                    left=std::min(left,j%n);right=std::max(right,j%n);
                }
                for (int j=0;j<n*n;++j) if (f.atlas[j+(j/n)*n+2*n*n+n].a==11) {
                    const int slot=4*(j%n-left)/(right-left+1);
                    layer.header.emplace_back(j,Uint8(13+slot%2));
                }
            }
            layer.depth=b.read<float>(stem+"/depth","<f4",n);
            f.columns.reserve(high.size());
            for (auto z:high) f.columns.push_back({0,z});
            for (const auto& s:sockets.at("lamps").elements) {
                auto p=vec(s.at("relative")),c=vec(s.at("color"));
                const int group=s.at("group").integer();
                need(group>=0 && group<32,"lamp group");
                f.sockets.push_back({p.x,p.y,p.z,s.at("radius").number(),c.x,c.y,c.z,
                                     s.at("gain").number(),group,s.at("ground").value=="true"});
            }
            for (const auto& vent:sockets.at("vents").elements) {
                const auto p=vec(vent.at("relative"));
                f.emitters.push_back({vent.at("production").value=="true"?0:1,p.x,p.y,p.z,0,0,1,vent.at("gain").number()});
            }
            for (const auto& pt:sockets.at("thresholds").elements)
                f.thresholds.push_back({pt[0].number(),pt[1].number()});
        }
    }
    explicit Data(const Bank& b,bool site=false,bool variant=false,bool debris=false) {
        const auto& m=b.root.at("metadata");
        const auto& sockets=m.at("rig");
        const auto& basis=sockets.at("basis");
        const auto& p=m.at("projection");
        const float canvas=m.at("canvas").number();
        camera={{basis[0].number(),basis[1].number(),0},{basis[2].number(),basis[3].number(),0},
                std::hypot(p[0][0].number(),p[0][1].number())/canvas,
                p[0][3].number()/canvas,p[1][3].number()/canvas,m.at("span").number()};
        if (variant) for (const auto& fx:m.at("effects").elements) {
            const auto q=vec(fx.at("point"));
            for (auto& layer:layers)
                layer.base.emitters.push_back({fx.at("kind").integer(),q.x,q.y,q.z,0,0,1,fx.at("gain").number()});
        }
        if (debris) {loadSite(b,m,sockets,true);return;}
        for (auto& f:m.at("mesh").at("materials").elements) {
            finishes.push_back({rgb(vec(f.at("rgb")),255),
                {223,byte(f.at("roughness").number()),byte(f.at("metallic").number()),byte(f.at("paint").number())},
                rgb(vec(f.at("em")),Uint8(f.at("group").integer()))});
        }
        transforms.resize(m.at("mesh").at("objects").elements.size());
        pos=b.read<V>("mesh/position","<f4");norm=b.read<V>("mesh/normal","<f4");
        object=b.read<Uint16>("mesh/object","<u2");material=b.read<Uint16>("mesh/material","<u2");
        need(material.size()==pos.size() && std::all_of(material.begin(),material.end(),
             [&](auto k){return k<finishes.size();}),"mesh material index");
        faces=b.read<Tri>("mesh/indices","<u4");
        projected.resize(pos.size());
        if (site) {loadSite(b,m,sockets,false);splitSite();return;}
        const auto& clock=m.at("clock");
        for (auto& x:clock.at("beacon").at("curve").elements) beacon.push_back(x.number());
        for (auto& x:clock.at("entrance").at("curve").elements) entrance.push_back(x.number());
        for (const auto& pose:sockets.at("rig").elements) {
            auto& lights=rig.emplace_back();
            for (const auto& s:pose.elements) lights.emplace_back(s);
        }
        for (const auto& [tick,s]:sockets.at("arc").fields) arcs.emplace(std::stoi(tick),Lamp(s));
        need(beacon.size()==60 && entrance.size()==38 && rig.size()==720 && arcs.size()==96,"clock tracks");
        work.load(b,"work",720);fan.load(b,"fan",60);
        partition(clock);
        const auto points=b.read<V>("caster/position","<f4");
        const auto tris=b.read<Tri>("caster/indices","<u4");
        for (int i=0;i<3;++i) loadShell(b,m.at("views")[i],layers[i],!variant);
        shadow(layers[0].base,camera,points,tris);
        for (int i:{1,2}) layers[i].base.columns=layers[0].base.columns;
    }

    // Build the repeating fans for normal playing sizes before the first
    // visible turn. No GPU resources, timer, actor or light state is retained.
    void warmFans() {
        if (fan.objects.empty()) return;
        for (int i:{0,1}) {
            auto& layer=layers[i];
            F scratch=layer.base;
            for (int phase=0;phase<60;++phase) {
                scratch.moving.clear();
                Changes changes{};
                Profile sample{};
                compose(scratch,layer,0,phase,Response::realtime,true,changes,sample);
            }
        }
    }

    void compose(F& f,const Layer& base,int tick,int rotor,Response responseMode,bool solidCasters,Changes& dirty,Profile& profile,bool serial=false) {
        if (rig.empty()) return; // Ruins have no running machinery.
        const int n=f.n;
        const auto expand=[](SDL_Rect& b,int x,int y) {
            if (!b.w) {b={x,y,1,1};return;}
            const int right=std::max(b.x+b.w,x+1),bottom=std::max(b.y+b.h,y+1);
            b.x=std::min(b.x,x);b.y=std::min(b.y,y);
            b.w=right-b.x;b.h=bottom-b.y;
        };
        const auto mark=[&](int x,int y) {expand(dirty.emission[3*y/n],x,y);};
        const auto include=[&](SDL_Rect& dst,const SDL_Rect& src) {
            if (!src.w) return;
            expand(dst,src.x,src.y);
            expand(dst,src.x+src.w-1,src.y+src.h-1);
        };
        const auto& lamps=rig.at(tick);
        for (const auto& l:lamps) f.sockets.push_back(l.s);
        auto weld=arcs.find(tick);
        if (weld!=arcs.end()) {
            f.sockets.push_back(weld->second.s);
            f.emitters.push_back(weld->second.source);
        }
        work.apply(transforms,tick);
        fan.apply(transforms,rotor);
        const bool parallel=Relight::yardC && !serial;
        const bool compact=n<=1024 && finishes.size()<=4096;
        depth=base.depth;
        const int side=int(std::ceil(f.span));
        vector<Uint8> heights(side*side);
        const auto paint=[&](Slice part,Stamp* save) {
            const bool againstParked=save && !independent && parked.end && part.begin==parked.end &&
                                      part.end==rotors.begin;
            const auto& shell=againstParked?depth:base.depth;
            const auto triangles=std::span<const Tri>(faces).subspan(part.first,part.last-part.first);
            const bool solid=solidCasters || save;
            if (solid) feet.resize(pos.size());
            vector<Uint8> scratch;
            if (save) {
                seen.resize(base.depth.size(),-1);
                scratch.resize(side*side);
            }
            auto& high=save?scratch:heights;
            const auto projecting=SDL_GetTicksNS();
            std::array<int,9> minRow{},maxRow{};
            minRow.fill(n-1);
            for (auto& h:tops) h.assign(side*side,0);
            distribute(parallel,[&](int band) {
                auto& local=tops[band];
                int firstY=n-1,lastY=0;
                const auto last=part.begin+(part.end-part.begin)*(band+1)/9;
                for (std::size_t i=part.begin+(part.end-part.begin)*band/9;i<last;++i) {
                    const auto& m=transforms[object[i]];
                    const V p=m.matrix.point(pos[i]);
                    projected[i]={camera.project(p,float(n)),camera.normal(m.normal(norm[i])),camera.height(p.z)};
                    if (save) {
                        const int y=int(projected[i].pos.y);
                        firstY=std::min(firstY,y);lastY=std::max(lastY,y);
                    }
                    const auto q=camera.foot(p,f,side);
                    if (solid) feet[i]=q;
                    const int x=int(q.x),y=int(q.y);
                    if (x>=0 && y>=0 && x<side && y<side && q.z>f.columns[y*side+x].high+1) {
                        auto& h=local[y*side+x];
                        h=std::max(h,Uint8(std::ceil(q.z)));
                    }
                }
                minRow[band]=firstY;maxRow[band]=lastY;
            });
            for (const auto& local:tops) for (int i=0;i<side*side;++i)
                high[i]=std::max(high[i],local[i]);
            const auto shadowStart=SDL_GetTicksNS();
            profile.projectNS+=shadowStart-projecting;
            const auto vertexOnly=save?high:vector<Uint8>{};
            if (solid) {
                // Vertices alone leave holes across the boom and tool platform.
                // Sample the face at its projected height, not a column down to ground.
                // A maximum of integer heights is order independent. Reuse
                // the per-worker projection slabs and keep vertex-only values
                // separate for the comparison path.
                distribute(parallel,[&](int band) {
                    auto& dst=tops[band];
                    const auto end=triangles.size()*(band+1)/9;
                    for (std::size_t i=triangles.size()*band/9;i<end;++i) {
                        const auto& t=triangles[i];
                        const auto a=feet[t.i],b=feet[t.j],c=feet[t.k];
                        if (int(a.x)==int(b.x) && int(a.x)==int(c.x) &&
                            int(a.y)==int(b.y) && int(a.y)==int(c.y)) continue;
                        raster(a,b,c,side,[&](int x,int y,float,float,float z) {
                            const int j=y*side+x;
                            if (z>f.columns[j].high+1) dst[j]=std::max(dst[j],Uint8(std::ceil(z)));
                        });
                    }
                });
                for (const auto& local:tops) for (int i=0;i<side*side;++i)
                    high[i]=std::max(high[i],local[i]);
            }
            if (save) for (int i=0;i<side*side;++i)
                if (high[i]) save->shadow.push_back({Uint16(i),vertexOnly[i],high[i]});
            const auto painting=SDL_GetTicksNS();
            profile.shadowNS+=painting-shadowStart;
            // Preserve source triangle order even on shared edges and depth ties.
            // The reference path rasterizes unsplit triangles for the pixel audit.
            std::array<SDL_Rect,9> changed{},alpha{};
            const auto draw=[&](Tri t,int band,int first,int rowEnd) {
                const auto& mat=finishes[material[t.i]];
                const auto& a=projected[t.i];const auto& b=projected[t.j];const auto& c=projected[t.k];
                raster(a.pos,b.pos,c.pos,n,[&](int x,int y,float u,float v,float z) {
                    const int cell=y*n+x;
                    if (save) {
                        // Build against the immutable shell. A work surface in
                        // front of this fan at one tick may move away later.
                        if (z>=shell[cell]) return;
                        int& location=seen[cell];
                        auto& pixels=save->parts[band];
                        if (location<0) {
                            location=int(pixels.size());
                            pixels.push_back({unsigned(x),unsigned(y),0,z,{}});
                        } else if (z>=pixels[location].z) return;
                        auto& dst=pixels[location];
                        dst.z=z;dst.material=material[t.i];
                        const float w=1-u-v;
                        dst.normal=nh((a.normal*w+b.normal*u+c.normal*v).unit(),a.height*w+b.height*u+c.height*v);
                        return;
                    }
                    auto& old=depth[cell];
                    if (z>=old) return;
                    old=z;
                    expand(changed[band],x,y);
                    if (mat.paint.a!=base.base.atlas[2*y*n+x].a) expand(alpha[band],x,y);
                    const float w=1-u-v;
                    const int i=2*y*n+x;
                    f.atlas[i]=mat.paint;
                    f.atlas[i+n]=nh((a.normal*w+b.normal*u+c.normal*v).unit(),a.height*w+b.height*u+c.height*v);
                    f.atlas[i+2*n*n]=mat.orm;
                    f.atlas[i+2*n*n+n]=mat.glow;
                },first,rowEnd);
            };
            if (!parallel) {
                for (auto t:triangles) draw(t,0,0,0);
            } else {
                // The narrow working arm may occupy just two full-canvas
                // bands. Distribute its actual pixel interval instead. For
                // uncached poses retain fixed canvas bands.
                const int top=save?std::max(0,*std::min_element(minRow.begin(),minRow.end())):0;
                const int bottom=save?std::min(n-1,*std::max_element(maxRow.begin(),maxRow.end())):n-1;
                const int rows=bottom-top+1;
                for (auto& strip:strips) strip.clear();
                for (auto t:triangles) {
                    const auto a=projected[t.i].pos.y,b=projected[t.j].pos.y,c=projected[t.k].pos.y;
                    const int lo=std::max(0,int(std::min({a,b,c})));
                    const int hi=std::min(n-1,int(std::max({a,b,c})));
                    if (lo<=hi) for (int j=9*(lo-top)/rows;j<=9*(hi-top)/rows;++j) strips[j].push_back(t);
                }
                distribute(parallel,[&](int j) {
                    for (auto t:strips[j]) draw(t,j,top+(j*rows+8)/9,top+((j+1)*rows+8)/9);
                });
            }
            for (int j=0;j<9;++j) {
                include(dirty.metal[j],changed[j]);
                include(dirty.coverage[j/3],alpha[j]);
            }
            profile.rasterNS+=SDL_GetTicksNS()-painting;
        };
        const auto applyStamp=[&](Slice part,Stamp& stamp,bool crane=false) {
            if (stamp.declined) {paint(part,nullptr);return;}
            if (!stamp.ready) {
                paint(part,&stamp);
                // Accumulate once, before any per-instance depth rejection.
                // The union may include occluded pixels. Restoring them from
                // the immutable shell is safe and covers later disocclusion.
                for (const auto& band:stamp.parts) for (const auto& px:band) {
                    seen[px.y*n+px.x]=-1;
                    expand(stamp.bounds.metal[9*px.y/n],px.x,px.y);
                    if (finishes[px.material].paint.a!=base.base.atlas[2*px.y*n+px.x].a)
                        expand(stamp.bounds.coverage[3*px.y/n],px.x,px.y);
                }
                for (auto& band:stamp.parts) band.shrink_to_fit();
                stamp.shadow.shrink_to_fit();
                // Cap retained CPU geometry separately from the live textures.
                if (!crane && cachedBytes+stamp.bytes()>(independent?32u:16u)*1024*1024) {
                    stamp={};stamp.declined=true;
                    paint(part,nullptr);
                    return;
                }
                if (crane) poseBytes+=stamp.bytes(); else cachedBytes+=stamp.bytes();
                stamp.ready=true;
            }
            const auto applying=SDL_GetTicksNS();
            for (const auto& column:stamp.shadow) {
                auto& h=heights[column.cell];
                h=std::max(h,solidCasters?column.face:column.vertex);
            }
            for (int j=0;j<9;++j) include(dirty.metal[j],stamp.bounds.metal[j]);
            for (int j=0;j<3;++j) include(dirty.coverage[j],stamp.bounds.coverage[j]);
            for (const auto& band:stamp.parts) for (const auto& px:band) {
                const int row=px.y*n;
                auto& z=depth[row+px.x];
                if (px.z>=z) continue;
                z=px.z;
                const int i=2*row+px.x;
                const auto& mat=finishes[px.material];
                f.atlas[i]=mat.paint;
                f.atlas[i+n]=px.normal;
                f.atlas[i+2*n*n]=mat.orm;
                f.atlas[i+2*n*n+n]=mat.glow;
            }
            profile.stampNS+=SDL_GetTicksNS()-applying;
        };
        if (parallel && compact && independent && side<=255) {
            auto& stored=cache[&base-layers];
            if (rotors.begin)
                applyStamp({0,rotors.begin,0,rotors.first},stored.doors[doorKey.at(tick)]);
            if (rotors.begin<rotors.end) applyStamp(rotors,stored.rotors.at(rotor));
        } else if (parallel && compact && rotors.end && side<=255) {
            auto& stored=cache[&base-layers];
            const bool stationary=tick>=holdFirst && tick<=holdLast;
            if (!tick) {
                // The idle crane has a fixed pose but the fans keep turning.
                applyStamp({0,rotors.begin,0,rotors.first},stored.idle);
            } else {
                if (stationary) applyStamp(parked,stored.parked);
                const Slice arm{stationary?parked.end:0,rotors.begin,stationary?parked.last:0,rotors.first};
                if (n<=512) {
                    // This key is local to one immutable model. Stamp stores
                    // BOTH face and vertex heights, including at night.
                    const int key=int(&base-layers)*1024+tick;
                    auto [it,added]=poses.try_emplace(key);
                    if (added) {
                        recent.push_front(key);
                        it->second.age=recent.begin();
                    } else recent.splice(recent.begin(),recent,it->second.age);
                    applyStamp(arm,it->second.stamp,true);
                } else paint(arm,nullptr);
            }
            applyStamp(rotors,stored.rotors.at(rotor));
        } else paint({0,pos.size(),0,faces.size()},nullptr);
        for (int i=0;i<side*side;++i) if (heights[i])
            f.moving.push_back({Uint16(i%side),Uint16(i/side),heights[i],heights[i]});
        trimPoses();
        profile.cacheBytes=cachedBytes+poseBytes;
        if (responseMode==Response::coldHeader) {
            for (const auto& [j,group]:base.header) {
                auto& emission=f.atlas[j+(j/n)*n+2*n*n+n];
                if (emission.a!=11) continue;
                emission={124,218,255,group};
                mark(j%n,j/n);
            }
            return;
        }
        if (responseMode==Response::realtime || base.patches.empty()) return;
        const auto lightingStart=SDL_GetTicksNS();
        const auto put=[&](int x,int y,SDL_Color light,const F::Socket& lamp) {
            if (x<0 || y<0 || x>=n || y>=n) return;
            const int i=2*y*n+x;
            if (!f.atlas[i].a) return;
            auto& emission=f.atlas[i+2*n*n+n];
            if (emission.a!=light.a && (emission.r || emission.g || emission.b)) return;
            // Don't project the torch onto the top of a foreground crane.
            if (light.a==4 && f.atlas[i+n].a*64.f/255>lamp.z+7) return;
            mark(x,y);
            emission=light;
        };
        const auto apply=[&](const Patch& patch,const F::Socket& lamp) {
            const int dx=int(std::round((lamp.x-patch.x)*n/f.span)),dy=int(std::round((lamp.y-patch.y)*n/f.span));
            for (auto& spot:patch.points) put(spot.x+dx,spot.y+dy,spot.light,lamp);
        };
        apply(base.patches[0],f.sockets[0]);
        apply(base.patches[1],lamps[1].s);
        if (weld!=arcs.end() && responseMode!=Response::noWeld) {
            const auto& s=weld->second.s;
            if (responseMode==Response::continuous) {
                // Both specimens have two separate strokes. The first is sampled at
                // 367 and 394, the second only at 447. Never mix across the gap.
                const auto& a=base.patches[tick<428?2:4];
                const auto& b=base.patches[tick<428?3:4];
                const float t=WeldShift::blend(a.x,a.y,b.x,b.y,s.x,s.y);
                const auto offset=[&](const Patch& p) {
                    return WeldShift((s.x-p.x)*n/f.span,(s.y-p.y)*n/f.span);
                };
                const auto u=offset(a),v=offset(b);
                const int x0=std::min(a.left+u.x,b.left+v.x),y0=std::min(a.top+u.y,b.top+v.y);
                const int patchW=std::max(a.right+u.x,b.right+v.x)+1-x0;
                const int patchH=std::max(a.bottom+u.y,b.bottom+v.y)+1-y0;
                response.assign(patchW*patchH,V{});
                const auto add=[&](const Patch& p,const WeldShift& d,float weight) {
                    if (weight<=0) return;
                    const float intensity=weight*(s.gain/p.gain);
                    for (const auto& spot:p.points) {
                        const int i=(spot.y+d.y-y0)*patchW+spot.x+d.x-x0;
                        for (int k=0;k<4;++k) {
                            auto& dst=response[i+(k/2)*patchW+k%2];
                            dst=dst+spot.linear*(intensity*d.weight[k]);
                        }
                    }
                };
                add(a,u,1-t);
                add(b,v,t);
                // Combine in linear light before clipping, encoding and
                // applying the same visibility checks as the control.
                for (int y=0;y<patchH;++y) for (int x=0;x<patchW;++x) {
                    const auto c=response[y*patchW+x];
                    if (c.x+c.y+c.z>0) put(x+x0,y+y0,rgb(c,4,.4f),s);
                }
                profile.lightNS=SDL_GetTicksNS()-lightingStart;
                return;
            }
            const auto distance=[&](const Patch& p){return std::hypot(p.x-s.x,p.y-s.y);};
            const auto best=std::min_element(base.patches.begin()+2,base.patches.end(),
                [&](const Patch& a,const Patch& b){return distance(a)<distance(b);});
            apply(*best,s);
        }
        profile.lightNS=SDL_GetTicksNS()-lightingStart;
    }
};

// Only a complete, locked set can extend the four original frontal banks.
// Decode on CPU before publishing. No I/O, waiting or texture work on a
// simulation tick, a camera cut or a change of health.
namespace {
using Views=std::array<std::shared_ptr<YardSample::Data>,48>;
Views views;
Views loadViews(const std::filesystem::path& dir,const Study& study) {
    Views result{};
    const bool current=study.integrated();
    if (!current && !std::filesystem::exists(dir)) return result;
    need(!study.catalog.empty(),"unapproved direction set");
    std::ifstream stream(dir/"catalog.txt",std::ios::binary|std::ios::ate);
    need(stream && stream.tellg()>0 && stream.tellg()<8192,"missing or invalid direction catalog");
    string text(std::size_t(stream.tellg()),' ');
    need(bool(stream.seekg(0).read(text.data(),std::streamsize(text.size()))) &&
         archiveDigest(text)==study.catalog,"wrong direction catalog");
    std::istringstream list(text);
    struct Entry {string key,sha;std::size_t size{};};
    std::array<Entry,48> entries{};
    for (int i=0;i<4;++i) for (int a=0;a<4;++a) for (int s=0;s<3;++s) {
        if (!a && !s) continue;
        auto& e=entries[12*i+4*s+a];
        need(bool(list>>e.key>>e.size>>e.sha) && e.key==std::to_string(i)+"-"+std::to_string(a)+"-"+std::to_string(s),
             "direction set order");
    }
    std::array<std::future<void>,4> workers;
    for (int j=0;j<4;++j) workers[j]=std::async(std::launch::async,[&,j]{
        for (int k=j;k<48;k+=4) if (k%12) {
            const auto& e=entries[k];
            const int i=k/12,s=k%12/4;
            const Specimen descriptor{i?study.stations[i-1].asset:study.yard.asset,e.size,e.sha};
            const Bank bank(dir/(e.key+".r1a"),&descriptor);
            const auto& selection=bank.root.at("metadata").at("selection");
            constexpr const char* states[]{"Normal","Damaged","Ruin"};
            need(selection.at("degrees").integer()==(k%4)*90 && selection.at("state").value==states[s],"view identity");
            result[k]=std::make_shared<YardSample::Data>(bank,i!=0 || s==2,true,s==2);
        }
    });
    for (auto& worker:workers) worker.get();
    return result;
}
}

#include "assembly_rig.inc"

bool YardSample::expanded() {return bool(views[1]);}

std::string YardSample::stationLabel(std::string_view versions) {
    // Suppress only repeated versions. Mixed sets must still identify all four.
    const auto first=versions.substr(0,versions.find(' '));
    for (auto rest=versions;;) {
        const auto end=rest.find(' ');
        if (rest.substr(0,end)!=first) return string(stage)+"  "+string(versions);
        if (end==std::string_view::npos) return string(stage)+"  "+string(first);
        rest.remove_prefix(end+1);
    }
}

std::string YardSample::windowTitle() {
    const string prefix="WI  /  Copper Crossing    ";
    if (!Relight::yardB || std::string_view(Relight::yardVersion)=="unloaded") return prefix+"T07 "+stage;
    if (Relight::specialists) return prefix+stage+"   "+Relight::stationVersions+coverage();
    const char* mode=Relight::yardC?"R1-C Hybrid":
        Relight::yardStudy==YardStudy::hybrid?"R1-B Hybrid":"R1-B Realtime";
    return prefix+mode+"   Construction Yard "+Relight::yardVersion+"   0 degrees / normal";
}

void YardSample::mount(const std::filesystem::path& path) {
    const auto start=SDL_GetTicksNS();
    const Bank bank(path);
    const auto& study=*bank.study;
    need(!Relight::specialists || study.stations,"yard edition has no matching stations");
    auto nextYard=std::make_shared<Data>(bank);
    decltype(buildings) nextSites{};
    if (Relight::specialists) {
        for (int i=0;i<3;++i) {
            const auto& src=study.stations[i];
            const Bank specimen(path.parent_path()/(string(src.asset)+".r1a"),&src);
            nextSites[i]=std::make_shared<Data>(specimen,true);
            nextSites[i]->warmFans();
            std::printf("R1-C loaded %s 0 Normal triangles=%zu\n",src.asset,nextSites[i]->faces.size());
        }
    }
    // Publish only once every requested bank has passed integrity and readback.
    auto nextViews=Relight::specialists?loadViews(path.parent_path()/"views",study):Views{};
    decltype(rigs) nextRigs{};
    if (Relight::specialists && study.stations==latestSites) {
        for (int i=0;i<4;++i) {
            const auto& desc=assemblyFiles[i];
            const Bank rig(path.parent_path()/(string(desc.asset)+"-assembly.r1a"),&desc);
            nextRigs[i]=std::make_unique<AssemblyRig>(rig);
        }
        std::printf("R5 T10 verified assembly rigs=4 samples=241\n");
    }
#ifdef _WIN32
    projectionRoot=path.parent_path()/"poses";
    projections={};unavailable={};
#endif
    rigs=std::move(nextRigs);
    views=std::move(nextViews);
    if (expanded()) std::printf("%s four directions, three states: 48 views ready\n",stage);
    data=std::move(nextYard);
    buildings=std::move(nextSites);
    Relight::integratedCircuits=study.integrated();
    Relight::sunPath=study.sunPath;
    Relight::yardVersion=study.version;
    Relight::stationVersions=study.versions;
    std::printf("%s loaded ConstructionYard-%s 0 Normal levels=256,512,1024 arcs=%zu load_ms=%.3f\n",
                Relight::yardC?"R1-C":"R1-B",Relight::yardVersion,data->arcs.size(),(SDL_GetTicksNS()-start)/1e6);
}
void YardSample::controls(double age,bool powered,float night,int pose,bool inhibit,LightArgs& args) const {
    const auto tick=std::int64_t(age*4.8+2e-6);
    args.gates[2]=night*data->beacon[(tick%120)/2];
    args.gates[3]=powered?data->entrance[(tick%76)/2]:0.f;
    args.gates[4]=!inhibit && data->arcs.contains(pose)?1.f:0.f;
}
namespace {
// Keep two recent GPU surfaces hot. The fixed shell never changes. Upload
// the union of the old and new silhouettes, including vacated pixels.
void restore(F& f,const F& base,const YardSample::Changes& changes) {
    for (auto box:changes.metal) for (int row=box.y;row<box.y+box.h;++row)
        for (int offset:{0,f.n,2*f.n*f.n,2*f.n*f.n+f.n}) {
            const int i=offset+2*f.n*row+box.x;
            std::copy_n(base.atlas.begin()+i,box.w,f.atlas.begin()+i);
        }
    for (auto box:changes.emission) for (int row=box.y;row<box.y+box.h;++row) {
        const int i=2*f.n*(f.n+row)+f.n+box.x;
        std::copy_n(base.atlas.begin()+i,box.w,f.atlas.begin()+i);
    }
    f.moving.clear();
    f.sockets=base.sockets;
    f.emitters=base.emitters;
    f.pair.reset();f.pairBytes=0;f.mate.clear();
}
// Merge old and new extents so moving a light or retracting the crane
// also clears its previous pixels. Never sample or update a queued pose.
template<class Bounds,class Fn>
void visitChanges(const Bounds& a,const Bounds& b,Fn visit) {
    for (std::size_t i=0;i<a.size();++i) {
        if (!a[i].w && !b[i].w) continue;
        SDL_Rect box{};
        need(SDL_GetRectUnion(&a[i],&b[i],&box),"dirty union");
        if (box.w && box.h) visit(box);
    }
}
void refresh(F& f,const YardSample::Changes& before,const YardSample::Changes& now,bool full) {
    const int n=f.n;
    static thread_local vector<SDL_Color> mask;
    if (f.image) {
        // Retain a single SDL call per plane on the fallback path.
        SDL_Rect bounds{};
        const auto add=[&](SDL_Rect box) {
            SDL_Rect joined{};
            need(SDL_GetRectUnion(&bounds,&box,&joined),"fallback union");
            bounds=joined;
        };
        if (full) bounds={0,0,n,n};
        else visitChanges(before.metal,now.metal,add);
        for (int x:{0,n}) for (int y:{0,n}) {
            if (x && y && !full) visitChanges(before.emission,now.emission,add);
            if (!bounds.w) continue;
            const SDL_Rect dst{bounds.x+x,bounds.y+y,bounds.w,bounds.h};
            need(SDL_UpdateTexture(f.image.get(),&dst,f.atlas.data()+dst.y*2*n+dst.x,8*n),"surface refresh");
        }
    }
    if (!f.silhouette) return;
    const auto cutout=[&](SDL_Rect box) {
        mask.resize(box.w*box.h);
        for (int y=0;y<box.h;++y) for (int x=0;x<box.w;++x) {
            const int j=2*n*(y+box.y)+x+box.x;
            mask[y*box.w+x]={255,255,255,f.atlas[j].a};
        }
        need(SDL_UpdateTexture(f.silhouette.get(),&box,mask.data(),4*box.w),"silhouette refresh");
    };
    if (full) cutout({0,0,n,n});
    else visitChanges(before.coverage,now.coverage,cutout);
}

} // namespace

// Share aligned transfer storage across windows and calls. SDL_UpdateTexture
// remains the reference for software, unsupported formats and in-batch reuse.
// No commands are issued until every region and both destinations are ready.
struct YardSample::Transfers {
#ifdef WI_LIGHT_DXIL
    SDL_GPUDevice* device=nullptr;
    SDL_GPUTransferBuffer* staging=nullptr;
    Uint32 capacity=0;
    ~Transfers() { if (staging) SDL_ReleaseGPUTransferBuffer(device,staging); }
    bool send(std::span<const Update> updates) {
        if (updates.empty() || updates.size()>maxUpdates) return false;
        const auto& first=*updates.front().frame;
        if (!first.image) return false;
        auto* r=SDL_GetRendererFromTexture(first.image.get());
        if (!r || SDL_strcmp(SDL_GetRendererName(r),"gpu") || SDL_getenv("WI_R2_STANDARD_UPLOAD")) return false;
        auto* gpu=SDL_GetGPURendererDevice(r);
        if (!gpu || (device && device!=gpu)) return false;
        device=gpu;
        const auto native=[](SDL_Texture* texture) {
            if (texture->format!=SDL_PIXELFORMAT_RGBA32) return static_cast<SDL_GPUTexture*>(nullptr);
            return static_cast<SDL_GPUTexture*>(SDL_GetPointerProperty(
                SDL_GetTextureProperties(texture),SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,nullptr));
        };
        struct Region {
            SDL_GPUTextureRegion dst{};
            SDL_GPUTextureTransferInfo src{};
            const SDL_Color* pixels;
            Uint32 stride;
            bool alphaOnly;
        };
        // Four material planes, plus emission-only and silhouette updates.
        std::array<Region,maxUpdates*(4*9+3+3)> copies;
        Uint32 size=0;
        int count=0;
        for (const auto& [frame,before,now]:updates) {
            const auto& f=*frame;
            if (!f.image || !f.silhouette || f.n>1024 ||
                SDL_GetRendererFromTexture(f.image.get())!=r ||
                SDL_GetRendererFromTexture(f.silhouette.get())!=r) return false;
            auto* surface=native(f.image.get());
            auto* alpha=native(f.silhouette.get());
            if (!surface || !alpha) return false;
            const int n=f.n;
            auto queue=[&](SDL_GPUTexture* texture,SDL_Rect box,int x,int y) {
                auto& c=copies[count++];
                c.dst.texture=texture;
                c.dst.x=box.x+x; c.dst.y=box.y+y;
                c.stride=2*n;
                c.pixels=f.atlas.data()+c.dst.y*c.stride+c.dst.x;
                c.alphaOnly=texture==alpha;
                c.dst.w=box.w; c.dst.h=box.h; c.dst.d=1;
                c.src.offset=(size+511u)&~511u;
                c.src.pixels_per_row=(box.w+63u)&~63u;
                c.src.rows_per_layer=box.h;
                size=c.src.offset+4*c.src.pixels_per_row*box.h;
            };
            visitChanges(before.metal,now.metal,[&](SDL_Rect box) {
                for (int x:{0,n}) for (int y:{0,n}) queue(surface,box,x,y);
            });
            visitChanges(before.emission,now.emission,[&](SDL_Rect box) { queue(surface,box,n,n); });
            visitChanges(before.coverage,now.coverage,[&](SDL_Rect box) { queue(alpha,box,0,0); });
            if (size>32u*1024*1024) return false;
        }
        if (!count) return true;
        if (capacity<size) {
            SDL_GPUTransferBufferCreateInfo info{};
            info.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            info.size=(size+262143u)&~262143u;
            auto* next=SDL_CreateGPUTransferBuffer(gpu,&info);
            if (!next) return false;
            if (staging) SDL_ReleaseGPUTransferBuffer(gpu,staging);
            staging=next;capacity=info.size;
        }
        auto* buf=static_cast<SDL_Color*>(SDL_MapGPUTransferBuffer(gpu,staging,true));
        if (!buf) return false;
        for (int i=0;i<count;++i) {
            auto& c=copies[i];c.src.transfer_buffer=staging;
            auto* dst=buf+c.src.offset/4;
            for (Uint32 y=0;y<c.dst.h;++y,dst+=c.src.pixels_per_row) {
                const auto* src=c.pixels+y*c.stride;
                if (!c.alphaOnly) std::memcpy(dst,src,c.dst.w*sizeof(SDL_Color));
                else for (Uint32 x=0;x<c.dst.w;++x) dst[x]={255,255,255,src[x].a};
            }
        }
        SDL_UnmapGPUTransferBuffer(gpu,staging);
        auto* cmd=SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd) return false;
        auto* pass=SDL_BeginGPUCopyPass(cmd);
        if (!pass) { SDL_CancelGPUCommandBuffer(cmd); return false; }
        for (int i=0;i<count;++i) SDL_UploadToGPUTexture(pass,&copies[i].src,&copies[i].dst,false);
        SDL_EndGPUCopyPass(pass);
        return SDL_SubmitGPUCommandBuffer(cmd);
    }
#else
    bool send(std::span<const Update>) { return false; }
#endif
};
int YardSample::flush(Uploads& pending) {
    if (pending.empty()) return 0;
    if (!transfers) transfers=std::make_shared<Transfers>();
    const int sent=transfers->send(pending)?int(pending.size()):0;
    if (!sent) for (auto& u:pending) refresh(*u.frame,u.before,u.now,false);
    pending.clear();
    return sent;
}
Materials::Frame YardSample::frame(int tier,int pose,int rotor,Response response,bool solidCasters,bool reference,
                                   Uploads* pending) {
    const auto& model=view?views.at(12*(site+1)+view):(site<0?data:buildings.at(site));
    need(bool(model),"unmounted view");
    if (view>=8) {pose=rotor=0;response=Response::realtime;solidCasters=false;}
    last={};
    last.cacheBytes=model->cachedBytes+model->poseBytes;
    if (site>=0 && view<8) pose=model->doorKey.at(pose);
    const auto name=string(Relight::yardVersion)+"/"+std::to_string(site)+"/"+std::to_string(view)+(solidCasters?"/S/":"/V/")+std::to_string(int(response))+"/"+
        std::to_string(tier)+"/"+std::to_string(pose)+"/"+std::to_string(rotor);
    const auto& base=model->layers[tier];
    if (reference) {
        auto oracle=std::make_shared<F>(base.base);
        Changes dirty{};
        model->compose(*oracle,base,pose,rotor,response,solidCasters,dirty,last,true);
        return oracle;
    }
    auto reuse=frames.end();
    int capacity=0;
    for (auto i=frames.begin();i!=frames.end();++i) {
        if (i->image->name==name) {
            i->used=submitted;
            frames.splice(frames.begin(),frames,i);
            return frames.front().image;
        }
        // Drawing and the depth survey can retain references across actors.
        // Never overwrite a pending pose or an active night mask.
        if (i->view==view && i->image->n==base.base.n) {
            ++capacity;
            if (i->image.use_count()==1 && i->image->silhouette.use_count()<=1) reuse=i;
        }
    }
    const bool recycled=capacity>=2 && reuse!=frames.end();
    const bool full=SDL_getenv("WI_R3_FULL_UPLOAD")!=nullptr;
    Slot slot;
    if (recycled) {
        slot=std::move(*reuse);
        frames.erase(reuse);
        if (full) slot.image->atlas=base.base.atlas;
        restore(*slot.image,base.base,slot.changes);
    } else slot.image=std::make_shared<F>(base.base);
    auto& f=*slot.image;
    f.name=name;
    f.recycledShell=true;
    const auto prior=slot.changes;
    slot.changes={};
    model->compose(f,base,pose,rotor,response,solidCasters,slot.changes,last);
    if (recycled) {
        const auto upload=SDL_GetTicksNS();
        if (full || slot.used==submitted || !f.image || !f.silhouette) {
            refresh(f,prior,slot.changes,full);
        } else if (pending && pending->size()<maxUpdates) {
            pending->push_back({slot.image,prior,slot.changes});
        } else {
            if (!transfers) transfers=std::make_shared<Transfers>();
            const Update u{slot.image,prior,slot.changes};
            if (!transfers->send({&u,1})) refresh(f,prior,slot.changes,false);
        }
        last.updateNS=SDL_GetTicksNS()-upload;
    }
    slot.view=view;
    slot.used=submitted;
    frames.push_front(std::move(slot));
    std::size_t bytes=0;
    for (auto& entry:frames) bytes+=Materials::cost(entry.image);
    while (frames.size()>1 && (frames.size()>4 || bytes>Materials::budget/2)) {
        bytes-=Materials::cost(frames.back().image);
        frames.pop_back();
    }
    return frames.front().image;
}
}
