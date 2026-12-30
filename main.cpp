#include "actions.hpp"
#include "art/controls.hpp"
#include "art/livery.hpp"
#include "art/sortie.hpp"
#include "film/briefing-cast.hpp"
#include "film/opening.hpp"
#include "game/reveal.hpp"
#include "game/replay.hpp"
#include "game/session.hpp"
#include "host/game.hpp"
#include "host/state.hpp"
#include "host/world.hpp"
#include "moves.hpp"
#include "platform/coverage.hpp"
#include "platform/flight.hpp"
#include "platform/fullscreen.hpp"
#include "render/photograph.hpp"
#include "raster.hpp"
#include "render/morning.hpp"
#include "sound/mix.hpp"
#include "ui/flight.hpp"
#include "ui/guidance.hpp"
#include "ui/outbound.hpp"
#include "ui/inset.hpp"
#include "views.hpp"
#include "world/florida.hpp"
#include "world/geo.hpp"
#include "world/stream.hpp"
#include <engine/render/open-sky.hpp>
#if __has_include(<engine/render/origin.hpp>)
#include <engine/render/origin.hpp>
#endif

using namespace engine;
using Page=ui::Page;
using Command=ui::Action;

class Commandos final : public host::Game {
    gpu::Config config;
#ifdef _WIN32
    platform::Fullscreen fullscreen;
#endif
    std::filesystem::path content;
    host::World world;
    ::world::Florida scenery;
    std::array<art::Airframe,art::Airframe::packs.size()> aircraft;
    engine::stage::Object airframe;
    std::shared_ptr<art::Controls> rig;
    art::Sortie sortie;
    art::Livery livery;
    art::Pellets pellets;
    ui::Inset inset;
    ::film::Briefing brief;
    ::film::FirstPose briefStart;
    ::film::Opening intro;
    ::game::Reveal reveal;
    ::game::Replay replay;
    input::Actions player{*host::devices,actions()}, navigation{*host::devices,ui::navigation()};
    ::game::Session session;
    ::game::Saves saves;
    ui::FlightHud hud;
    ui::Menu menu;
    ui::Canvas canvas;
    audio::Deck deck;
    raster::Controls controls;
    materials::Environment sky=host::makeSky();
    render::OpenSky morning;
    std::unique_ptr<gpu::Pipeline> pipeline;
    photography::ExposureLock photoExposure;
    Views views;
#ifndef __EMSCRIPTEN__
    const host::Preset automatic=host::preset;
#endif
    double behind{};
    bool flying=false,reading=false,viewReady=false;
    bool warmingGround=!host::quiet;
#ifdef RAYSYNAPSE_CONTINUOUS_PROBES
    bool continuousProbes=false;
#endif
    bool playing() const {return flying&&!menu.active()&&!views.photo&&!brief.active()&&!intro.active()&&!reveal.active();}

