// Header-only renderer integration test. The GLM-only cpu preset stays independent.
#include "views.hpp"
#include "game/session.hpp"
#include "missile_data.hpp"
#include "play_data.hpp"
#include "render/morning.hpp"
#include "film/reel.hpp"
#include <engine/render/origin.hpp>
#include <array>
#include <iostream>

// Compare the sky driven by the projected flight position to the declared
// geographic coordinates. A change of origin must not move the wind field.
static bool testSky() {
    using namespace engine::render;
    const glm::vec3 shift{play_data::step_m,0,-play_data::step_m};
    unsigned count=0;
    for (auto anchors:{world::theaters(),world::points()}) for (const auto& pin:anchors) {
        const glm::vec3 at(world::local(pin.point,world::fort()));
        for(int mission=0;mission<=sim::campaign::last;++mission) for (double elapsed:{0.,.25,1.,12.}) {
            const auto& cfg=daylight_sky::departure(mission);
            const double hour=cfg.hour_utc+elapsed,clock=elapsed*3600.;
            const auto ref=placeSky({.latitude=pin.latitude,.longitude=pin.longitude},
                {.year=cfg.year,.month=cfg.month,.day=cfg.day,.hour=hour});
            const auto here=daylight_sky::morning(at,glm::vec3(0.f),clock,SkyTier::high,mission);
            const auto moved=daylight_sky::morning(at-shift,shift,clock,SkyTier::high,mission);
            validateOpenSky(here);
            if (glm::distance(ref.sun,here.sun)>1e-6f || glm::distance(here.sun,moved.sun)>1e-6f ||
                moved.time!=clock || moved.driftX+shift.x!=here.driftX || moved.driftZ+shift.z!=here.driftZ ||
                moved.clouds.seed!=here.clouds.seed || !(here==daylight_sky::morning(at,glm::vec3(0.f),clock,SkyTier::high,mission))) {
                std::cerr<<"Sky changed at "<<pin.id<<" in mission "<<mission<<" at hour "<<hour<<"\n";
                return false;
            }
            ++count;
        }
    }
    std::cout<<count<<" sky placements and origin shifts including a UTC date change.\n";
    return count>0;
}

// Compare each release in a bank to the mirrored centres of the mounted
// stores. The model and the camera must agree before and after separation.
bool testStations() {
    int count=0;
    for(auto plane:{sim::Jet::tangent,sim::Jet::pulpWagon,sim::Jet::zephyrPeel}) {
        auto jet=sim::airStart(sim::Mode::easy,{37,280,-26},1,180,plane);
        jet.pitch=.3f;
        jet.bank=-.7f;
        const auto body=jetPose(jet);
        const auto full=sim::loadout(plane);
        const auto pairs=art::stationPairs(plane);
        const int stores=full.oranges+full.missiles;
        if(int(pairs.size())*2!=stores)return false;
        // Flares release straight below the fuselage with no offset along either other axis.
        sim::Projectile flare;
        flare.kind=sim::Shot::peel;
        flare.position=jet.position;
        const auto underside=glm::vec3(body*glm::vec4(0,-fruit_art::peel_underside,0,1));
        if(!(glm::distance(art::roundAt(flare,body,0).position,underside)<=.0001f) ||
           art::station({plane,stores+1})!=glm::vec3(0.f))return false;
        for(int i=0;i<stores;++i) {
            const bool missile=i>=full.oranges;
            sim::Projectile shot;
            shot.release={plane,i+1};
            shot.kind=missile?sim::Shot::missile:sim::Shot::orange;
            shot.velocity=jet.velocity;
            shot.position=jet.position+sim::tick*shot.velocity;
            auto local=pairs[std::size_t(i)/2];
            if(!(local.x>0&&local.y<0))return false;
            if(i%2==0)local.x=-local.x;
            const auto from=glm::vec3(body*glm::vec4(local,1));
            const auto pose=art::roundAt(shot,body,sim::tick);
            const auto model=art::roundModel(shot,body,pose);
            if(glm::distance(pose.position,from)>.0001f||glm::vec3(model[3])!=pose.position)return false;
            const auto radius=missile?mounted::missile_radius/fruit_art::missile_radius:1.f;
            const auto length=missile?mounted::missile_length/fruit_art::missile_length:1.f;
            const glm::vec3 scale{radius,radius,length};
            for(int j=0;j<3;++j)
                if(glm::distance(model[j],body[j]*scale[j])>.0001f)return false;
            shot.age=fruit_art::launch_s+sim::tick;
            shot.ticks=int(shot.age/sim::tick);
            const auto clear=art::roundAt(shot,body,0);
            const auto flying=art::roundModel(shot,body,clear);
            if(clear.position!=shot.position||clear.released!=1||glm::vec3(flying[3])!=shot.position||
               glm::distance(-glm::vec3(flying[2]),glm::normalize(shot.velocity))>.0001f)return false;
            ++count;
        }
    }
    std::cout<<count<<" banked rack departures with matching model and camera positions.\n";
    return true;
}

