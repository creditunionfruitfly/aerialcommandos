#pragma once
#include "sim/combat.hpp"
#include <engine/stage/stage.hpp>
#include "fruit_art.hpp"
#include <array>
#include <vector>

namespace art {
struct Prop {
    engine::stage::Object id;
    bool shown{};
    void hide(engine::stage::Stage& stage);
    void pose(engine::stage::Stage& stage, const glm::mat4& at, bool jump = false);
};

class Ballistics {
    struct Round : Prop {
        int slot{-1};
        glm::vec3 radiance{};
        float lastAge{};
    };
    struct Rack {
        engine::stage::Model model;
        std::vector<Round> items;
    };
    struct Burst : Prop {
        glm::vec3 absolute{};
        float progress{1}, radius{};
        bool fresh{};
    };
    std::array<Rack, std::size_t(sim::Shot::juice)+1> racks;
    std::array<Burst, std::size_t(pool_sizes::vessels)> pops{};
    std::array<Burst, std::size_t(fruit_art::spritz_count)> holes{};
    std::array<Prop, std::size_t(fruit_art::steam_puffs)> steam{};
    unsigned used{};
    std::size_t puncture{};
  public:
    void load(engine::stage::Stage& stage);
    void reset(engine::stage::Stage& stage);
    void event(const sim::Event& cue, const sim::Encounter& fight, glm::vec3 origin);
    void place(engine::stage::Stage& stage, const sim::Encounter& fight, const sim::State& jet,
               glm::vec3 origin, float lag, float dt);
    unsigned count() const { return used; }
};
} // namespace art
