#include "assets.hpp"
#include "sim/campaign.hpp"
#include "world/eola.hpp"
#include "world/stream.hpp"
#include "world_review.hpp"
#include "duck_data.hpp"
#include "needle_data.hpp"
#include "sortie_data.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>

namespace {
using glm::vec2, glm::vec3;
using world::detail::circle, world::detail::turn, world::detail::xz;
namespace game = sim::campaign;
namespace lake = world::eola;

float gap(vec2 p, vec2 a, vec2 b) {
    const auto span=b-a;
    const auto length=glm::dot(span,span);
    const auto t=length>0 ? glm::clamp(glm::dot(p-a,span)/length,0.f,1.f) : 0.f;
    return glm::length(p-a-span*t);
}

// The actual polygon around the modeled lake and the timber landing bound
// the free surface. For a linearly drifting patrol, sweeping the center at
// intervals of s and padding by s/2 conservatively covers every phase.
float shore(vec2 p) {
    if (lake::offset(p)>=0) throw std::runtime_error("Swan left Lake Eola");
    const auto edge=[](unsigned i) {
        const auto a=turn*float(i)/eola_site::rim_steps;
        return circle(a)*lake::shore(a);
    };
    auto nearest=glm::length(p); // The center also stays clear.
    auto a=edge(0);
    for (unsigned i=1; i<=unsigned(eola_site::rim_steps); ++i) {
        const auto b=edge(i);
        nearest=std::min(nearest,gap(p,a,b));
        a=b;
    }
    lake::landing([&](vec3 from,vec3 to,float width) {
        nearest=std::min(nearest,gap(p,xz(from),xz(to))-width*.5f);
    });
    return nearest;
}

void patrol(world::Stream& stream, const game::Script& flight, const game::Target& target) {
    const auto center=flight.anchor+target.anchor;
    const auto& tile=world::test::settle(stream,world::projected(center,world::fort()));
    const bool inland=target.kind==sim::Kind::swan;
    if (inland && flight.number!=game::swans) throw std::runtime_error("Swan outside Orlando");
    if (flight.number!=game::submarine && tile.ring!=world::storage::Ring::theater)
        throw std::runtime_error("Patrol missing its theater survey");
    if (!(target.radius>0 && target.period>0)) throw std::runtime_error("Invalid patrol envelope");
    const auto samples=unsigned(world_review::patrol_steps);
    const float padding=glm::length(target.drift)/float(samples);
    float clearance=std::numeric_limits<float>::max();
    for (unsigned i=0;i<=samples;++i) {
        const float t=2.f*float(i)/float(samples)-1.f;
        const auto at=center+target.drift*t;
        const auto ground=world::atlas().sample(world::projected(at,world::fort()));
        if (!inland && ground.elevation>=0) throw std::runtime_error("Vessel grounded");
        const auto distance=inland ? shore(xz(at)-lake::pin) : ground.shore;
        clearance=std::min(clearance,distance-target.radius-padding);
        for (unsigned j=0; j<unsigned(world_review::hull_samples); ++j) {
            const auto rim=xz(at)+circle(turn*float(j)/world_review::hull_samples)*(target.radius+padding);
            if (world::protectedFlight(rim.x,rim.y)) throw std::runtime_error("Target enters the quiet zone");
            if (world::height(rim.x,rim.y)!=(inland ? eola_site::level_m : 0.f))
                throw std::runtime_error("Vessel sweep crosses the waterline");
        }
    }
    if (!(clearance>0)) throw std::runtime_error("Patrol lacks water around the full hull");
    std::cout<<tile.id<<" slot "<<target.slot<<" padded clearance "<<clearance<<" m\n";
}

void placement(world::Stream& stream,const game::Script& flight) {
    const auto duck=flight.anchor+game::courseVector(flight.number,flight.secret);
    world::test::settle(stream,world::projected(duck,world::fort()));
    if (world::blocked(duck,duck,duck_data::body_m*sortie_data::duck_scale))
        throw std::runtime_error("Secret duck touches scenery");

    if (flight.number!=game::submarine) return;
    const auto points=world::points();
    const auto marker=std::ranges::find(points,"green-banana-hole",&world::Anchor::id);
    const auto wave=flight.beats.back().wave;
    if (marker==points.end() || wave.size()!=1 || wave.front().kind!=sim::Kind::bigPeel)
        throw std::runtime_error("Missing Green Banana patrol");
    const auto center=flight.anchor+wave.front().anchor;
    if (xz(center)!=xz(vec3(world::local(marker->point,world::fort()))))
        throw std::runtime_error("Submarine patrol no longer centered over its chart pin");
}

void corridor(world::Stream& stream, const game::Script& flight, const game::Scene& scene,vec3& previous) {
    const auto point=[&](vec3 offset) { return flight.anchor+game::courseVector(flight.number,offset); };
    auto from=point(scene.checkpoint);
    world::test::settle(stream,world::projected(from,world::fort()));
    if (world::blocked(from,from)) throw std::runtime_error("Checkpoint starts in scenery");
    if (flight.number==game::precision && !scene.wave.empty()) throw std::runtime_error("Targets on the crossing");
    for (const auto& gate : scene.gates) {
        const auto to=point(gate.at);
        world::test::settle(stream,world::projected(to,world::fort()));
        if (world::blocked(from,to)) throw std::runtime_error("Blocked gate approach");
        if (flight.number==game::precision) {
            // The guide flies without checkpoint resets. It eases the
            // height change while advancing linearly down the channel.
            const auto start=previous;
            for (unsigned i=1;i<=unsigned(world_review::sweep_samples);++i) {
                const auto t=float(i)/world_review::sweep_samples;
                auto next=glm::mix(start,to,t);
                next.y=std::lerp(start.y,to.y,glm::smoothstep(0.f,1.f,t));
                if (world::blocked(previous,next,needle_data::guide_radius_m))
                    throw std::runtime_error("Blocked lead jet corridor");
                previous=next;
            }
        }
        if (flight.number==game::precision && gate.at.z==0) {
            // The complete gate face must fit inside the clear span.
            for (float sign : {-1.f,1.f}) {
                const vec3 width(gate.halfWidth,0,0);
                const auto level=gate.at+vec3(0,sign*gate.halfHeight,0);
                if (world::blocked(point(level-width),point(level+width)))
                    throw std::runtime_error("Channel gate touches the bridge");
            }
        }
        from=to;
    }
}
} // namespace

int main() {
    if (!world::test::available()) return 0;
    world::Stream stream;
    stream.load(world::test::directory());
    for (const auto& flight : game::stages) {
        placement(stream,flight);
        auto previous=flight.anchor+game::courseVector(flight.number,flight.beats.front().checkpoint);
        for (const auto& scene : flight.beats) {
            corridor(stream,flight,scene,previous);
            for (const auto& target : scene.wave) patrol(stream,flight,target);
        }
    }
}
