#pragma once
#include <engine/stage/stage.hpp>
#include <glm/vec3.hpp>
#include "steam.hpp"
#include "landscape.hpp"
#include "water.hpp"

namespace world {
// The simulation speaks absolute Fort Loofah coordinates. The stage gets only
// origin-relative transforms, including after a spectator jump.
class Florida {
  public:
    void load(engine::stage::Stage& stage, const std::filesystem::path& content = "content");
    // Terrain batches advance over several frames after a tile arrives. Use
    // this value after place(), together with camera and time, for Photo.
    std::uint64_t revision() const noexcept { return ground_.displayedRevision; }
    bool warmGround(engine::stage::Stage& stage, glm::vec3 position) { return ground_.warm(stage, position); }
    void resetWater(double matchSeconds = 0) { water_.reset(matchSeconds); }
    void waterStep(float elapsed) { water_.step(elapsed); }
    void impact(glm::vec3 at, float speed, bool orange) { water_.impact({at, speed, orange}); }
    void wake(glm::vec3 at, glm::vec3 velocity, float beam) { water_.wake(at, velocity, beam); }
    std::span<const Splash> splashes() const { return water_.splashes(); }
    void paintWater(engine::gpu::Pipeline& pipeline) { water_.paint(pipeline); }
    unsigned peakWakeRows() const { return water_.peakRows(); }
    void place(engine::stage::Stage& stage, glm::vec3 position, glm::vec3 origin = glm::vec3(0.f),
               double matchSeconds = 0, unsigned quality = 1);

  private:
    TerrainSurface ground_;
    WaterSurface water_;
    struct Woodland {
        engine::stage::Object canopy, foliage;
        bool crownVisible = false, leavesVisible = false;
    };
    Woodland airfield_, causeway_, boulevard_, grove_;
    engine::stage::Object island_, buildings_;
    engine::stage::Object bridge_, stayCover_, fittings_, harbor_, towers_, roofs_;
    engine::stage::Object bath_, garden_;
    engine::stage::Model parkModel_;
    engine::stage::Object park_, lakefront_, lakefrontRoofs_;
    Steam steam_;
    bool parkVisible_ = false;
    bool quartersVisible_ = false, rooflineVisible_ = false;
    bool bathVisible_ = false, gardenVisible_ = false;
    glm::vec3 origin_{0.f};
    unsigned cableDraw_=0;
    bool spanVisible_ = false, fittingsVisible_ = false, filtering_=false;
    bool harborVisible_ = false;
    bool towersVisible_ = false, roofsVisible_ = false;
    bool baseVisible_ = true;
};
} // namespace world
