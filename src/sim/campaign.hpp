#pragma once
#include "combat.hpp"
#include "outbound.hpp"
#include <span>
#include <string_view>

namespace sim::campaign {
// The three airborne beats use the same 0, 1 and 2 checkpoint ordinals as
// Wet Feet. A profile stores the mission number as well as the beat.
struct Name {
    std::string_view title, label, row;
};
struct Target {
    int slot;
    Kind kind;
    glm::vec3 anchor;
    float radius;
    glm::vec3 drift;
    float period;
};
struct Gate {
    glm::vec3 at;
    float halfWidth, halfHeight;
};
struct Scene {
    std::string_view cue, instruction;
    glm::vec3 checkpoint;
    float heading;
    std::span<const Target> wave;
    std::span<const Gate> gates;
};
struct Script {
    int number;
    glm::vec3 anchor;
    float limit, extent, warning;
    glm::vec3 secret, tanker;
    std::span<const Scene> beats;
    std::string_view finishCue, finish;
};
#include "act_one.inc"
inline constexpr int last = stages[std::size(stages) - 1].number;
inline constexpr int swans = 2, barges = 3, precision = 4, submarine = 5;
inline constexpr Beat final = Beat::parade;
constexpr const Name& name(int number) { return book[number - 1]; }
constexpr const Script& plan(int number) { return stages[number - swans]; }
constexpr const Scene& scene(const Encounter& f) { return plan(f.mission).beats[std::size_t(f.beat)]; }
constexpr bool valid(int number, int beat) {
    return number >= 1 && number <= last && beat >= 0 &&
           (number == 1 ? beat <= int(Beat::approach) : std::size_t(beat) < plan(number).beats.size());
}
constexpr bool survey(const Encounter& f) {
    return f.mission == precision || (f.mission == submarine && f.beat == Beat::range);
}
constexpr bool boss(const Encounter& f) { return f.mission == submarine && f.beat == final; }
constexpr bool armed(const Encounter& f) {
    if (outbound::active(f)) return outbound::patrol(f) || outbound::delivery(f) || outbound::boats(f);
    return (f.campaign || f.sparring) && !survey(f);
}

// Campaign helpers use the same current-origin convention as sim::combat.
// launch starts the selected authored checkpoint at origin zero.
Encounter launch(State& jet, int number, Beat from = Beat::departure);
float margin(const Encounter& f, glm::vec3 absolute);
glm::vec3 courseVector(int mission, glm::vec3 offset);
const Gate& gate(const Encounter& f);
void discover(Encounter& f, const State& player);
void arrive(Encounter& f, const State& player, glm::vec3 origin);
void progress(Encounter& f, const State& player, const Environment& world);
void patrol(Encounter& f, Vessel& vessel, int slot);
void defend(Encounter& f, const State& player);
void releaseGuide(Encounter& f, const State& player);
void equip(Encounter& f);
} // namespace sim::campaign
