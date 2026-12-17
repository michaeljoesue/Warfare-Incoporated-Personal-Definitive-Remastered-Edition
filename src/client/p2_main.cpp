#include "p2_view.hpp"
#include "pass_host.hpp"

#ifdef WI_WITH_SMOKE
namespace wi::client::pass {
void smoke(SDL_Renderer*,const Art&,View&);
}
#endif

int main(int argc,char** argv) {
    return wi::client::launchPass<wi::client::pass::View>(argc,argv,"WI / Needle Pass - 500 units");
}
