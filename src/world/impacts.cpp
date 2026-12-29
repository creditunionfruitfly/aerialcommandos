#include "impacts.hpp"
#include "sea.hpp"
#include "impact_settings.hpp"
#include "chart_settings.hpp"
#include "sea_field.hpp"
#include <algorithm>
#include <cmath>
#include <engine/physics/water.hpp>

namespace world::sea {
namespace cfg = impact_settings;
namespace physics = engine::physics;

struct Impacts::Pool {
    physics::World world;
    physics::Water water;
    physics::Shape orange = physics::ball(cfg::orange_radius_m);
    physics::Shape other = physics::ball(cfg::small_radius_m);
    std::vector<physics::Body> bodies;

    explicit Pool(Impacts& events)
        : world({.gravity={0, -sea_field::gravity, 0}, .bodies=std::uint32_t(cfg::bodies), .threads=0}),
          water(world, {.minimum={-chart_settings::extent_m, cfg::bottom_m, -chart_settings::extent_m},
                        .maximum={chart_settings::extent_m, 0, chart_settings::extent_m},
                        .waves=[&events](glm::vec2 p, double) {
                            return height(p, events.seconds());
                        }}) {
        bodies.reserve(std::size_t(cfg::bodies));
        world.shift(-events.origin_);
    }
};

Impacts::Impacts() = default;
Impacts::~Impacts() = default;

void Impacts::reset(double clock) {
    seconds_ = clock;
    splashes_.clear();
    if (pool_) {
        pool_->world.remove(pool_->bodies);
        pool_->bodies.clear();
    }
}

void Impacts::origin(glm::vec3 absolute) {
    if (pool_ && absolute != origin_) pool_->world.shift(origin_ - absolute);
    origin_ = absolute;
}

void Impacts::hit(Splash hit) {
    if (!std::isfinite(hit.at.x) || !std::isfinite(hit.at.z) || !std::isfinite(hit.speed) ||
        std::abs(hit.at.x) > chart_settings::extent_m || std::abs(hit.at.z) > chart_settings::extent_m)
        return;
    if (!pool_) pool_ = std::make_unique<Pool>(*this);
    if (pool_->bodies.size() >= std::size_t(cfg::bodies)) return;
    // The flight tick can end below the surface. Place the displaced volume
    // at the actual wave crossing instead of spraying from the lake floor.
    auto local = hit.at - origin_;
    const float radius = hit.orange ? cfg::orange_radius_m : cfg::small_radius_m;
    local.y = pool_->water.surface(local) - radius * cfg::entry_fraction;
    const float speed = std::clamp(std::abs(hit.speed), cfg::min_speed_mps, cfg::max_speed_mps);
    pool_->bodies.push_back(pool_->world.add(hit.orange ? pool_->orange : pool_->other,
        {.at=local, .mass=hit.orange ? cfg::orange_kg : cfg::small_kg, .velocity={0, -speed, 0},
         .sweep=false, .group=std::uint32_t(cfg::group), .tag=std::uint64_t(hit.orange)}));
}

std::span<const Splash> Impacts::step(float elapsed) {
    splashes_.clear();
    if (!(elapsed > 0) || !std::isfinite(elapsed)) return splashes_;
    if (pool_ && !pool_->bodies.empty()) {
        // Only entries matter here. An empty pool costs no solver step.
        if (pool_->world.update(elapsed)) {
            for (const auto& event : pool_->water.splashes()) {
                if (event.entered) splashes_.push_back({event.at + origin_, event.speed, event.tag != 0});
            }
            pool_->world.remove(pool_->bodies);
            pool_->bodies.clear();
        }
    }
    seconds_ += elapsed;
    return splashes_;
}
} // namespace world::sea
