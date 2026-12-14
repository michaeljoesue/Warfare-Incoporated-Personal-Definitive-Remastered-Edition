#include "wi/squad.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {
using namespace wi;
using namespace wi::ux;
constexpr View full{{0,54,1080,612},{30,17},{0,0},36,{1,1}};
void check(bool ok, const char* reason) {
    if (!ok) { std::cerr << reason << '\n'; std::exit(1); }
}
void picking(const Grid& map) {
    Squad team(map);
    auto frame = team.compose(full,true);
    check(frame.pick({162,252})==1 && frame.pick({180,252})==0,"Half-open hit");
    check(frame.within({300,460},{120,200})==all,"Reverse box");
    check(frame.within({162,252},{270,252})==3,"Inclusive centers");
    check(team.select(frame,1,false) && team.selection()==1,"Click");
    team.select(frame,2,true);
    team.assign(0);
    team.select(frame,1,true);
    check(team.selection()==2 && team.group(0)==3,"Toggle and bind");
    auto group = team.recall(0);
    check(group && group->x==6 && group->y==5.5 && team.selection()==3,"Recall center");
    check(!team.recall(1) && team.selection()==3,"Empty group");
    auto overlap = frame;
    overlap.images[1].hit = overlap.images[0].hit;
    check(overlap.pick({162,252})==2,"Reverse painter order");
    View scaled = full;
    scaled.dpi = {1.5,1.5};
    check(team.compose(scaled,true).pick({108,168})==1,"DPI");
    scaled.origin={5,3}; scaled.pixelsPerCell=72;
    auto cropped = team.compose(scaled,true);
    check(cropped.onScreen()==10 && cropped.pick({-24,156})==0,"Viewport clipping");
    team.reset(map);
    check(!team.select(frame,1,false) && !team.recall(0) && team.selection()==all,"Stale IDs");
}
void routes(const Grid& map) {
    Squad team(map);
    auto initial = team.compose(full,true);
    check(!initial.contact && team.light({18,7})==Light::unknown,"Unknown relay");
    check(team.order(map,{24,5},false)==Result::accepted,"Group order");
    for (unsigned i=0;i<count;++i) for (unsigned j=0;j<i;++j)
        check(team.rover(i).path.back()!=team.rover(j).path.back(),"Duplicate goal");
    const auto old = team.rover(0).path;
    check(team.order(map,{14,7},false)==Result::blocked && team.rover(0).path==old,
          "Rejected new target changed old route");
    team.select(initial,1,false);
    check(team.order(map,{23,11},true)==Result::accepted &&
          team.rover(0).path.size()>old.size() && team.rover(0).path[old.size()-1]==Cell{24,5},
          "Waypoint overwritten");
    team.stop();
    check(team.rover(0).path.empty() && !team.rover(1).path.empty(),"Partial stop");
    team.reset(map);
    team.select(team.compose(full,true),1,false);
    team.order(map,{9,5},false);
    team.advance({2,0,0.5});
    auto half = team.compose(full,true);
    check(half.pick({189,252})==1 && initial.pick({189,252})==0,"Interpolated leading edge");
    check(half.pick({166,252})==1 && team.compose(full,false).pick({166,252})==0,"Trailing edge");
    team.order(map,{18,7},false);
    for (int i=0;i<90;++i) team.advance({1,0,0});
    check(team.compose(full,true).contact.has_value(),"Missing visible relay");
    team.order(map,{4,5},false);
    for (int i=0;i<90;++i) team.advance({1,0,0});
    check(!team.compose(full,true).contact && team.light({18,7})==Light::explored,
          "Relay leaked after leaving sensor range");
}
} // namespace
int main(int argc, char** argv) {
    if (argc!=2) return 2;
    std::ifstream source(argv[1]);
    const wi::Grid map(source);
    picking(map);
    routes(map);
    std::cout << "UX01 frame hits, groups, orders and hidden/visible/remembered relay passed\n";
}