#ifdef RAYSYNAPSE_CAMERA_SIGHT_VELOCITY
// The chart tour relocates from Lake Eola to Green Banana Hole, then
// presses Photo immediately. A short following draw has no input tick.
static bool testChartPhoto(const std::array<float,12>& intervals) {
    using namespace flight_camera;
    const glm::vec3 zero(0.f);
    game::Session flight;
    Views views;
    if(flight.origin!=zero||views.glance!=glm::vec2(0.f))return false;
    for(int i=0;i<3;++i) {
        views.glance={1.f,-1.f};
        views.cycle();
        if(views.glance!=glm::vec2(0.f))return false;
    }
    const auto show=[&](float dt) {
        views.offer(flight.shown,flight.fight,dt,choices::fov_deg,false,false);
        if(views.photo)views.offerPhoto(flight.shown);
        views.step(dt);
    };
    for(auto id:{"orlando-lake-eola","green-banana-hole"}) {
        const auto pins=world::places();
        const auto pin=std::find_if(pins.begin(),pins.end(),[&](const auto& p){return p.id==id;});
        if(pin==pins.end())return false;
        const auto old=flight.origin;
        flight={};
        if(flight.origin!=zero)return false;
        const auto from=pin->position+glm::vec3(0,play_data::arrival_height_m,play_data::approach_offset_m);
        flight.current=sim::airStart(sim::Mode::easy,from,0,easy::cruise_mps);
        if(flight.rebase()==zero)return false;
        // A second call in the new frame must leave every pose and the
        // accumulated world offset intact.
        const auto shifted=flight.origin;
        const auto position=flight.current.position;
        const auto prior=flight.previous.position;
        const auto drawn=flight.shown.position;
        if(flight.rebase()!=zero||flight.shifts!=1||flight.origin!=shifted||
           flight.current.position!=position||flight.previous.position!=prior||flight.shown.position!=drawn)
            return false;
        engine::shiftOrigin(old-flight.origin,views.cameras);
        flight.previous=flight.shown=flight.current;
        views.glance={-1.f,1.f};
        views.reset();
        if(views.glance!=glm::vec2(0.f))return false;
        show(0);
        if(views.cameras.changed()!=cam::Change::first)return false;
    }
    double behind=0;
    const auto advance=[&](float dt) {
        behind+=dt;
        while(behind>=sim::tick) {
            flight.previous=flight.current;
            sim::step(flight.current,{});
            behind-=sim::tick;
        }
        const auto by=flight.rebase();
        if(by!=zero)engine::shiftOrigin(-by,views.cameras);
        if(const auto elapsed=flight.interpolate(behind);elapsed>0)show(elapsed);
    };
    for(int i=0;i<5;++i)advance(sim::tick);
    const auto number=views.cameras.frame(1280,720).number;
    const auto held=flight.shown.position;
    views.enterPhoto(flight.shown);
    show(sim::tick);
    if(views.cameras.changed()!=cam::Change::blend)return false;
    // The next 16 ms draw reuses the exact entry pose before Fly::update.
    behind+=.016f;
    if(behind>=sim::tick)return false;
    show(float(behind));
    if(views.guesses||views.cameras.frame(1280,720).number!=number) {
        std::cerr<<"Photo before next tick. "<<views.cameras.why()<<"\n";
        return false;
    }
    if(views.cameras.shown().sight!=held||views.cameras.shown().sightVelocity!=zero)return false;
    // The next tick closes Photo. The simulation resumes with that same
    // remainder, then crosses the next grid boundary on uneven intervals.
    views.photo=false;
    advance(0);
    if(!views.cameras.live(View::chase)||views.cameras.changed()!=cam::Change::blend)return false;
    unsigned frames=0;
    while(flight.shifts<2) {
        advance(intervals[frames++%intervals.size()]);
        if(frames>2000||views.guesses||views.cameras.frame(1280,720).number!=number)return false;
    }
    // The rig must recover the aircraft's velocity after pause and still
    // distinguish a declared jump from an unannounced displacement.
    if(views.cameras.shown().sightVelocity!=flight.shown.velocity)return false;
    views.enterPhoto(flight.shown);
    show(sim::tick);
    ++flight.shown.discontinuities;
    show(.016f);
    if(views.cameras.changed()!=cam::Change::jump||views.guesses)return false;
    flight.shown.position.x+=runway::width_m;
    show(.016f);
    return views.guesses==1&&views.cameras.changed()==cam::Change::guess;
}

