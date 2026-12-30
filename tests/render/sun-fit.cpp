#include "render/sun-fit.hpp"
#include "easy.hpp"
#include <stdexcept>

namespace {
constexpr float start=easy::start_height_m;
constexpr float ceiling=sun_data::ceiling_m;
constexpr float margin=sun_data::fit_tolerance_m;
static_assert(margin>0.f&&margin<=1.f);

void check(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}

void bank() {
    raster::SunFit fit;
    const float initial=fit.scale(start,false);
    check(initial==start/ceiling,"first chase fit");
    for(int i=0;i<120;++i) {
        const float offset=margin*float(i%9-4)/4.f;
        check(fit.scale(start+offset,false)==initial,"bank within tolerance changed the fit");
    }
    const float climbed=std::nextafter(start+margin,ceiling);
    check(fit.scale(climbed,false)==climbed/ceiling,"climb beyond tolerance");
    check(fit.scale(start+margin/2.f,false)==climbed/ceiling,"drift from the new fit");
    check(fit.scale(start,false)==initial,"cumulative descent beyond tolerance");
}

void limits() {
    raster::SunFit fit;
    fit.scale(margin/2.f,false);
    check(fit.scale(0.f,false)==0.f&&fit.scale(-margin,false)==0.f,"ground limit");
    fit.scale(ceiling-margin/2.f,false);
    check(fit.scale(ceiling,false)==1.f&&fit.scale(ceiling+margin,false)==1.f,"ceiling limit");
}

void shots() {
    raster::SunFit fit,other;
    const float nearby=start+margin/2.f;
    fit.scale(start,false);
    check(other.scale(nearby,false)==nearby/ceiling,"independent controls");
    check(fit.scale(nearby,false)==start/ceiling,"second view affected the first");
    fit.reset();
    check(fit.scale(nearby,false)==nearby/ceiling,"new shot starts at actual height");
    check(fit.scale(0.f,true)==1.f&&fit.scale(start,true)==1.f,"close-up always uses full reach");
    check(fit.scale(start,false)==start/ceiling,"first chase frame after close-up");
}
}

int main() {
    bank();
    limits();
    shots();
}
