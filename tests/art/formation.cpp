#include "art/formation.hpp"
#include <cmath>
#include <cstdio>

namespace {
using glm::vec3,glm::vec4;
namespace flight=sim::campaign;
namespace image=art::formation;
bool ok=true;
void expect(bool pass,const char* why) {
    if(!pass)std::fprintf(stderr,"%s\n",why);
    ok&=pass;
}
bool same(vec3 a,vec3 b) { return glm::length(a-b)<.001f; }
void chambers(sim::Vessel v) {
    // Exercise the same rotations and lag even on otherwise level craft.
    v.position={340,74,-175};
    v.heading=.7f;
    v.pitch=.28f;
    v.bank=-.45f;
    v.velocity={11,6,-23};
    const float lag=sim::tick*.75f;
    const auto transform=image::pose(v,lag);
    for(int i=0;i<v.chambers;++i) {
        const auto& cell=v.hull[std::size_t(i)];
        const auto at=vec3(transform*vec4(cell.offset,1));
        expect(same(at,sim::center(v,cell)-lag*v.velocity),"Pressure marker detached from its chamber");
    }
}
void gates(sim::Encounter f) {
    const auto right=flight::courseVector(f.mission,{1,0,0});
    const auto& scene=flight::scene(f);
    for(std::size_t i=0;i<scene.gates.size();++i) {
        f.hud.gate=int(i);
        const auto& gate=scene.gates[i];
        f.hud.waypoint=flight::plan(f.mission).anchor+flight::courseVector(f.mission,gate.at);
        sim::shift(f,{80,0,-400});
        const auto matrix=image::gate(f);
        for(float x:{-1.f,1.f})for(float y:{-1.f,1.f}) {
            const auto pos=vec3(matrix*vec4(x,y,0,1));
            const auto corner=f.hud.waypoint+right*(x*gate.halfWidth)+vec3{0,y*gate.halfHeight,0};
            expect(same(pos,corner),"Flight gate left the scored plane");
        }
    }
}
}
int main() {
    for(int mission=flight::swans;mission<=flight::submarine;++mission) {
        const auto& plan=flight::plan(mission);
        for(std::size_t beat=0;beat<plan.beats.size();++beat) {
            sim::State jet;
            const auto f=flight::launch(jet,mission,sim::Beat(beat));
            if(flight::survey(f))gates(f);
            for(const auto& target:plan.beats[beat].wave) {
                auto v=f.vessels[std::size_t(target.slot)];
                expect(image::visible(v),"Missing active target");
                chambers(v);
                const bool gold=mission==flight::swans && f.beat==flight::final;
                expect(image::crown(v)==gold,"Only the final swan should be crowned");
                if(v.kind==sim::Kind::swan)
                    expect(image::scale(v)*image::swanRadius==target.radius,"Wrong swan size");
                v.hidden=true;
                expect(!image::visible(v),"Hidden target visible");
            }
            auto secret=f.vessels[3];
            expect(secret.hidden && image::visible(secret),"Secret duck lost its silhouette");
            secret.active=false;
            expect(!image::visible(secret),"Duck remains after discovery");
            if(mission==flight::precision)
                expect(image::visible(f.vessels.front()),"Friendly guide hidden by the no-lock mask");
        }
    }
    return ok?0:1;
}