// Dive from the chart arrival height over open water. Depending on cadence,
// the recovery may be the final tick of a draw or fall between two draws.
static bool testRecovery(flight_camera::View view,const std::array<float,12>& timing) {
    using namespace flight_camera;
    game::Session flight;
    flight.previous=flight.shown=flight.current=sim::airStart(sim::Mode::easy,
        {runway::width_m,play_data::arrival_height_m,0});
    Rigs rigs;
    rigs.view=view;
    unsigned frames=0,jumps=0;
    double remainder=0;
    bool recovered=false;
    while(flight.shownTime<12.) {
        remainder+=timing[frames++%timing.size()];
        while(remainder>=sim::tick) {
            flight.previous=flight.current;
            sim::step(flight.current,{.pitch=recovered?0.f:-1.f});
            recovered|=flight.current.bounced;
            remainder-=sim::tick;
        }
        const auto dt=flight.interpolate(remainder);
        if(!dt)continue;
        rigs.offer(flight.shown,flight.fight,dt,68,false,false);
        rigs.step(dt);
        if(rigs.cameras.changed()==cam::Change::jump)++jumps;
        if(rigs.guesses||jumps>1||rigs.cameras.shown().sight!=flight.shown.position) {
            std::cerr<<"Dive at "<<flight.shownTime<<" seconds. "<<rigs.cameras.why()<<"\n";
            return false;
        }
    }
    if(!recovered||jumps!=1)return false;
    // An unrelated, unannounced displacement must still be diagnosed.
    flight.shown.position.x+=runway::width_m;
    rigs.offer(flight.shown,flight.fight,sim::tick,68,false,false);
    rigs.step(sim::tick);
    return rigs.guesses==1&&rigs.cameras.changed()==cam::Change::guess;
}
#endif

