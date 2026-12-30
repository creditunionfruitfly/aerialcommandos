#pragma once
#include "host/world.hpp"
#include "game/gags.hpp"
#include "bind_pose.hpp"
#include <engine/animation/face.hpp>
#include "sim/combat.hpp"
#include "art/library.hpp"
#include "rig_settings.hpp"
#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>
#include <glm/gtc/quaternion.hpp>

namespace art {
// Preserve the authored idle clip, then apply the interpolated flight surfaces in rig space.
class Controls final : public engine::animation::Finish {
    const engine::animation::Rig& rig;
    std::vector<std::size_t> stores;
    int firstMissile{};
  public:
    sim::State jet;
    float time{};
    ::game::Gesture action;
    std::array<float,15> speech{};
    int oranges{}, missiles{};
    Controls(const engine::animation::Rig& rigData, sim::Jet aircraft) : rig(rigData) {
        const auto full=sim::loadout(aircraft);
        firstMissile=full.oranges;
        for(int i=1;i<=full.oranges+full.missiles;++i) {
            const auto name=std::string(i<10?"rack_0":"rack_")+std::to_string(i);
            const int joint=rig.bone(name);
            if(joint<0)throw std::runtime_error("Missing store joint "+name);
            stores.push_back(std::size_t(joint));
        }
    }
    void load(const sim::Encounter& flight) {
        const bool armed=flight.campaign||flight.sparring;
        oranges=armed?flight.stock.oranges:0;
        missiles=armed?flight.stock.missiles:0;
    }

