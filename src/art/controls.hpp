#pragma once
#include "host/world.hpp"
#include "sim/flight.hpp"
#include "rig_settings.hpp"
#include <cmath>
#include <numbers>
#include <glm/gtc/quaternion.hpp>

namespace art {
// Preserve the authored idle clip, then apply the interpolated flight surfaces in rig space.
class Controls final : public engine::animation::Finish {
    const engine::animation::Rig& rig;
  public:
    sim::State jet;
    float time{};
    explicit Controls(const engine::animation::Rig& rigData) : rig(rigData) {}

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
            change("nozzle", z, 0, std::lerp(nozzle_min, 1.f, jet.throttle));
            change("needle_speed", z, -glm::radians(needle_span_deg) * jet.speed/airspeed_max);
            change("needle_height", z, -std::numbers::pi_v<float>*2*jet.position.y/altitude_lap_m);
            change("needle_rpm", z, -glm::radians(needle_span_deg)*jet.throttle);
            change("needle_heading", z, -jet.heading);
            change("head", x, glm::radians(nod_deg)*std::sin(time*breaths_rad_s));
            change("head", y, glm::radians(scan_deg)*std::sin(time*scan_rad_s));
            change("head", z, jet.bank * look_bank);
        });
        const float t = std::fmod(time, blink_interval);
        if (t < 2*blink_time) {
            const float close = 1.f-std::abs(t/blink_time-1.f);
            (void)player.morph("eyeBlinkLeft", close);
            (void)player.morph("eyeBlinkRight", close);
        }
    }
};

inline std::shared_ptr<Controls> bind(host::World& world) {
    const auto& actor = world.models.front();
    const auto* rig = world.stage.rig(actor.model);
    if (!rig) throw std::runtime_error("Missing Tangent control rig");
    using namespace rig_settings;
    for (const auto* name : {"Flyaway","Scruff","Rush","Ginger","Biscuit","Tanned"}) {
        if (auto* fur = world.stage.material(actor.model, name)) {
            fur->metallic = 0;
            fur->roughness = fur_roughness;
            fur->doubleSided = true;
            fur->lobes = {.ior = hair_ior, .hair = fibre_width, .hairAcross = across};
        }
    }
    // The outward-wound canopy is a single transparent shell. Drawing its reverse
    // as a second glass surface intersects the near plane during a head turn.
    auto* canopy=world.stage.material(actor.model,"Canopy");
    if(!canopy||!canopy->blend)throw std::runtime_error("Missing transparent Tangent canopy");
    canopy->doubleSided=false;
    auto controls = std::make_shared<Controls>(*rig);
    if (!world.stage.finish(actor.object, controls)) throw std::runtime_error("Cannot bind Tangent controls");
    world.loop(actor);
    return controls;
}
} // namespace art
