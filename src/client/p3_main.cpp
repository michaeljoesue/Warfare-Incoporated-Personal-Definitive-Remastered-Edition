#include "p3_view.hpp"
#include "pass_host.hpp"

#ifdef WI_WITH_SMOKE
namespace wi::client::cross {
void smoke(SDL_Renderer*,const Art&,View&);
}
#endif

int main(int argc,char** argv) {
    return wi::client::launchPass<wi::client::cross::View>(argc,argv,"WI / Needle Pass - T03.30 Movement Trial");
}
