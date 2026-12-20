#pragma once
#include "wi/basin.hpp"
#include <string>
#include <utility>
#include <vector>

// A battle with a purpose. The Sandbox World underneath has no opinion about
// who plays it. Here are the maps, the computer commander and the missions.
namespace wi::basin {
enum class Mode { sandbox,skirmish,story };
inline constexpr int fourRivers=4,fields=5,levels=3,missions=4;
inline constexpr const char* fieldNames[fields]{"COPPER CROSSING","TWIN BASINS","OUTPOSTS","EMPTY MAP","FOUR RIVERS  /  4P"};
// Public starting positions, in clockwise order. Scouting still has to
// locate enemy buildings and units, including any relocated bases.
inline constexpr int riverStart[]{cell(7,7),cell(53,7),cell(53,53),cell(7,53)};
inline constexpr const char* riverColors[]{"CYAN","RED","GOLD","VIOLET"};
inline constexpr const char* levelNames[levels]{"EASY","NORMAL","HARD"};
struct Setup {
    Mode mode=Mode::sandbox;
    // For a story this is the mission, otherwise the map.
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
    void attack(World& w,const std::vector<int>& ids,int at);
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

// What a mission waits for, and what happens then. Rule numbers start at one.
enum class When { clock,delivered,holding,cleared,repelled,signal,relayLost };
enum class Then { wave,link,say,win,lose };
struct Rule {
    When when; int value;
    Then then; int arg=0;
    const char* text="";
    // Rules that must have fired before. The clock counts from the first.
    int after=0,also=0;
};
struct Goal { const char* text; When when; int value; int rule; };
struct Wave { int x,y; std::vector<std::pair<int,int>> units; };
struct Mission {
    const char* title;
    std::vector<const char*> brief;
    std::vector<Rule> rules;
    std::vector<Goal> goals;
    std::vector<Wave> waves;
    int signals=0;
    int beacon=-1,reach=2;
};
const Mission& mission(int n);

struct Match {
    static constexpr int ruleMax=16;
    Setup setup;
    World world;
    Commander cpu;
    std::array<Commander,2> rivals{};
    std::array<int,ruleMax> fired{};
    int relay=0,held=0,signals=0,linked=0;
    // Lines for the player from this update. Not part of the state.
    std::vector<std::string> news;
    static Match begin(const Setup& s,const std::filesystem::path& maps="maps");
    const Mission* story() const { return setup.mode==Mode::story?&mission(setup.map):nullptr; }
    bool free() const { return setup.mode==Mode::sandbox; }
    // Free placement, money, terrain, either side and any fog. Missions do without.
    bool tools() const { return setup.mode!=Mode::story; }
    bool signal();
    // Each side knows the ground around its own headquarters.
    void survey();
    bool done(const Goal& g) const { return g.rule>0 && fired[g.rule-1]; }
    int progress(When what) const;
    std::string title() const;
    void step();
    bool operator==(const Match& m) const {
        return setup==m.setup && world==m.world && cpu==m.cpu && rivals==m.rivals && fired==m.fired && relay==m.relay &&
            held==m.held && signals==m.signals && linked==m.linked;
    }
private:
    void script();
};
std::string encode(const Match& m);
bool decode(const std::string& bytes,Match& out);
bool write(const std::filesystem::path& file,const Match& m);
bool read(const std::filesystem::path& file,Match& m);
}