    void selectAircraft() {
        auto& plane=aircraft.at(std::size_t(session.shown.jet));
        if(rig&&rig!=plane.pilot)(void)world.stage.show(airframe,false);
        rig=plane.pilot;
        airframe=plane.object;
        rig->jet=session.shown;
        rig->load(session.fight);
        (void)world.stage.show(airframe,!session.shown.bailed);
    }
    void place(float elapsed=0.f) {
        const auto& jet=replay.active()?replay.frame.jet:session.shown;
        const auto& scene=replay.active()?replay.frame.fight:reveal.active()?reveal.staged:session.fight;
        const auto sceneTime=replay.active()?replay.frame.time:session.shownTime;
        rig->jet=jet;
        rig->load(scene);
        if(!brief.active()) {
            rig->time=float(sceneTime);
            rig->action=reveal.active()&&reveal.portrait()?::game::bossGesture(reveal.time()):
                                                          ::game::gestureAt(scene.bottle);
        }
        const auto model=jetPose(jet);
        pellets.place(world.stage,rig->action,model);
        (void)world.stage.move(airframe,model);
        // Set visibility after the director advances but before Stage::update.
        // Hidden clips keep time and resume with fresh motion history.
        ::film::BriefingCast cast;
        if(brief.active() && menu.options.quality==0 && host::preset==host::Preset::low) {
            cast=::film::briefingCast(brief.shot(),platform::automaticAspect(),jet,session.fight,session.origin);
        }
        if(brief.active())brief.showOfficer(world.stage,cast.officer);
        const bool showJet=cast.aircraft&&!jet.bailed;
        if(world.stage.visible(airframe)!=showJet)(void)world.stage.show(airframe,showJet);
        livery.place(world.stage,airframe,jet.jet,saves.pilot.livery,showJet);
        const auto lag=replay.active()?replay.frame.lag:
            float(std::clamp(double(session.current.ticks)*sim::tick-session.shownTime,0.,double(sim::tick)));
        views.lag=lag;
        using Tanker=art::Sortie::TankerView;
        const bool closeUp=reveal.active()&&reveal.portrait()&&!views.photo;
        const auto tanker=closeUp?Tanker::hidden:!brief.active()?Tanker::flight:
                          cast.tanker?Tanker::boarding:Tanker::hidden;
        sortie.place(scene,jet,session.origin,lag,elapsed,tanker);
        const auto centre=reveal.active()&&!reveal.portrait()?scene.vessels[2].position:jet.position;
        scenery.place(world.stage,centre+session.origin,session.origin,sceneTime,unsigned(host::preset));
        if(auto result=world.animate(elapsed);!result)problem=result.message();
    }
    void prepare() {
        livery.reset();
        scenery.load(world.stage,content);
        for(std::size_t i=1;i<world.models.size();++i)(void)world.stage.show(world.models[i].object,false);
        sortie.load(world,content);
        pellets.load(world.stage);
        rig.reset();
        for(std::size_t i=0;i<aircraft.size();++i) {
            const auto& actor=art::imported(world,art::Airframe::packs[i]);
            (void)world.stage.layers(actor.object,1u|art::portraitLayer);
            (void)world.stage.show(actor.object,false);
            aircraft[i]={actor.object,art::bind(world,actor,sim::Jet(i))};
        }
        canvas.art.load(world,content);
        (void)world.stage.show(world.ground,false);
        selectAircraft();
        brief.load(world);
        intro.load(world);
        place();
    }
    // prepare() placed one view at Fort Loofah. Finish its terrain request
    // behind the title, or after the campaign decoder has delivered a frame.
    void warmGround(float elapsed,float previousTime) {
        if(elapsed<=0)return;
        if(intro.active()) {
            if(intro.replay()||!intro.decoded()||elapsed>sim::tick||
               previousTime<=0||intro.time()<=previousTime)return;
        } else {
            const bool startupMenu=menu.page==Page::title||menu.page==Page::campaign||menu.page==Page::confirm;
            if(!viewReady||!startupMenu)return;
        }
        static const auto runway=sim::onRunway().position;
        warmingGround=scenery.warmGround(world.stage,runway);
    }
    void graphics(bool initial=false) {
        auto& o=menu.options;
        if(host::quiet)return;
        if(o.quality>0)host::preset=host::Preset(std::min(2,o.quality-1));
#ifndef __EMSCRIPTEN__
        else host::preset=automatic;
#endif
        // Auto on the web belongs to the host's adapter tuner. The startup
        // tier can be a saved manual choice, including after a page reload.
        const auto focus=o.quality==0&&platform::browser()?raster::Focus::compact:raster::Focus::layered;
        const bool rebuild=raster::sampling.select(o.samples(),o.upscale!=0,raster::upscaler,initial,focus);
        if(initial) {
            controls.active=host::preset;
            return;
        }
        // Reserve the scaler before choose() sets a mode on the new pipeline.
        if(rebuild)controls.reload(pipeline,world,config,sky);
        choose();
        platform::quality(o.quality);
    }
    void page(Page next) {
        menu.show(next,flying,flying&&session.fight.campaign,flying&&session.fight.sparring);
        platform::active(playing(),flying&&session.fight.campaign,flying);
    }
    void setOrigin(glm::vec3 old) {
        raster::origin=session.origin;
        if(session.origin==old)return;
#ifdef RAYSYNAPSE_SHIFT_ORIGIN
        engine::shiftOrigin(old-session.origin,world.stage,views.cameras,*pipeline);
#else
        views.cameras.cut();
#endif
    }
    void takeoff() {
        warmingGround=false;
        const auto old=session.origin;
        const bool boarding=session.onRamp;
        session.depart(saves);
        if(boarding) {
            setOrigin(old);
            selectAircraft();
            sortie.reset();
            scenery.resetWater(session.shownTime);
        }
        views.reset();
        views.update(session.shown,session.fight,menu.options,0);
        place();
        deck.launch(session.fight);
        if(session.fight.mission==1&&session.fight.beat==sim::Beat::departure)deck.say("m01.takeoff.01",true);
        page(Page::none);
    }
    void screening(bool fromExtras) {
        deck.silence();
        views.reset();
        intro.begin(config.window,content.parent_path(),menu.options,fromExtras);
        platform::active(false,!fromExtras,true);
    }
    void briefing() {
        warmingGround=false;
        deck.brief(session.fight.mission);
        views.reset();
        rig->jet=session.shown;
        brief.begin(world,session.shown,session.fight.mission);
#ifdef __EMSCRIPTEN__
        briefStart.begin(!host::quiet);
#endif
        page(Page::none);
    }
    void launch(Command what,bool showBriefing=false,int chapter=1,bool fullApproach=false) {
        if((what==Command::continueGame||what==Command::advanceMission)&&
           !::game::chapters.resume(saves.pilot))return;
        if(what==Command::startMission&&!::game::chapters.includes(chapter))return;
        replay.reset();
        menu.hasPass=false;
        const auto old=session.origin;
        session.start(what,menu,saves,flying,chapter,fullApproach);
        sortie.prepare(session.fight.mission);
        const bool scene=session.fight.campaign&&(showBriefing||(!host::quiet&&session.needsBriefing));
        if(scene)session.board();
        selectAircraft();
        sortie.reset();
        setOrigin(old);
        scenery.resetWater(session.shownTime);
        views.photo=false;
        views.reset();
        if(what!=Command::checkpoint)views.view=flight_camera::View::chase;
        hud.waypoint=what==Command::flyTo || (what==Command::resumeFree&&menu.destination!=0);
        hud.noticeLeft=0;
#ifdef __EMSCRIPTEN__
        if(!host::quiet&&EM_ASM_INT({return navigator.platform.startsWith('Win')?1:0;})&&
           !host::settings().get("tips.shift",false)) {
            hud.message("Hold "+ui::pairKey(player,Do::throttle,true)+" for power. Five Shift taps may open Sticky Keys.");
            host::settings().set("tips.shift",true);
        }
#endif
        flying=true;
        const bool newCampaign=!host::quiet&&what==Command::newGame;
        if(newCampaign&&features::opening_film) {
            screening(false);
            page(Page::none);
        } else if(scene)briefing();
        else takeoff();
    }
    void title() {
        if(flying)session.remember(saves,menu.destination);
        flying=false;
        views.photo=false;
        page(Page::title);
        deck.playTitle();
    }
    void bestPass() {
        replay.play(views,session.origin);
        sortie.reset();
        scenery.resetWater(replay.frame.time);
    }
    void menuInput(const input::State& nav) {
        if(reading)return;
        const auto result=menu.step(nav,player,saves,canvas);
        if(result.changed)deck.gains(menu.options);
        if(result.graphics)graphics();
        if(result.confirm||result.select)deck.menu(result.confirm);
        switch(result.action) {
            case Command::launch:case Command::runway:case Command::approach:
            case Command::flyTo:case Command::resumeFree:case Command::range:
            case Command::newGame:case Command::continueGame:case Command::finish:
            case Command::checkpoint:launch(result.action);break;
            case Command::startMission:case Command::advanceMission:
                launch(result.action,false,result.argument);break;
            case Command::equip:
                saves.pilot.equip(std::size_t(result.argument),result.direction);
                saves.request();break;
            case Command::reel:screening(true);break;
            case Command::watchPass:bestPass();break;
            case Command::waypoint:hud.waypoint=true;page(Page::none);break;
            case Command::close:page(Page::none);break;
            case Command::backToTitle:title();break;
            case Command::savePosition:session.remember(saves,menu.destination);page(Page::none);break;
            case Command::photo:views.enterPhoto(session.shown);page(Page::none);break;
            default:break;
        }
    }
    void tick(const input::State& k,const input::State& nav) {
#ifdef _WIN32
        if(!host::quiet&&!reading&&nav.pressed(ui::Key::fullscreen))fullscreen.toggle(config.window,content.parent_path());
#endif
        auto& f=session.fight;
        if(intro.active()||brief.active()||replay.active())return;
        if(reveal.active()&&!views.photo) {
            if(features::photo&&nav.pressed(ui::Key::photo))views.enterPhoto(reveal.photoSubject(session.shown));
            return;
        }
        if(!viewReady&&flying&&!host::quiet) {
            // Keep the aircraft still while Auto replaces its pipeline. A
            // short press can begin and end before the next visible frame.
            if(playing()) {
                if(k.pressed(Do::pause))page(Page::pause);
                else views.input(k,nav,f);
            }
            return;
        }
        // The starter records digit keys but not Z. Exercise the identical cycle.
        if(host::quiet&&nav.pressed(ui::Key::testView))views.cycle();
        if(host::quiet&&!reveal.active()&&nav.pressed(ui::Key::reel)) {screening(true);return;}
        if(menu.active()) {
            menuInput(nav);
            return;
        }
        hud.sample(k,player,menu.options.invert);
        if(views.photo) {
            if(k.pressed(Do::pause)||nav.pressed(ui::Key::back)||nav.pressed(ui::Key::photo)) {
                views.photo=views.snap=false;
                if(reveal.active())reveal.resume(views);
                page(Page::none);
            } else {
                auto& o=menu.options;
                if(menu.photo.toggle(o.photos,nav.pressed(ui::Key::photoLight),nav.pressed(ui::Key::photoFilter),
                                     o.samples(),o.upscale)&&!host::quiet)o.write();
                views.framePhoto(nav,reveal.photoSubject(session.shown));
                if(!menu.photo.captureReady())views.snap=false;
            }
            return;
        }
        if(k.pressed(Do::pause)){page(Page::pause);return;}
        if(nav.pressed(ui::Key::chart)&&!f.campaign&&!f.sparring){page(Page::chart);return;}
        if(nav.pressed(ui::Key::photo)&&features::photo){
            views.enterPhoto(session.shown);
            return;
        }
        if(host::quiet&&nav.pressed(ui::Key::accept)&&features::campaign&&!f.campaign) {
            // Recorded flights use the starter's small replay key set.
            if(nav.down(ui::Key::left))menu.options.mode=sim::Mode::sim;
            if(features::act_one) {
                constexpr std::array keys{ui::Key::reel2,ui::Key::reel3,ui::Key::reel4,ui::Key::reel5};
                for(std::size_t i=0;i<keys.size();++i)if(nav.down(keys[i])) {
                    launch(Command::startMission,nav.down(ui::Key::up),int(i)+2,nav.down(ui::Key::down));
                    return;
                }
            }
            launch(nav.down(ui::Key::right)?Command::range:Command::newGame,nav.down(ui::Key::up));
            return;
        }
        if(session.retry(k)) {launch(Command::checkpoint);return;}
        views.input(k,nav,f);
        hud.board=k.down(Do::squad);
        hud.noticeLeft=std::max(0.f,hud.noticeLeft-sim::tick);
        const auto in=session.read(k,menu.options.invert);
        auto buttons=session.triggers(k,deck.order());
        if(host::quiet&&f.mission>=sim::campaign::swans) {
            buttons.missile|=nav.pressed(ui::Key::recordV);
            buttons.orange|=nav.pressed(ui::Key::recordG);
            buttons.lock|=nav.pressed(ui::Key::recordT);
            buttons.flares|=nav.pressed(ui::Key::recordF);
        }
        views.beforeTick(f);
        const bool wasBoss=sim::campaign::boss(f);
        session.simulate(in,buttons,saves,menu.destination);
        if(features::act_one&&f.campaign)replay.record(session.current,f,session.origin);
        scenery.waterStep(sim::tick);
        for(const auto& splash:scenery.splashes())deck.splash(splash.at-session.origin);
        for(int i=0;i<f.eventCount;++i) {
            const auto& event=f.events[std::size_t(i)];
            sortie.event(event,f,session.origin);
            if(event.cue!=sim::Cue::splash)continue;
            const auto position=event.position+session.origin;
            if(::world::height(position.x,position.z)<=0)
                scenery.impact(position,event.speed,event.subject==int(sim::Shot::orange));
        }
        for(const auto& v:f.vessels)
            if(v.active&&!v.flat&&(v.kind==sim::Kind::barge||v.kind==sim::Kind::peelboat||v.kind==sim::Kind::bigPeel))
                scenery.wake(v.position+session.origin,v.velocity,2*v.hull[0].radius);
        deck.step(session.current,session.previous,in,f);
        if(!wasBoss&&sim::campaign::boss(f)&&f.result==sim::Result::flying) {
            session.previous=session.shown=session.current;
            session.shownTime=double(session.current.ticks)*sim::tick;
            reveal.begin(f,views,deck);
            platform::active(false,true,true);
            return;
        }
        if(session.current.body.guard>0)hud.message("Terrain clearance");
        else if(!f.campaign&&!f.sparring&&(buttons.guns||buttons.missile||buttons.orange))
            hud.message("Free Flight    /    Weapons safe");
        if(f.result!=sim::Result::flying) {
            session.debrief(menu,saves);
            menu.hasPass=menu.victory&&replay.prepare(session.origin);
            if(menu.hasPass)bestPass();
            platform::active(false,false);
        }
    }
  public:
    Commandos(const gpu::Config& device,const std::filesystem::path& root)
        :config(device),content(root),world(root),canvas(root),deck(root) {
        if(!host::quiet) {
            const auto keys=host::settings().get("controls","");
            if(!keys.empty())ui::loadFlightBindings(player,keys);
        }
        deck.gains(menu.options);
        if(host::quiet){flying=true;page(Page::none);}else title();
        graphics(true);
        raster::origin=glm::vec3(0.f);
        prepare();
        pipeline=std::make_unique<gpu::Pipeline>(world.stage.scene(),config,raster::prepared(sky,world.stage.scene()));
        choose();
        views.update(session.shown,session.fight,menu.options,0);
    }
    gpu::Pipeline& renderer() override {return *pipeline;}
    bool escape() override {return true;}
    void choose() override {
        platform::holdView();
        controls.choose(*pipeline,problem);
        photography::read(menu.photo,*pipeline);
        inset.setup(*pipeline,host::preset==host::Preset::low);
        viewReady=false;
#ifdef GAME_UPSCALING
        if(!host::quiet&&raster::sampling.upscalePrepared)pipeline->setUpscale({.mode=gpu::UpscaleMode(menu.options.upscale)});
#endif
    }
    void leave() override {
        if(flying)session.remember(saves,menu.destination);
        saves.leave();
    }
    void reload(host::Saved saved) override {
        if(saved==host::Saved::sounds){deck.sounds.reload();return;}
        world.reload(content,saved!=host::Saved::values);
        prepare();
        controls.reload(pipeline,world,config,sky);
        choose();
    }
    host::Input script(unsigned frame) override {
        const auto right=1u<<unsigned(host::Key::d);
        return {.held=frame<unsigned(display::smoke_turn_s*easy::tick_hz)?right:0u};
    }
    void update(const host::Input&,float seconds) override {
        player.update(); navigation.update();
        controls.output.seconds=seconds;
        menu.sampleAxes();
        saves.advance(seconds,playing());
        reading=menu.hearing(player);
        if(!viewReady&&flying&&!host::quiet) {
            // The web player restarts its frame clock at zero after shader
            // compilation. Drain pending edges even on that first frame,
            // before the input library discards events from a long pause.
            const auto& k=player.step(0);
            const auto& nav=navigation.step(0);
            tick(k,nav);
        } else behind+=seconds;
        while(behind>=sim::tick) {
            const auto& k=player.step(sim::tick);
            const auto& nav=navigation.step(sim::tick);
            tick(k,nav);
            behind-=sim::tick;
        }
        const auto previousTime=warmingGround&&intro.decoded()?intro.time():0.f;
        if(intro.active()) {
            const float filmStep=viewReady||host::quiet||intro.decoded()?seconds:0.f;
            if(!intro.update(filmStep,world,views,menu.options)) {
                if(!intro.replay())briefing();
                else if(host::quiet)takeoff();
                else {
                    deck.playTitle();
                    if(intro.unavailable())menu.filmUnavailable();
                    platform::active(false,false,false);
                }
            }
        }
        if(brief.active()) {
            const auto step=briefStart.advance(seconds,viewReady||host::quiet,
                                               !briefStart.preparing()||pipeline->compiling()==0);
            if(brief.update(step,world,*rig,deck,views,menu.options))place(step.scene);
            else {briefStart.cancel();takeoff();}
        } else if(replay.active()) {
            deck.time(seconds);
            if(replay.update(seconds,views,menu.options.steady)) {
                scenery.waterStep(replay.delta);
                place(replay.delta);
            } else {
                session.shown=session.current;
                session.shownTime=double(session.current.ticks)*sim::tick;
                sortie.reset();
                scenery.resetWater(session.shownTime);
                views.update(session.shown,session.fight,menu.options,0);
                place();
            }
        } else if(reveal.active()&&!views.photo) {
            if(reveal.update(seconds,session.shown,views,deck,menu.options.steady)) {
                if(!reveal.portrait()) {
                    scenery.waterStep(reveal.delta);
                    const auto& sub=reveal.staged.vessels[2];
                    const auto at=sub.position+session.origin;
                    if(reveal.spray)for(int i=0;i<sub.chambers;++i) {
                        const auto point=sim::center(sub,sub.hull[std::size_t(i)])+session.origin;
                        scenery.impact({point.x,0,point.z},reveal_data::spray_mps,false);
                    }
                    if(at.y>=0)scenery.wake(at,sub.velocity,2*sub.hull[0].radius);
                }
                place(reveal.rigElapsed());
            } else {
                scenery.resetWater(session.shownTime);
                views.update(session.shown,session.fight,menu.options,0);
                place();
                page(Page::none);
            }
        } else if(playing()) {
            const auto old=session.origin;
            if(session.rebase()!=glm::vec3(0.f))setOrigin(old);
            // The interpolator, director, models, sky and water share one clock.
            const auto elapsed=session.interpolate(behind);
            if(session.rescued) {
                session.rescued=false;
                scenery.resetWater(session.shownTime);
                views.reset();
                views.update(session.shown,session.fight,menu.options,0);
                hud.message("Rescued    /    Fort Loofah");
            }
            place(elapsed);
            if(elapsed>0)views.update(session.shown,session.fight,menu.options,elapsed);
        } else if(views.photo) {
            views.update(reveal.photoSubject(session.shown),session.fight,menu.options,seconds);
            scenery.place(world.stage,views.cameras.shown().eye+session.origin,session.origin,session.shownTime,unsigned(host::preset));
        }
        const bool stopped=!playing()&&menu.page!=Page::debrief&&(!reveal.active()||views.photo);
        const auto& subject=replay.active()?replay.frame.jet:session.shown;
        deck.render(subject,replay.active()?replay.frame.fight:session.fight,
                    !replay.active()&&(reveal.active()?reveal.portrait():views.inside()),stopped);
        deck.sounds.listen(views.cameras.shown().view(1.f),0,subject.position);
        deck.sounds.update(seconds);
        if(warmingGround)warmGround(seconds,previousTime);
    }
    void draw(unsigned width,unsigned height) override {
        pipeline->resize(width,height);
        const bool portrait=playing() && session.fight.bottle.visible && !menu.options.steady
            && !views.cameras.live(flight_camera::View::portrait);
        if(menu.page==Page::hangar)menu.swatches=livery.swatches(world.stage,saves.pilot.livery);
        (void)world.stage.sync(*pipeline);
        canvas.begin(width,height);
        const auto& jet=replay.active()?replay.frame.jet:session.shown;
        const auto shot=views.cameras.frame(width,height);
        if(intro.active())intro.paint(canvas,menu.options.captions);
        else if(brief.active())brief.paint(canvas,deck,menu.options.captions,briefStart.delayed());
        else if(reveal.active()&&!views.photo)reveal.paint(canvas,deck,menu.options.captions);
        else if(replay.active())replay.paint(canvas,menu.options.captions?deck.caption():std::string_view{});
        else if(menu.active())menu.draw(canvas,player,saves,jet,session.origin,deck.blocked());
        else {
            hud.caption=deck.caption();
            hud.draw(canvas,shot.camera,jet,session.fight,session.origin,menu,views,saves,hud.inputs(player),player);
        }
        if(portrait)inset.paint(canvas);
        canvas.feedback(problem);
        // Request the first flight camera while the opaque menu still covers
        // the scene. A real-time briefing waits for the first completed view.
#ifdef RAYSYNAPSE_CONTINUOUS_PROBES
        continuousProbes=false;
#endif
        if(intro.decoded()||(!flying&&!intro.active()&&viewReady)) {
            pipeline->present(canvas.hud);
            if(viewReady)platform::submitted(menu.page==Page::video);
            return;
        }
        const bool closeUp=(!replay.active()&&views.inside())||views.photo||brief.active()||portrait||
                           (reveal.active()&&reveal.portrait());
        const auto change=views.cameras.changed();
        const bool sameShot=change==camera::Change::none||change==camera::Change::blend;
        if(!sameShot)controls.sunFit.reset();
        auto effects=raster::frame(jet.position,false,controls.output,*pipeline,controls.sunFit,closeUp);
#ifdef RAYSYNAPSE_CONTINUOUS_PROBES
        // The same flight can pause or blend while its probe grid settles.
        // A new shot or chart jump still needs the full lighting reset.
        if(flying&&!intro.active()&&!brief.active()&&!views.photo&&raster::bounces()) {
            continuousProbes=sameShot;
            effects.diffuseLight=gpu::DiffuseLight::probes;
            effects.continuousProbes=continuousProbes;
        }
#endif
        const int skyMission=features::act_one&&flying&&!brief.active()?session.fight.mission:0;
        if(!intro.active()) {
            const auto tier=host::preset==host::Preset::low?render::SkyTier::low:
                            host::preset==host::Preset::medium?render::SkyTier::medium:render::SkyTier::high;
            morning=daylight_sky::morning(jet.position,session.origin,session.shownTime,tier,skyMission);
            effects.openSky=morning;
        }
        effects.packedMotion=true;
        effects.finish.blur(shot.blur);
        const float time=intro.active()?intro.time():brief.active()?brief.time():
                         float(replay.active()?replay.frame.time:session.shownTime);
        const auto still=menu.photo.plan(views.photo,menu.options.photos,raster::sampling.count,menu.options.upscale,
                                         views.photo?photography::revision(scenery):0);
        photography::apply(effects,still,session.origin);
        const render::ViewInput view{.camera=shot.camera,.width=width,.height=height,.time=time,
                                     .sampling=still.enabled?render::Sampling::single:render::Sampling::temporal,
                                     .shot=shot.number};
        pipeline->setHud(canvas.hud);
        if(intro.active()) {
            observed.draw(*pipeline,view,intro.light(),effects,::film::Screening(world.stage),raster::level().cascades);
        } else {
            scenery.paintWater(*pipeline);
            auto light=raster::lighting(world);
            daylight_sky::expose(effects,light,skyMission);
            photoExposure.apply(still.enabled,light.exposure,[&]{return pipeline->exposure();});
            if(portrait)inset.draw(*pipeline,world.stage,jet,time,light,effects);
            observed.draw(*pipeline,view,light,effects,world.stage.policy(),raster::level().cascades);
        }
        if(!viewReady&&!pipeline->openSkyState().cloudsComing) {
            // A view without an upscaler always reports zero upscale dimensions.
            if(!raster::sampling.upscalePrepared)viewReady=pipeline->compiling()==0;
            else {
                const auto state=pipeline->upscaleState();
                viewReady=state.outputWidth!=0&&!state.preparing;
            }
        }
        photography::read(menu.photo,*pipeline,views.photo,still);
        if(viewReady)platform::submitted(menu.page==Page::video);
        platform::recordCoverage(scenery.revision());
        if(views.snap) {
            views.snap=false;
            if(menu.photo.captureReady()) {
                platform::photograph(*pipeline);
                deck.camera();
            }
        }
    }
    void inspect(host::StateSnapshot& out) const override {
        host::fillState(out,world,observed,{},views.cameras.why());
        if(!out.hudLines.empty())out.hudLines.erase(out.hudLines.begin());
    }
    void state(host::StateWriter& out) const override {
        const auto& f=session.fight;
        const auto& jet=session.shown;
        out.text("commit",GAME_COMMIT);
        out.text("aircraft",ui::Options::plane(jet.jet));
        out.integer("mountedOranges",rig->oranges);out.integer("mountedMissiles",rig->missiles);
        int visible=0;
        for(const auto& plane:aircraft)visible+=int(world.stage.visible(plane.object));
        out.integer("visibleAircraft",visible);
        out.text("selectedAircraft",ui::Options::plane(menu.options.aircraft));
        photography::report(out,menu.photo,menu.options.photos);
        if(views.photo)out.vec3("photoEye",views.cameras.shown().eye+session.origin);
        out.flag("viewReady",viewReady);
#ifdef RAYSYNAPSE_CONTINUOUS_PROBES
        out.flag("continuousProbes",continuousProbes);
#endif
        out.flag("briefPreparing",briefStart.preparing());
        out.flag("movie",intro.decoded());
        out.flag("filmReady",features::opening_film);
        out.text("scene",intro.active()?intro.shot():brief.active()?brief.shot():reveal.active()?reveal.shot():
                 replay.active()?replay.shot():std::string_view{});
        out.number("sceneSeconds",intro.active()?intro.time():brief.active()?brief.time():reveal.active()?reveal.time():
                   replay.active()?replay.time():0);
        out.text("mode",intro.active()?"opening":brief.active()?"briefing":!flying?"title":views.photo?"photo":
                 reveal.active()?"boss":replay.active()?"replay":menu.active()?"paused":jet.mode==sim::Mode::sim?"sim":"easy");
        out.flag("hasPass",menu.hasPass);
        out.text("page",menu.currentPage());out.text("selected",menu.selectedLabel());
        if(menu.page==Page::campaign)out.text("menuHint",menu.description());
        out.text("camera",views.cameras.why());out.integer("guesses",views.guesses);
        out.flag("upscalePrepared",raster::sampling.upscalePrepared);
        out.flag("compactFocus",raster::sampling.focus==raster::Focus::compact);
        out.integer("samples",raster::sampling.count);out.integer("tier",int(host::preset));
        out.text("actions",hud.inputs(player));
        out.integer("ticks",std::int64_t(session.current.ticks));
        out.vec3("position",jet.position+session.origin);
        out.vec3("sun",morning.sun);out.number("skySeconds",morning.time);
        out.vec3("origin",session.origin);out.integer("shifts",session.shifts);
        out.number("speed_mps",jet.speed); out.number("heading_rad",jet.heading);
        out.number("climb_rad",jet.climb);
        out.integer("outbound",int(f.route.phase));
        out.integer("station",f.route.station);
        out.number("rearm",f.stock.rearm);
        out.flag("highRoute",f.route.high);
        const bool inMission=playing()&&!replay.active()&&f.mission>=sim::campaign::swans&&f.result==sim::Result::flying;
        const bool routeGuide=inMission&&sim::outbound::guided(f);
        out.flag("routeGuide",routeGuide);
        if(routeGuide) {
            const auto guide=::game::outboundGuide(jet,f);
            out.text("guidePrompt",ui::outboundCommand(guide));
            if(menu.options.hints||jet.stall||jet.bailed||f.hud.incoming)
                out.text("advice",ui::outboundAdvice(guide,jet,f,menu.options,player));
            out.flag("routeChoice",guide.task==::game::RouteGuide::Task::choose);
            out.number("waypointHeight_m",guide.altitude);
        } else if(inMission) {
            const auto guide=::game::guidance(jet,f);
            out.text("guidePrompt",ui::guidePrompt(guide,f,menu.options.metric,player));
            out.number("targetBearingOffset_deg",guide.angle);
            if(menu.options.hints||jet.stall||jet.bailed||f.hud.incoming)
                out.text("advice",ui::direction(guide,jet,f,menu.options.invert,player));
            out.number("waypointHeight_m",guide.altitude);
        } else if(playing()&&!replay.active()&&f.result==sim::Result::flying&&
                  (menu.options.hints||jet.stall||jet.bailed||f.hud.incoming)) {
            out.text("advice",f.campaign?ui::trainingAdvice(jet,f,session.origin,menu.options.metric,menu.options.invert,player):
                                          ui::flightAdvice(jet,f,menu.options.metric,menu.options.invert,player));
        }
        out.number("bank_rad",jet.bank); out.number("throttle",jet.throttle);
        out.number("gear",jet.gear);out.number("gearTarget",jet.body.gearTarget);
        out.number("flaps",jet.flaps);out.number("flapTarget",jet.body.flapTarget);
        out.flag("returning",f.returning);out.flag("grounded",jet.grounded);
        out.flag("landed",jet.landed);out.flag("bailed",jet.bailed);
        out.integer("destination",menu.destination);
        if(menu.chart()) {
            const auto& place=::world::places()[std::size_t(menu.destination)];
            out.text("chartID",place.id);
            out.number("chartElevation_m",place.position.y);
        }
        out.flag("campaign",f.campaign&&flying);out.integer("beat",int(f.beat));
        out.integer("mission",flying?f.mission:0);out.integer("gate",f.hud.gate);
        if(menu.options.hints&&f.campaign)out.integer("duckHint",int(::game::duckHint(jet,f)));
        out.flag("secret",f.secret);out.flag("safe",!sim::campaign::armed(f));
        out.flag("dropReady",f.hud.inBasket);out.number("releaseIn",f.hud.releaseIn);
        out.flag("obstructed",f.hud.obstructed);out.integer("chamber",f.hud.chamber);
        out.integer("reason",int(f.reason));out.number("reveal",reveal.active()?reveal.staged.reveal:f.reveal);
        out.flag("range",f.sparring&&flying);out.integer("target",f.hud.target);out.number("lock",f.stock.lock);
        out.integer("wakeRows",scenery.peakWakeRows());
        out.integer("hits",f.hits);out.integer("impacts",f.impacts);
        out.integer("missiles",f.stock.missiles);out.integer("oranges",f.stock.oranges);
        out.integer("peels",f.stock.flares);out.number("juice",jet.juice);
        out.number("cheeks",rig->action.cheeks);
        out.flag("wholeBottle",rig->action.boss);out.number("bottleFill",rig->action.fill);
        out.number("ear",rig->action.ear);out.number("eyes",rig->action.eyes);
        out.number("rolling",session.current.speed);out.text("caption",intro.active()?intro.caption():deck.caption());
        out.integer("hulls",sortie.hulls());out.integer("fruit",sortie.projectiles());
        out.integer("visibleTankers",sortie.visibleTankers());
        out.integer("fleetLoaded",sortie.loaded());out.integer("fleetFailed",sortie.failed());
        // Logical range from the latest CPU pose. A device may coalesce
        // several revisions or replay a larger range after a reset.
        const auto& poses=world.stage.scene().deform;
        const auto vertices=poses.recorded==poses.revision?poses.history[poses.index(poses.revision)].count:0u;
        out.number("poseSpanBytes",double(vertices)*sizeof(render::Vertex));
        out.integer("pops",f.popped);out.integer("score",f.score);
        out.number("bottleSeconds",f.bottle.seconds);out.flag("bottle",f.bottle.visible);out.integer("gulps",f.bottle.mouthfuls);
        out.integer("result",int(f.result));out.integer("medals",f.medals);
        out.text("saveWarning",saves.warning());
        out.flag("logbook",saves.ready);out.flag("bookmark",saves.pilot.freeFlight);
        out.flag("savedCampaign",saves.pilot.campaign);
        out.integer("savedMission",saves.pilot.mission);out.integer("savedBeat",saves.pilot.beat);
        out.integer("savedSection",saves.pilot.section);out.integer("savedStation",saves.pilot.station);
        out.flag("briefPending",saves.pilot.briefPending);
        out.flag("actComplete",saves.pilot.actComplete);
        out.flag("replayMission",session.replayMission());
        for(int n=1;n<=::game::available;++n)out.integer("medals0"+std::to_string(n),saves.pilot.medals[std::size_t(n-1)]);
        out.integer("camouflage",saves.pilot.livery[0]);out.integer("noseArt",saves.pilot.livery[1]);
        out.integer("badge",saves.pilot.livery[2]);
        const auto& cache=::world::streaming();
        out.integer("resident",cache.resident);out.integer("pending",cache.pending);
        out.integer("misses",cache.misses);out.text("lastMiss",cache.lastMiss);
        out.integer("tileRevision",cache.tileRevision);out.text("acceptedTile",cache.acceptedTile);
        out.text("activeTile",cache.activeTile);out.number("groundRevision",double(scenery.revision()));
        out.integer("regionalSoundFailures",deck.regionalFailures());
        out.json("sound",deck.sounds.json());
    }
};

std::unique_ptr<host::Game> host::createGame(const gpu::Config& config,const std::filesystem::path& content) {
    return std::make_unique<Commandos>(config,content);
}