int main() {
    if(!testSky())return 5;
    if(!testStations())return 10;
    using namespace flight_camera;
    constexpr std::array<float,12> intervals{.0001f,.023f,.1f,.006f,.021f,.015f,.027f,.011f,.014f,.031f,.009f,.016f};
    for(float fixed:{1.f/opening::fps,sim::tick,0.f}) {
        Rigs rigs;
        film::Reel reel;
        reel.play();
        unsigned frames=0,cuts=0;
        std::uint64_t shot{};
        while(reel.step(rigs,fixed>0?fixed:intervals[frames%intervals.size()],false)) {
            const auto number=rigs.cameras.frame(1280,720).number;
            if(number!=shot){++cuts;shot=number;}
            if(++frames>20000||rigs.guesses||!std::isfinite(glm::length(rigs.cameras.shown().eye))) {
                std::cerr<<frames<<" "<<reel.time()<<" "<<rigs.cameras.why()<<"\n";
                return 3;
            }
        }
        if(cuts!=std::size(opening::shots)||(fixed>0&&frames!=unsigned(std::lround(opening::seconds/fixed))))return 4;
        std::cout<<cuts<<" declared opening shots in "<<frames<<" frames, zero guessed cuts.\n";
    }
    const sim::Encounter fight{};
#ifdef RAYSYNAPSE_CAMERA_SIGHT_VELOCITY
    if(!testChartPhoto(intervals))return 12;
    std::cout<<"Chart relocation, Photo before next tick, resume and rebase. Unannounced jump detected.\n";
    // High at native Retina during film rendering. Reproduce the long frames
    // and stick reversals that caused seven false cuts in each Easy camera.
    constexpr std::array<float,12> slow{.1f,.1f,.0834f,.1f,.05f,.0167f,.1f,.0333f,.1f,.1f,.0833f,.0167f};
    for(auto view:{View::chase,View::cockpit,View::portrait})
        for(const auto& timing:{intervals,slow})if(!testRecovery(view,timing))return 11;
    std::cout<<"Six dives, each with one explicit recovery cut and an unannounced jump detected.\n";
    for(auto mode:{sim::Mode::easy,sim::Mode::sim})for(auto view:{View::chase,View::cockpit,View::portrait}) {
        Rigs rigs;
        rigs.view=view;
        auto now=sim::airStart(mode,{0,1500,0},0,180);
        auto previous=now;
        double remainder=0,shownTime=0;
        unsigned frames=0;
        std::uint64_t first=0;
        while(shownTime<14.) {
            remainder+=slow[frames++%slow.size()];
            while(remainder>=sim::tick) {
                previous=now;
                const auto phase=now.ticks%180;
                sim::step(now,{.roll=phase<60?1.f:phase<120?-1.f:0.f});
                remainder-=sim::tick;
            }
            const auto shown=sim::interpolate(previous,now,float(remainder/sim::tick));
            const auto instant=double(previous.ticks)*sim::tick+remainder;
            const auto dt=float(instant-shownTime);
            shownTime=instant;
            rigs.offer(shown,fight,dt,68,false,false);
            rigs.step(dt);
            const auto& camera=rigs.cameras.shown();
            const auto number=rigs.cameras.frame(1280,720).number;
            if(!first)first=number;
            if(first!=number||rigs.guesses||camera.sight!=shown.position||camera.sightVelocity!=shown.velocity) {
                std::cerr<<"Bank at "<<shownTime<<" seconds. "<<rigs.cameras.why()<<"\n";
                return 6;
            }
        }
        std::cout<<frames<<" bank frames. "<<rigs.cameras.why()<<". No guessed cuts.\n";
    }
    // Ride the displayed projectile through a straight line and the tightest
    // turn. The first path also crosses an origin change. Exercise the long
    // frame pattern as well as the mixed fast and slow frames above.
    for(const auto& timing:{intervals,slow})for(float turn:{0.f,missile_data::turn_dps}) {
        Rigs rigs;
        rigs.ride=true;
        auto jet=sim::airStart(sim::Mode::easy,{0,320,0},0,180);
        sim::Encounter range;
        range.hud.ride=0;
        auto& m=range.shots.front();
        m.active=true;
        m.kind=sim::Shot::missile;
        m.position=jet.position;
        const auto full=sim::loadout(jet.jet);
        m.release={jet.jet,full.oranges+full.missiles};
        unsigned frames=0,draws=0,shifts=0,onSling=0;
        double remainder=0,shownTime=0;
        while(m.age<missile_data::give_up_s) {
            remainder+=timing[frames++%timing.size()];
            while(remainder>=sim::tick) {
                rigs.beforeTick(range);
                m.age=float(++m.ticks)*sim::tick;
                m.velocity=sim::forward(glm::radians(turn)*m.age,0)*missile_data::speed_mps;
                m.position+=m.velocity*sim::tick;
                remainder-=sim::tick;
            }
            if(!m.ticks)continue;
            const auto instant=double(m.ticks-1)*sim::tick+remainder;
            const auto dt=float(instant-shownTime);
            if(dt<play_data::min_pose_s)continue;
            if(std::abs(m.position.z)>play_data::step_m) {
                const glm::vec3 by{0,0,-std::round(m.position.z)};
                engine::shiftOrigin(by,m.position,jet.position,rigs.cameras);
                ++shifts;
            }
            shownTime=instant;
            jet.position+=dt*jet.velocity;
            rigs.lag=sim::tick-float(remainder);
            rigs.offer(jet,range,dt,68,false,false);
            rigs.step(dt);
            const auto drawn=art::roundAt(m,jetPose(jet),rigs.lag);
            if(drawn.age<fruit_art::launch_s) {
                if(!rigs.cameras.live(View::chase)||rigs.guesses)return 8;
                ++onSling;
                continue;
            }
            if(rigs.cameras.changed()==cam::Change::blend)continue;
            ++draws;
            const auto& camera=rigs.cameras.shown();
            if(!rigs.cameras.live(View::carrot)||rigs.guesses||!camera.sight||
               glm::distance(*camera.sight,drawn.position)>.001f||
               glm::distance(drawn.position,m.position-m.velocity*rigs.lag)>.001f) {
                std::cerr<<"Ride at "<<instant<<" seconds. "<<rigs.cameras.why()<<"\n";
                return 8;
            }
        }
        if(!onSling||!draws||(turn==0&&shifts==0))return 9;
        std::cout<<draws<<" riding frames at "<<turn<<" deg/s. Zero guessed cuts.\n";
    }
#endif
    for (auto mode:{View::chase,View::cockpit,View::portrait}) {
        Rigs rigs;
        rigs.view=mode;
        sim::State current=sim::airStart(sim::Mode::easy,{0,320,0},0,330);
        sim::State previous=current;
        double behind=0,shownTime=0;
        unsigned frame=0,shifts=0;
        double origin=0;
        std::uint64_t first=0;
        while(shownTime<1200.) {
            behind+=intervals[frame++%intervals.size()];
            while(behind>=sim::tick) {
                previous=current;
                ++current.ticks;
                current.position.z=float(-330.*double(current.ticks)*sim::tick-origin);
                current.bank=std::sin(float(current.ticks)*sim::tick);
                behind-=sim::tick;
            }
            if(!current.ticks)continue;
            const float alpha=float(behind/sim::tick);
            const double time=double(previous.ticks)*sim::tick+behind;
            const float dt=float(time-shownTime);
            if(dt<play_data::min_pose_s)continue;
            if(std::abs(current.position.z)>=play_data::step_m) {
                const float offset=std::round(current.position.z);
                origin+=offset;
                engine::shiftOrigin(glm::vec3(0,0,-offset),previous.position,current.position,rigs.cameras);
                ++shifts;
            }
            const auto shown=sim::interpolate(previous,current,alpha);
            shownTime=time;
            rigs.offer(shown,fight,dt,68,false,false);
            rigs.step(dt);
            const auto number=rigs.cameras.frame(1280,720).number;
            if(!first)first=number;
            if(number!=first || rigs.guesses || !rigs.cameras.live(mode) ||
               !std::isfinite(glm::length(rigs.cameras.shown().eye)) ||
               glm::distance(rigs.cameras.shown().sight.value(),shown.position)>.001f) {
                std::cerr<<frame<<" "<<rigs.cameras.why()<<"\n";
                return 1;
            }
        }
        if(shifts<90)return 2;
        std::cout<<shifts<<" origin changes. "<<rigs.cameras.why()<<" over "<<frame<<" uneven frames. "<<rigs.guesses<<" guessed cuts.\n";
    }
}
