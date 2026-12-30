#pragma once
#include "wi/match.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Reader for the original project's high-definition pictures: a tab separated
// manifest and one .hdp pack per unit or building. Pictures are decoded when
// first seen, tinted for their side and averaged down to the window's size.
namespace wi::basin::ui {
constexpr bool mobileVehicle(int kind) { return kind>=eagle && portable(kind); }
static_assert(!mobileVehicle(raider) && mobileVehicle(eagle) && mobileVehicle(dominion) &&
              !mobileVehicle(hrc));
enum Livery { westPaint,eastPaint,goldPaint,violetPaint,sitePaint=paintEnd,liveries };
using Shade=std::array<Uint8,3>;
// Five shades from bright to dark, as the original palette stores them.
inline constexpr auto ramps=[] {
    std::array<std::array<Shade,5>,liveries> result{{
    {{{0,116,232},{0,96,196},{0,64,120},{0,48,92},{0,32,64}}},
    {{{232,32,0},{196,28,0},{120,8,0},{92,8,0},{64,8,0}}},
    {{{246,182,18},{205,146,10},{147,93,0},{108,67,0},{76,46,0}}},
    {{{187,98,255},{150,66,216},{110,38,165},{84,28,127},{61,18,95}}},
    }};
    constexpr int gain[]{100,82,62,44,29};
    for (int i=0;i<8;++i) for (int j=0;j<5;++j) for (int k=0;k<3;++k)
        result[paintBase+i][j][k]=Uint8(((palette[i]>>(16-8*k))&255)*gain[j]/100);
    result[sitePaint]={{{76,76,76},{72,72,72},{68,68,68},{64,64,64},{60,60,60}}};
    return result;
}();
// Draws a picture, or adds it to itself as a brief flare.
void glowing(SDL_Renderer*,SDL_Texture*,const SDL_FRect& where,bool glow);
class HdLibrary {
    struct Pack { std::string bytes; };
    struct Picture {
        std::shared_ptr<Pack> pack;
        float x=0,y=0,scale=1;
        std::string_view image,team;
        std::array<std::shared_ptr<SDL_Texture>,liveries> ready{};
        // Native-resolution software copies share the texture's livery,
        // picture and lifetime. Only small vehicle strips opt in.
        std::array<std::vector<SDL_Color>,liveries> native{};
        // A menu icon must not repurpose a zoomed actor's texture.
        std::array<std::shared_ptr<SDL_Texture>,liveries> icons{};
    };
    struct Strip {
        std::vector<std::shared_ptr<Picture>> pictures[2];
        std::vector<int> forward,back;
        int cycle=0;
        bool hidden=false;
    };
    std::map<int,Strip> strips;
    std::map<std::string,std::map<std::string,std::shared_ptr<Picture>>> packs;
    bool open(const std::filesystem::path& dir,const std::string& name);
    SDL_Texture* prepare(SDL_Renderer*,Picture&,int livery,bool icon,bool vehicle);
public:
    int packsRead=0,pictures=0,broken=0;
    Uint64 nativeDraws=0;
    using Resolver=std::function<int(const std::string& document,const std::string& strip)>;
    void load(const std::filesystem::path& dir,const Resolver& code);
    void clear() { *this={}; }
    bool empty() const { return strips.empty(); }
    bool hasPack(const std::string& name) const {
        const auto it=packs.find(name);
        return it!=packs.end() && !it->second.empty();
    }
    bool has(int code) const { return strips.contains(code); }
    int length(int code) const;
    // frame is the classic frame with the part already elapsed, out of count.
    // clock drives pictures that loop on their own. fit draws a menu icon.
    bool draw(SDL_Renderer*,int code,float frame,int count,float clock,float x,float y,
              int livery,bool damaged=false,bool closing=false,float fitW=0,float fitH=0,bool glow=false);
    template<class F> void each(F visit) const { for (const auto& [code,s]:strips) visit(code,s.hidden?0:int(s.pictures[0].size())); }
};
}
