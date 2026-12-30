#pragma once
#include "play_data.hpp"
#include "sim/flight.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace game {
inline constexpr int missions=int(play_data::mission_count);
struct Logbook {
    bool campaign{}, freeFlight{};
    int mission=1, beat{}, difficulty=1, mode{}, freeMode{};
    // Old saves predate aircraft selection. Missing fields keep the Tangent.
    sim::Jet campaignJet=sim::Jet::tangent, freeJet=sim::Jet::tangent;
    std::vector<int> medals=std::vector<int>(missions);
    glm::vec3 position{0.f};
    float heading{}, speed{};
    bool grounded{};
    int destination{};

    bool valid(int destinations) const {
        const auto known=[](sim::Jet jet){return jet>=sim::Jet::tangent && jet<=sim::Jet::zephyrPeel;};
        if (!known(campaignJet) || !known(freeJet)) return false;
        if (mission<1 || mission>missions || beat<0 || beat>3 || difficulty<0 || difficulty>2 ||
            mode<0 || mode>1 || freeMode<0 || freeMode>1 || medals.size()!=missions) return false;
        if (std::any_of(medals.begin(),medals.end(),[](int n){return n<0 || n>7;})) return false;
        using namespace play_data;
        return destination>=0 && destination<destinations && std::isfinite(heading) &&
            std::abs(position.x)<=max_east_south_m && std::abs(position.z)<=max_east_south_m &&
            position.y>=0 && position.y<=max_height_m && speed>=0 && speed<=max_save_speed;
    }
    void start(sim::Mode control, int level, sim::Jet selected=sim::Jet::tangent) {
        campaignJet=selected;
        mission=1; beat=0; mode=int(control); difficulty=level; campaign=true;
    }
    void mark(const sim::State& jet, glm::vec3 origin, int point) {
        freeFlight=true;
        freeMode=int(jet.mode);
        freeJet=jet.jet;
        position=jet.position+origin;
        speed=jet.speed;
        heading=jet.heading;
        grounded=jet.grounded;
        destination=point;
    }
    // A free-flight position resumes in trimmed flight to avoid loading into an unrecoverable dive.
    sim::State resume() const {
        const auto control = static_cast<sim::Mode>(freeMode);
        if (grounded) return sim::onRunway(control,freeJet);
        return sim::airStart(control,position,heading,speed,freeJet);
    }
};
} // namespace game
