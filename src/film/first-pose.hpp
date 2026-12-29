#pragma once
#include "cinema_data.hpp"

namespace film {
// WebGPU can compile a shorter camera program only after the first real
// draw asks for it. These variants do not count in Pipeline::compiling().
// Keep drawing the opening pose, with live skip controls, until the host
// reports a short run of ordinary frame intervals. Always give a slower
// device the scene after a bounded number of draws.
class FirstPose {
    bool pending{}, warmed{};
    unsigned draws{}, regular{};
    float waited{};
  public:
    struct Step { float scene, input; };

    void begin(bool enabled) {
        pending=enabled&&!warmed;
        draws=regular=0;
        waited=0;
    }
    void cancel() {pending=false;}
    bool preparing() const {return pending;}
    bool delayed() const {return pending&&waited>=cinema_data::brief_notice_s;}

    Step advance(float seconds,bool viewReady,bool compiled) {
        using namespace cinema_data;
        // The interval at entry belongs to the menu or the film. Measure
        // only intervals after a rendered briefing frame, including zero
        // when the host restarts its clock after compilation.
        if(pending&&draws>0) {
            waited+=seconds;
            const bool normal=viewReady&&compiled&&seconds>0&&seconds<brief_frame_limit_s;
            regular=normal?regular+1:0;
            if(regular>=unsigned(brief_ready_frames)||draws>=unsigned(brief_max_frames)) {
                pending=false;
                warmed=true;
            }
        }
        if(pending)++draws;
        return {pending||!viewReady?0.f:seconds,seconds};
    }
};
} // namespace film
