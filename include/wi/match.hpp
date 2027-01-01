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
inline constexpr int fields=3,levels=3;
inline constexpr const char* fieldNames[]{"DELTA REACH","GLACIER PASS","EMBER BASIN"};
inline constexpr const char* mapFiles[]{"DeltaReach.map","GlacierPass.map","EmberBasin.map"};
inline constexpr int pads[fields][4]{
    {cell(6,29),cell(54,31),-1,-1},
    {cell(7,7),cell(53,7),cell(53,53),cell(7,53)},
    {cell(30,6),cell(54,30),cell(30,54),cell(6,30)}};
inline constexpr const char* levelNames[levels]{"EASY","NORMAL","HARD"};
inline constexpr const char* colorNames[]{"BLUE","RED","YELLOW","GREEN","AQUA","PURPLE","ORANGE","PINK"};
inline constexpr std::uint32_t palette[]{0x2d6ee1,0xdc2d2d,0xf0c823,0x37af41,0x23c3c3,0x9641c8,0xeb7d1e,0xeb69af};
inline constexpr int paintBase=4,paintEnd=paintBase+8;
enum Controller { human,computer,closed };
struct Seat {
    int role,color,spawn,team=0,skill=-1;
    bool operator==(const Seat&) const=default;
};
struct Setup {
    Mode mode=Mode::sandbox;
    int map=0,level=1,funds=5000,fog=2,seed=1;
    int growth=1;
    std::array<Seat,4> seats{{{human,0,0},{computer,1,1},{computer,2,2},{computer,3,3}}};
    bool legacy=false;
    int capacity() const { return legacy?(map==4?4:2):map?4:2; }
    int players() const;
    int seatFor(int side) const;
    int difficulty(int side) const;
    bool fourWay() const { return mode==Mode::skirmish && players()>2; }
    const char* problem() const;
    bool operator==(const Setup&) const=default;
};
bool battlefield(const std::filesystem::path& maps,int index,World& out);
const char* sideName(const World&,int side);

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
    void think(World& w,Rules rules=currentRules);
    bool operator==(const Commander&) const=default;
private:
    int roll(int n);
    bool dry(const World& w) const;
    void observe(const World& w);
    void build(World& w,Rules rules);
    void train(World& w,Rules rules);
    void specialists(World& w);
    void guardBase(World& w,Rules rules);
    void campaign(World& w,Rules rules);
    int place(const World& w,int kind,int facing,Rules rules) const;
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
    void step(Rules rules=currentRules);
    bool operator==(const Match& m) const {
        return setup==m.setup && world==m.world && cpu==m.cpu && rivals==m.rivals;
    }
};
std::string encode(const Match& m);
bool decode(const std::string& bytes,Match& out);
bool write(const std::filesystem::path& file,const Match& m);
bool read(const std::filesystem::path& file,Match& m);
}
