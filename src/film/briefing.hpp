#pragma once
#include "art/controls.hpp"
#include "sound/mix.hpp"
#include "film/skip.hpp"
#include "film/first-pose.hpp"
#include "camera/rigs.hpp"
#include "ui/canvas.hpp"

namespace film {
class Briefing {
    struct Officer;
    std::shared_ptr<Officer> colonel;
    engine::stage::Object actor,stairs,cover;
    engine::camera::Film cut;
    std::size_t base{};
    int speaker{-1};
    Skip skip;
  public:
    bool active() const {return cut.playing();}
    float time() const {return cut.time();}
    std::string_view shot() const;
    void load(host::World& world);
    void begin(host::World& world,const sim::State& jet,int mission=1);
    void showOfficer(engine::stage::Stage& stage,bool visible) const;
    void end(host::World& world,art::Controls& pilot);
    bool update(FirstPose::Step step,host::World& world,art::Controls& pilot,audio::Deck& deck,
                flight_camera::Rigs& views,const ui::Options& options);
    void paint(ui::Canvas& c,const audio::Deck& deck,bool captions,bool delayed) const;
};

void letterbox(ui::Canvas& c,std::string_view line,float skip,bool decoded=false);
} // namespace film
