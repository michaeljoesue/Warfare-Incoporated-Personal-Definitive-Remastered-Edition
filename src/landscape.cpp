#include "wi/landscape.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace wi::land {
namespace {
constexpr std::string_view symbols=".=~+#";
Kind kind(char c) {
    auto n=symbols.find(c);
    if (n==symbols.npos) throw std::invalid_argument("unknown surface");
    return Kind(n);
}
bool road(Kind k) { return k==Kind::bridge || k==Kind::road; }
bool safe(const std::string& file) {
    if (file.size()<5 || file.size()>96 || !file.ends_with(".dds")) return false;
    auto id=std::string_view(file).substr(0,file.size()-4);
    return id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==id.npos;
}
std::vector<std::uint8_t> bytes(const std::filesystem::path& p,std::size_t limit) {
    if (std::filesystem::is_symlink(p) || !std::filesystem::is_regular_file(p))
        throw std::runtime_error("missing or linked terrain file");
    auto n=std::filesystem::file_size(p);
    if (!n || n>limit) throw std::runtime_error("terrain file size");
    std::vector<std::uint8_t> data(static_cast<std::size_t>(n));
    std::ifstream in(p,std::ios::binary);
    if (!in.read(reinterpret_cast<char*>(data.data()),std::streamsize(n)) || in.peek()!=EOF)
        throw std::runtime_error("terrain read failed");
    return data;
}
}
Layout::Layout(std::vector<std::string> map,std::size_t capacity):grid(std::move(map)),budget(capacity) {
    if (!budget || budget>1024 || grid.empty() || grid.size()>256 ||
        grid.front().empty() || grid.front().size()>256) throw std::invalid_argument("landscape size");
    for (const auto& row:grid) {
        if (row.size()!=grid.front().size()) throw std::invalid_argument("ragged landscape");
        for (char c:row) kind(c);
    }
}
Key Layout::at(int x,int y) const {
    const Kind k=kind(grid.at(y).at(x));
    if (k==Kind::ground) {
        const auto n=(std::uint32_t(x)*0x91e10da5u)^(std::uint32_t(y)*0x85ebca6bu);
        const auto mixed=(n^(n>>15))*0x9e3779b9u;
        return {k,0,int(((mixed^(mixed>>16))*0x7feb352du)>>29)};
    }
    // Sample the whole map, including across block and viewport boundaries.
    constexpr int dx[]{0,1,0,-1},dy[]{-1,0,1,0};
    int mask=0;
    for (int i=0;i<4;++i) {
        const int u=x+dx[i],v=y+dy[i];
        if (u<0 || v<0 || v>=int(grid.size()) || u>=int(grid[0].size())) continue;
        const Kind other=kind(grid[v][u]);
        if (k==other || (road(k) && road(other))) mask|=1<<i;
    }
    return {k,mask,0};
}
const Layout::Block& Layout::block(int x,int y) {
    auto found=std::find_if(cache.begin(),cache.end(),[=](const Block& b){return b.x==x && b.y==y;});
    if (found!=cache.end()) {
        ++hits;
        cache.splice(cache.begin(),cache,found);
    } else {
        ++misses;
        Block b{x,y,{}};
        for (int j=y;j<std::min(y+span,int(grid.size()));++j)
            for (int i=x;i<std::min(x+span,int(grid[0].size()));++i)
                b.cells.push_back({i,j,at(i,j)});
        if (cache.size()==budget) cache.pop_back();
        cache.push_front(std::move(b));
    }
    return cache.front();
}
std::vector<Placement> Layout::visible(Window a) {
    std::vector<Placement> result;
    if (a.w<=0 || a.h<=0) return result;
    const auto x0=std::max(a.x,0),y0=std::max(a.y,0);
    const int x1=int(std::min<std::int64_t>(int(grid[0].size()),std::int64_t(a.x)+a.w));
    const int y1=int(std::min<std::int64_t>(int(grid.size()),std::int64_t(a.y)+a.h));
    if (x0>=x1 || y0>=y1) return result;
    result.resize((x1-x0)*(y1-y0));
    for (int y=y0/span*span;y<y1;y+=span) for (int x=x0/span*span;x<x1;x+=span)
        for (auto p:block(x,y).cells) if (p.x>=x0 && p.x<x1 && p.y>=y0 && p.y<y1)
            result[(p.y-y0)*(x1-x0)+p.x-x0]=p;
    return result;
}

Manifest readManifest(const std::filesystem::path& directory) {
    const auto path=directory/"tiles.wi";
    if (!std::filesystem::exists(path)) return {};
    if (std::filesystem::is_symlink(directory)) throw std::runtime_error("linked terrain directory");
    const auto raw=bytes(path,65536);
    std::istringstream in(std::string(raw.begin(),raw.end()));
    std::string line;
    if (!std::getline(in,line) || (line!="WI-TILES-1" && line!="WI-TILES-1\r"))
        throw std::runtime_error("bad tiles.wi version");
    Manifest manifest;
    int number=1;
    while (std::getline(in,line)) {
        ++number;
        std::istringstream row(line);
        std::string label;
        if (!(row>>label) || label.starts_with('#')) continue;
        auto fail=[&] { throw std::runtime_error("invalid tiles.wi line "+std::to_string(number)); };
        auto it=std::find(std::begin(materials),std::end(materials),label);
        Key key{Kind(it-std::begin(materials))};
        Source spec{};
        if (it==std::end(materials) || !(row>>key.mask>>key.variant>>spec.ticks>>spec.anchorX>>spec.anchorY)
            || key.mask<0 || key.mask>15 || key.variant<0 || key.variant>7
            || (key.kind==Kind::ground?key.mask:key.variant)!=0
            || spec.ticks<1 || spec.ticks>3600 || spec.anchorX<0 || spec.anchorY<0 ||
            spec.anchorX>1024 || spec.anchorY>1024) fail();
        for (std::string file;row>>file;) {
            if (!safe(file) || spec.files.size()>=8) fail();
            spec.files.push_back(file);
        }
        if (spec.files.empty() || !manifest.emplace(key,std::move(spec)).second) fail();
    }
    if (manifest.empty()) throw std::runtime_error("empty tiles.wi");
    return manifest;
}
Image loadFrame(const std::filesystem::path& directory,const std::string& filename) {
    if (!safe(filename) || std::filesystem::is_symlink(directory)) throw std::runtime_error("terrain filename");
    return decodeDDS(bytes(directory/filename,6*1024*1024));
}

Region Sheet::insert(const Image& a) {
    if (a.width<=0 || a.height<=0 || a.width>side-2 || a.height>side-2 ||
        a.pixels.size()!=std::size_t(a.width*a.height)) throw std::runtime_error("invalid sprite");
    if (x+a.width+2>side) { x=0; y+=line; line=0; }
    if (y+a.height+2>side) throw std::runtime_error("terrain atlas full");
    // Extrude the four edges to keep linear sampling inside this sprite.
    for (int j=-1;j<=a.height;++j) {
        const Pixel* source=a.pixels.data()+std::clamp(j,0,a.height-1)*a.width;
        auto* dest=pixels.data()+(y+j+1)*side+x+1;
        std::copy_n(source,a.width,dest);
        dest[-1]=source[0]; dest[a.width]=source[a.width-1];
    }
    Region out{x+1,y+1,a.width,a.height};
    x+=a.width+2;
    line=std::max(line,a.height+2);
    return out;
}
}
