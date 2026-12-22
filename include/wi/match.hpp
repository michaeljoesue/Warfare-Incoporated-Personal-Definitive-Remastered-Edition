#pragma once
#include "wi/basin.hpp"
#include <string>
#include <utility>
#include <vector>

// A battle with a purpose. The Sandbox World underneath has no opinion about
// who plays it. Here are the maps and the computer commander. Story and
// custom missions have menu entries only, for now.
namespace wi::basin {
enum class Mode { sandbox,skirmish };
inline constexpr int fourRivers=4,fields=5,levels=3;
inline constexpr const char* fieldNames[fields]{"COPPER CROSSING","TWIN BASINS","OUTPOSTS","EMPTY MAP","FOUR RIVERS  /  4P"};
// Public starting positions, in clockwise order. Scouting still has to
// locate enemy buildings and units, including any relocated bases.
inline constexpr int riverStart[]{cell(7,7),cell(53,7),cell(53,53),cell(7,53)};
inline constexpr const char* riverColors[]{"CYAN","RED","GOLD","VIOLET"};
inline constexpr const char* levelNames[levels]{"EASY","NORMAL","HARD"};
struct Setup {
    Mode mode=Mode::sandbox;
    int map=0,level=1,funds=5000,fog=2,seed=1;
    bool fourWay() const { return mode==Mode::skirmish && map==fourRivers; }
    bool operator==(const Setup&) const=default;
};

// Plays one side, the east unless told otherwise. It sees what its units see, pays what a player pays
// and gives the orders a player can give.
struct Commander {
    struct Contact { int pos,kind,id; bool operator==(const Contact&) const=default; };
    bool builds=false;
    int side=1,level=1;
    std::uint32_t random=1;
    // The attack under way. First it gathers at stage, then goes for target.
    std::vector<int> raid;
    int phase=0,stage=-1,target=-1,since=0;
    int nextRaid=0,waves=0,broken=0,scout=0;
    // Enemy buildings it has laid eyes on, and the mix of units it has met.
    std::vector<Contact> known;
    int infantry=0,vehicles=0;
    void think(World& w);
    bool operator==(const Commander&) const=default;
private:
    int roll(int n);
    bool dry(const World& w) const;
    void observe(const World& w);
    void build(World& w);
    void train(World& w);
    void guardBase(World& w);
    void campaign(World& w);
    int place(const World& w,int kind) const;
    int choose(const World& w,int factory);
    int home(const World& w) const;
    int front(const World& w) const;
    int guess(const World& w) const;
    int pick(const World& w);
};

struct Match {
    Setup setup;
    World world;
    Commander cpu;
    std::array<Commander,2> rivals{};
    // Lines for the player from this update. Not part of the state.
    std::vector<std::string> news;
    static Match begin(const Setup& s,const std::filesystem::path& maps="maps");
    bool free() const { return setup.mode==Mode::sandbox; }
    // Each side knows the ground around its own headquarters.
    void survey();
    std::string title() const;
    void step();
    bool operator==(const Match& m) const {
        return setup==m.setup && world==m.world && cpu==m.cpu && rivals==m.rivals;
    }
};
std::string encode(const Match& m);
bool decode(const std::string& bytes,Match& out);
bool write(const std::filesystem::path& file,const Match& m);
bool read(const std::filesystem::path& file,Match& m);
}
