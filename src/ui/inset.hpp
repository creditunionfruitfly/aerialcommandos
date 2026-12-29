#pragma once
#include "art/pellets.hpp"
#include "camera/rigs.hpp"
#include "gag_data.hpp"
#include "ui/canvas.hpp"
#include <engine/device/pipeline.hpp>

namespace ui {
class Inset {
    // Have the stage resolve visibility and the skeleton first, then keep only
    // the cockpit actor and its loose props. No world geometry or other aircraft.
    struct PilotOnly : engine::stage::Policy {
        explicit PilotOnly(engine::stage::Stage& stage):Policy(stage.policy()) {}
        void configure(unsigned id, const engine::render::Material& material, engine::render::DrawStyle& style) const {
            Policy::configure(id,material,style);
            if((style.layers&art::portraitLayer)==0)style.visible=false;
        }
    };
    unsigned width{},height{};
  public:
    void setup(engine::gpu::Pipeline& pipe, bool performance) {
        width=performance?gag_data::size_on_performance_w:gag_data::size_w;
        height=performance?gag_data::size_on_performance_h:gag_data::size_h;
        const engine::gpu::RenderTarget image{.width=width,.height=height};
        pipe.setTargets({&image,1});
    }
    void paint(Canvas& c) const {
        using namespace gesture;
        const float w=std::clamp(c.w*screen_fraction,screen_min_width,screen_width);
        const float h=w*float(height)/float(width);
        const float t=c.h-screen_above-h;
        const auto l=screen_padding;
        const auto r=screen_border;
        c.rect(l-r,t-r-screen_label,w+2*r,h+2*r+screen_label,ink,r);
        c.rect(l,t-r-screen_label,r,screen_label,amber);
        c.label("COMMANDO",l+r*4,t-screen_label,display::small,white,Canvas::Align::left,1);
        c.hud.target(0,glm::vec4(l,t,w,h)*c.scale);
    }
    void draw(engine::gpu::Pipeline& pipe,engine::stage::Stage& stage,const sim::State& jet,
              float time,const engine::gpu::Lighting& light,engine::gpu::Effects effects) const {
        const auto seat=flight_camera::pilot(jet).view(float(width)/float(height),clipping::near_m,clipping::far_m);
        const engine::render::ViewInput view{.camera=seat,.width=width,.height=height,.time=time,
                                            .sampling=engine::render::Sampling::temporal};
        effects.finish.blur({});
        pipe.renderTo(0,view,light,effects,PilotOnly(stage));
    }
};
} // namespace ui
