#include "actions.hpp"
#include "art/tangent.hpp"
#include "host/game.hpp"
#include "host/state.hpp"
#include "host/world.hpp"
#include "raster.hpp"
#include "sim/flight.hpp"
#include "site_center.hpp"
#include "title_mix.hpp"
#include "ui/flight.hpp"
#include "views.hpp"

#include <engine/render/open-sky.hpp>
#include <engine/sound/sound.hpp>
#include <glm/gtc/matrix_transform.hpp>

using namespace engine;

class Commandos final : public host::Game {
    gpu::Config config;
    std::filesystem::path content;
    host::World world;
    stage::Object airframe, ocean;
    input::Actions player{*host::devices, actions()};
    ui::FlightHud hud;
    sound::Mixer sounds;
    sound::Voice theme;
    raster::Controls controls;
    materials::Environment sky = host::makeSky();
    render::OpenSky morning;
    std::unique_ptr<gpu::Pipeline> pipeline;
    Views views;
    sim::State previous, current, shown;
    double behind = 0, shownTime = 0;
    bool title = !host::quiet, paused = false;

    void place() {
        using glm::vec3;
        auto pose = glm::translate(glm::mat4(1), shown.position);
        pose = glm::rotate(pose, -shown.heading, vec3(0, 1, 0));
        pose = glm::rotate(pose, shown.climb, vec3(1, 0, 0));
        pose = glm::rotate(pose, -shown.bank, vec3(0, 0, 1));
        (void)world.stage.move(airframe, pose);
        const auto& canopy = world.models.front();
        (void)world.stage.move(canopy.object, glm::translate(pose, loofah::canopy) * canopy.fit);
        (void)world.stage.move(ocean, glm::translate(glm::mat4(1), vec3(shown.position.x, easy::sea_m, shown.position.z)));
    }

    void prepare() {
        (void)world.stage.show(world.ground, false);
        for (auto& material : world.materials(world.models.front())) {
            material.base = {loofah::glass, 1};
            material.roughness = loofah::glass_roughness;
        }
        place();
    }

    void tick(const input::State& keys) {
        hud.sample(keys, player);
        const sim::Input input{-keys.stick(Do::pitch).y, keys.stick(Do::roll).x,
                               keys.axis(Do::yaw), keys.axis(Do::throttle), keys.down(Do::brakes)};
        if (title && (keys.pressed(Do::guns) || input != sim::Input{})) {
            title = false;
            sounds.stop(theme, title_mix::fade_s);
        }
        if (keys.pressed(Do::pause) && !title)
            paused = !paused;
        if (title || paused)
            return;
        previous = current;
        sim::step(current, input);
    }

  public:
    Commandos(const gpu::Config& device, const std::filesystem::path& root)
        : config(device), content(root), world(root), hud(root),
          sounds(root / "sounds", {.volume = host::quiet ? 0.f : 1.f}) {
        airframe = world.stage.spawn(world.stage.load(art::tangent(), "Tangent"));
        ocean = world.stage.spawn(world.stage.load(art::sea(), "Sea"));
        prepare();
        render::placeSky(morning, {.latitude = site_center::lat, .longitude = site_center::lon},
                         {.year = int(loofah::year), .month = int(loofah::month), .day = int(loofah::day),
                          .hour = loofah::hour_utc});
        pipeline = std::make_unique<gpu::Pipeline>(world.stage.scene(), config, raster::prepared(sky, world.stage.scene()));
        raster::select(*pipeline);
        views.update(shown, title, 0);
        if (title)
            theme = sounds.play("title", {.volume = title_mix::gain, .loop = true, .group = sound::groups::music});
    }

    gpu::Pipeline& renderer() override { return *pipeline; }
    bool escape() override { return true; }
    void choose() override { controls.choose(*pipeline, problem); }

    void reload(host::Saved saved) override {
        if (saved == host::Saved::sounds) {
            sounds.reload();
            return;
        }
        world.reload(content, saved != host::Saved::values);
        prepare();
        const auto& scene = world.stage.scene();
        if (saved == host::Saved::shaders || raster::needsLobes(*pipeline, scene) || raster::needsReflections(*pipeline, scene))
            controls.reload(pipeline, world, config, sky);
    }

    host::Input script(unsigned frame) override {
        const auto right = 1u << unsigned(host::Key::d);
        return {.held = frame < unsigned(display::smoke_turn_s * easy::tick_hz) ? right : 0u};
    }

    void update(const host::Input& input, float seconds) override {
        controls.update(input, seconds, *pipeline);
        player.update();
        behind += seconds;
        const bool wasTitle = title;
        while (behind >= sim::tick) {
            tick(player.step(sim::tick));
            behind -= sim::tick;
        }
        // One tick of latency lets the camera and the jet sample exactly the same continuous time.
        if (!title && !paused && current.ticks > 0) {
            const float fraction = float(behind / sim::tick);
            const double time = double(previous.ticks) * sim::tick + behind;
            shown = sim::interpolate(previous, current, fraction);
            place();
            if (time > shownTime || wasTitle)
                views.update(shown, false, float(time - shownTime));
            shownTime = time;
        }
        sounds.update(seconds);
    }

    void draw(unsigned width, unsigned height) override {
        const auto shot = views.cameras.frame(width, height);
        auto effects = raster::frame(shown.position, false, controls.output, *pipeline);
        morning.tier = host::preset == host::Preset::low ? render::SkyTier::low :
                       host::preset == host::Preset::medium ? render::SkyTier::medium : render::SkyTier::high;
        morning.time = float(shownTime);
        effects.openSky = morning;
        const render::ViewInput view{.camera = shot.camera, .width = width, .height = height, .time = float(shownTime),
                                     .sampling = render::Sampling::temporal, .shot = shot.number};
        pipeline->resize(width, height);
        (void)world.stage.sync(*pipeline);
        pipeline->setHud(hud.draw(width, height, shown, title, paused, sounds.state().status == sound::Status::blocked,
                                  hud.inputs(player), problem, controls.status(*pipeline)));
        observed.draw(*pipeline, view, raster::lighting(world), effects, world.stage.policy(), raster::level().cascades);
    }

    void inspect(host::StateSnapshot& out) const override {
        host::fillState(out, world, observed, {}, views.cameras.why());
        if (!out.hudLines.empty()) out.hudLines.erase(out.hudLines.begin()); // Greeting above the HUD clip.
    }
    void state(host::StateWriter& out) const override {
        out.text("commit", GAME_COMMIT);
        out.text("mode", title ? "title" : paused ? "paused" : "easy");
        out.text("actions", hud.inputs(player));
        out.integer("ticks", std::int64_t(current.ticks));
        out.vec3("position", shown.position);
        out.number("speed_mps", shown.speed);
        out.number("heading_rad", shown.heading);
        out.number("bank_rad", shown.bank);
        out.number("throttle", shown.throttle);
        out.json("sound", sounds.json());
    }
};

std::unique_ptr<host::Game> host::createGame(const gpu::Config& config, const std::filesystem::path& content) {
    return std::make_unique<Commandos>(config, content);
}
