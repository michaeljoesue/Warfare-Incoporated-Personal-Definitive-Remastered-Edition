#pragma once
#include <array>
#include <compare>
#include <cstdint>
#include <filesystem>
#include <list>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace wi::land {
// Presentation only. A visual key never implies passability or occupancy.
enum class Theme { temperate, snow, desert };
inline constexpr const char* names[]{"temperate","snow","desert"};
enum class Kind { ground, road, water, bridge, cliff };
inline constexpr const char* materials[]{"ground","road","water","bridge","cliff"};
struct Key {
    Kind kind{};
    int mask=0,variant=0;
    auto operator<=>(const Key&) const=default;
};
struct Placement {
    int x,y;
    Key key;
    bool operator==(const Placement&) const=default;
};
struct Window { int x,y,w,h; };
class Layout {
    std::vector<std::string> grid;
    struct Block { int x,y; std::vector<Placement> cells; };
    std::list<Block> cache;
    std::size_t budget;
    std::size_t hits=0,misses=0;
    const Block& block(int x,int y);
public:
    static constexpr int span=8;
    explicit Layout(std::vector<std::string> map,std::size_t capacity=16);
    Key at(int x,int y) const;
    std::vector<Placement> visible(Window area);
    std::size_t resident() const { return cache.size(); }
    std::size_t reused() const { return hits; }
    std::size_t built() const { return misses; }
};

using Pixel=std::uint32_t; // numeric AARRGGBB
struct Image {
    int width=0,height=0;
    std::vector<Pixel> pixels;
};
Image decodeDDS(std::span<const std::uint8_t> bytes);
struct Source {
    int ticks,anchorX,anchorY;
    std::vector<std::string> files;
};
using Manifest=std::map<Key,Source>;
Manifest readManifest(const std::filesystem::path& directory);
Image loadFrame(const std::filesystem::path& directory,const std::string& filename);
Image paint(Theme theme,Key key,int frame);
struct Region { int x,y,w,h; };
struct Clip {
    int ticks=1,anchorX=0,anchorY=0;
    std::vector<Region> frames;
    Region frame(std::uint64_t tick) const { return frames.at((tick/ticks)%frames.size()); }
};
class Sheet {
    int x=0,y=0,line=0;
public:
    static constexpr int side=2048;
    std::vector<Pixel> pixels=std::vector<Pixel>(side*side);
    Region insert(const Image& image);
};
}
