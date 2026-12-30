#include "world/stay_fan.hpp"
#include <stdexcept>
#include <vector>

namespace {
using namespace world::tampa;
namespace g = girder;
void check(bool value,const char* message) {
    if (!value) throw std::runtime_error(message);
}
}

int main() {
    const auto frame=section(0);
    const auto approach=frame.right*(g::stay_face_m+g::stay_release_m);
    const auto middle=frame.right*(g::stay_face_m+g::stay_release_m*.5f);
    for (float sign : {-1.f,1.f}) {
        check(fan::filtered(sign*approach*2.f,false),"Distant cables not filtered");
        check(fan::filtered(sign*middle,true) && !fan::filtered(sign*middle,false),
              "No cable transition hysteresis");
        check(!fan::filtered(sign*frame.right*line::width_m,true),"Missing close cables");
        check(!fan::filtered(sign*frame.along*line::distance_m,true),"Missing end-on cables");
    }

    float mean=0;
    for (unsigned i=0;i<unsigned(g::coverage_px);++i)
        mean+=fan::stripe((float(i)+.5f)/g::coverage_px)/g::coverage_px;
    check(std::abs(mean-g::stripe_width)<1.f/255,"Final cable mip lost stripe coverage");

    std::vector<fan::Cable> cables;
    stays([&](vec3 mast,vec3 foot) { cables.push_back({mast,foot}); });
    unsigned panel=0;
    fan::panels([&](auto a,auto b,auto c,auto d) {
        const auto& cable=cables.at(panel/(2*fan::sections));
        const auto top=panel%2 ? a : b, bottom=panel%2 ? d : c;
        check(top.at==cable.point(top.uv.y) && bottom.at==cable.point(bottom.uv.y),
              "Coverage line left its physical stay");
        check(top.uv.x==.5f && bottom.uv.x==.5f && bottom.uv.y>top.uv.y,
              "Broken jacket stripe");
        for (const auto& edge : {a,b,c,d}) {
            check(edge.at.y>facts::clearance_m,"Filtered cable below the bridge");
            check(edge.opacity>0 && edge.opacity<=1 && edge.uv.x>=0 && edge.uv.x<=1,
                  "Invalid stay weight");
        }
        ++panel;
    });
    check(panel==2*fan::sections*cables.size(),"Missing part of a stay");
}
