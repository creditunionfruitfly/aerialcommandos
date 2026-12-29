#pragma once
#include "film/briefing.hpp"
#include "film/player.hpp"
#include "film/reel.hpp"
#include "cinema_data.hpp"

namespace film {
// Use only the five miniature sets and the cast on this layer. Keep the
// aerodrome loaded below it for a clean hand-off at the boarding stairs.
struct Screening : engine::stage::Policy {
    explicit Screening(engine::stage::Stage& stage):Policy(stage.policy()) {}
    void configure(unsigned id,const engine::render::Material& material,engine::render::DrawStyle& style) const {
        Policy::configure(id,material,style);
        if(style.layers!=unsigned(cinema_data::set_layer))style.visible=false;
    }
};

class Opening {
    Player video;
    Reel cut;
    engine::sound::Voice soundtrack;
    std::vector<engine::stage::Object> objects;
    std::vector<bool> visible;
    Skip skip;
    bool running{},extras{},started{};
    void sets(host::World& world);
    void end(host::World& world,audio::Deck& deck);
  public:
    bool active() const {return running;}
    bool replay() const {return extras;}
    bool decoded() const {return video.active();}
    float time() const {return decoded()?float(video.time()):cut.time();}
    std::string_view shot() const;
    std::string_view caption() const;
    engine::gpu::Lighting light() const;
    void load(host::World& world);
    void begin(void* window,const std::filesystem::path& folder,const ui::Options& options,bool replay);
    bool update(float seconds,host::World& world,audio::Deck& deck,flight_camera::Rigs& views,const ui::Options& options);
    void paint(ui::Canvas& canvas,bool captions) const;
};
} // namespace film