    void apply(engine::animation::Player& player, const Frame&) override {
        using namespace rig_settings;
        const glm::vec3 x(1,0,0), y(0,1,0), z(0,0,1);
        (void)player.amend([&](std::span<engine::animation::Transform> locals, std::span<float>) {
            const auto change = [&](std::string_view name, glm::vec3 axis, float angle, float scale = 1.f) {
                const int bone = rig.bone(name);
                if (bone < 0) return;
                auto& local = locals[std::size_t(bone)];
                local.rotation = glm::normalize(local.rotation * glm::angleAxis(angle, axis));
                local.scale *= scale;
            };
            change("elevon_L", x, jet.elevator + jet.aileron);
            change("elevon_R", x, jet.elevator - jet.aileron);
            for (const auto* bone : {"flap_L", "flap_R"}) change(bone, x, jet.flaps*glm::radians(flap_deg));
            for (const auto* bone : {"rudder_L", "rudder_R"}) change(bone, y, jet.rudder);
            change("gear", y, 0, std::lerp(hide, 1.f, jet.gear));
            change("gear_doors", z, jet.gear * glm::radians(doors_deg));
            change("airbrake", x, -jet.airbrake * glm::radians(brake_deg));
            change("stick", x, float(jet.body.stick.x) * glm::radians(stick_deg));
            change("stick", z, -float(jet.body.stick.y) * glm::radians(stick_deg));
            change("pedals", y, float(jet.body.stick.z) * glm::radians(pedals_deg));
            change("throttle", x, (1-jet.throttle)*glm::radians(lever_deg));
            const float throat=std::lerp(nozzle_min, 1.f, jet.throttle);
            change("nozzle", z, 0, throat);
            change("nozzle_R", z, 0, throat);
            // Odd and even joints are left/right partners. Keeping the inner
            // pairs occupied lets each release empty one visible station.
            for(int i=0;i<int(stores.size());++i) {
                const bool loaded=i<firstMissile?i<oranges:i-firstMissile<missiles;
                if(!loaded)locals[stores[std::size_t(i)]].scale*=hide;
            }
            change("needle_speed", z, -glm::radians(needle_span_deg) * jet.speed/airspeed_max);
            change("needle_height", z, -std::numbers::pi_v<float>*2*jet.position.y/altitude_lap_m);
            change("needle_rpm", z, -glm::radians(needle_span_deg)*jet.throttle);
            change("needle_heading", z, -jet.heading);
            const float free=action.boss?0.f:1-action.strength;
            const auto bone=[&](std::string_view name)->auto& {
                const int id=rig.bone(name);
                if(id<0)throw std::runtime_error("Missing pilot control "+std::string(name));
                return locals[std::size_t(id)];
            };
            auto& bottle=bone("bottle");
            bottle.translation=action.bottle-bind_pose::spine;
            bottle.rotation=action.twist;
            auto& cap=bone("cap");
            cap.translation+=action.lidOffset;
            cap.rotation=action.lid;
            cap.scale*=action.lidScale;
            auto& fill=bone("fill");
            fill.scale.y=std::max(gesture::min_scale,action.fill);
            if(action.fill<=0)fill.scale*=gesture::min_scale;
            bone("upperarm_L").rotation=action.shoulder;
            bone("forearm_L").rotation=action.elbow;
            bone("hand_L").rotation=action.wrist;
            auto& head=bone("head");
            if(action.boss) {
                // The idle scan and breathing shift the mouth off the jar and spoil the silent hold.
                auto& spine=bone("spine");
                spine.translation=rig.bones[std::size_t(rig.bone("spine"))].rest.translation;
                head.rotation=action.head;
            } else head.rotation=glm::normalize(head.rotation*action.head);
            change("jaw",x,-action.jaw);
            change("ear_L",z,glm::radians(gesture::ear_fold_deg)*action.fold);
            change("ear_R",z,-glm::radians(gesture::ear_fold_deg)*action.fold-action.ear);
            change("head", x, glm::radians(nod_deg)*std::sin(time*breaths_rad_s)*free);
            change("head", y, glm::radians(scan_deg)*std::sin(time*scan_rad_s)*free);
            change("head", z, jet.bank * look_bank*free);
        });
        if(action.cheeks>0)(void)player.morph("cheeks_full",action.cheeks);
        for(std::size_t i=0;i<action.throat.size();++i)if(action.throat[i]>0)
            (void)player.morph("gulp_0"+std::to_string(i+1),action.throat[i]);
        for(std::size_t i=1;i<speech.size();++i)if(speech[i]>0)
            (void)player.morph("viseme_"+std::string(engine::animation::MOUTH_SHAPES[i]),speech[i]);
        if(action.smile!=0) {
            const std::string root=action.smile>0?"mouthSmile":"mouthFrown";
            for(const auto* suffix:{"Left","Right"})(void)player.morph(root+suffix,std::abs(action.smile));
        }
        if(action.wink>0) {
            (void)player.morph("eyeBlinkRight",action.wink);
            (void)player.morph("eyeSquintLeft",gesture::eye_squint*action.wink);
        }
        const float t = std::fmod(time, blink_interval);
        if(action.eyes>0) {
            (void)player.morph("eyeWideLeft",action.eyes);
            (void)player.morph("eyeWideRight",action.eyes);
        }
        if (t < 2*blink_time && action.wink==0 && !action.boss) {
            const float close = 1.f-std::abs(t/blink_time-1.f);
            (void)player.morph("eyeBlinkLeft", close);
            (void)player.morph("eyeBlinkRight", close);
        }
    }
};

// The baked jaw, neck and muzzle are closed volumes. Fibre transmission
// amplified changes in sun-map coverage into one-frame flashes here.
// Preserve the baked coat and give it a directional, opaque highlight.
inline void solidFur(host::World& world, const host::Model& actor) {
    using namespace rig_settings;
    for (std::string_view name : {"Flyaway","Scruff","Rush","Ginger","Biscuit","Tanned","Commando.Hide","Marmalade.Hide"}) {
        if (auto* fur = world.stage.material(actor.model, name)) {
            const bool face=name.ends_with(".Hide");
            fur->metallic = 0;
            if(!face) fur->roughness = fur_roughness;
            fur->doubleSided = false;
            fur->lobes = {.ior = hair_ior, .sheenColour = fur_sheen*(face?muzzle_sheen:1.f),
                          .sheenRoughness = fur_sheen_roughness, .specular = fur_specular, .anisotropy = fur_across};
        }
    }
}

inline std::shared_ptr<Controls> bind(host::World& world, const host::Model& actor, sim::Jet aircraft) {
    const auto* rig = world.stage.rig(actor.model);
    if (!rig) throw std::runtime_error("Missing control rig in "+actor.name);
    solidFur(world,actor);
    // The outward-wound canopy is a single transparent shell. Drawing its reverse
    // as a second glass surface intersects the near plane during a head turn.
    auto* canopy=world.stage.material(actor.model,"Canopy");
    if(!canopy||!canopy->blend)throw std::runtime_error("Missing transparent canopy in "+actor.name);
    canopy->doubleSided=false;
    auto controls = std::make_shared<Controls>(*rig,aircraft);
    if (!world.stage.finish(actor.object, controls)) throw std::runtime_error("Cannot bind controls for "+actor.name);
    world.loop(actor);
    return controls;
}

struct Airframe {
    engine::stage::Object object;
    std::shared_ptr<Controls> pilot;
    static constexpr std::array packs{"tangent.pack","pulp_wagon.pack","zephyr_peel.pack"};
};
} // namespace art
