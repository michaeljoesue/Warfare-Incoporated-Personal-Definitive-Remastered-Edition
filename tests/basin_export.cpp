// Compiled against an already accepted engine revision, to prove that slots
// written by that executable still open in the current one.
#include "wi/basin.hpp"
#include <iostream>
int main(int argc,char** argv) {
    using namespace wi::basin;
    if (argc!=2) return 2;
    World w=World::start(1);
    for (int x=20;x<26;++x) w.spawn(0,x%2?eagle:guard,cell(x,20));
    const int home=w.first(0,hq),car=w.first(0,eagle);
    if (w.order(home,generator,cell(1,9)) || w.direct(car,cell(24,30)) ||
        w.direct(car,cell(12,34),true) || w.direct(car,cell(22,24),true)) return 3;
    for (int t=0;t<333;++t) w.step();
    std::cout<<"EXPORT ticks="<<w.ticks<<" moving="<<(w.transit>0)<<"\n";
    return write(argv[1],w)?0:1;
}
