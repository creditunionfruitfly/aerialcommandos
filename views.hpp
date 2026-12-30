#pragma once
#include "camera/rigs.hpp"
#include "ui/options.hpp"
#include "ui/input.hpp"
#include "play_data.hpp"

class Views : public flight_camera::Rigs {
    using View = flight_camera::View;
    using Keys = engine::input::State;
    using Key = ui::Key;
    engine::camera::Fly fly;
    engine::camera::State studio;
    bool waitingForZ{};
    float roll{};
  public:
    bool photo{}, hide{}, snap{};
    float focus{};
    bool inside() const {return view!=View::chase&&!photo;}
    const engine::camera::Lens& glass() const {return fly.lens;}
    void input(const Keys& key,const Keys& nav,const sim::Encounter& fight) {
        if(key.pressed(Do::camera)) {
            waitingForZ=fight.hud.ride>=0;
            if(!waitingForZ) cycle();
        }
        if(key.released(Do::camera)&&waitingForZ) {
            if(!ride)cycle();
            waitingForZ=false;
        }
        if(key.pressed(Do::reset)) {view=View::chase; glance=glm::vec2(0.f);}
        ride=key.heldFor(Do::camera)>=play_data::camera_hold_s;
        track=key.heldFor(Do::lock)>=play_data::camera_hold_s;
        looking=key.down(Do::free_look);
        if(looking) {
            glance+=nav.look(Key::look);
            float limit=glm::radians(rig_view::look_max_deg);
            glance.y=std::clamp(glance.y,-limit,limit);
            if(view!=View::chase)glance.x=std::clamp(glance.x,-limit,limit);
        } else glance=glm::vec2(0.f);
    }
    void enterPhoto(const sim::State& jet) {
        photo=true; hide=snap=false;
        studio=cameras.shown();
        fly.begin(studio); fly.speed=rig_view::photo_speed;
        fly.lens.stop=rig_view::aperture;
        roll=studio.roll;
        focus=std::max(rig_view::photo_focus_min,glm::distance(fly.eye,jet.position));
    }
    void framePhoto(const Keys& k,const sim::State& jet) {
        using namespace rig_view;
        auto axis=[&](Key pos,Key neg){return float(k.down(pos))-float(k.down(neg));};
        if(k.pressed(Key::hide))hide=!hide;
        if(k.pressed(Key::snap))snap=true;
        // Never round-trip the focal length at rest. A one-bit change of
        // projection starts a new accumulation on a motionless camera.
        if(const float zoom=axis(Key::zoomIn,Key::zoomOut);zoom!=0) {
            const auto degrees=glm::degrees(fly.lens.fov())-zoom*photo_zoom_dps*sim::tick;
            fly.lens=fly.lens.fov(glm::radians(std::clamp(degrees,photo_min_fov,photo_max_fov)));
        }
        fly.lens.stop=std::clamp(fly.lens.stop+axis(Key::shut,Key::open)*photo_stop_rate*sim::tick,1.f,photo_iris_max);
        fly.lens.shutter=std::clamp(fly.lens.shutter+axis(Key::slower,Key::faster)*photo_shutter_rate*sim::tick,0.f,photo_shutter_max);
        focus=std::clamp(focus*std::exp(axis(Key::far,Key::near)*photo_focus_rate*sim::tick),photo_focus_min,photo_focus_max);
        roll+=axis(Key::rotateR,Key::rotateL)*photo_turn_rate*sim::tick;
        studio=fly.update({axis(Key::right,Key::left),axis(Key::viewUp,Key::viewDown),axis(Key::up,Key::down)},
                          k.look(Key::look),sim::tick);
        if(glm::distance(fly.eye,jet.position)>photo_move_limit)
            studio.eye=fly.eye=jet.position+glm::normalize(fly.eye-jet.position)*photo_move_limit;
        studio.focus=studio.eye+studio.forward()*focus;
        studio.roll=roll;
    }
    void offerPhoto(const sim::State& jet) {
        // Entry inherits the flight camera until the next input tick. The
        // aircraft is already paused, even on a draw with no tick or when
        // the photographer moves the eye independently of the aircraft.
        studio.sight=jet.position;
        studio.jumps=jet.discontinuities;
#ifdef RAYSYNAPSE_CAMERA_SIGHT_VELOCITY
        studio.sightVelocity=glm::vec3(0.f);
#endif
        cameras.offer(View::photo,studio,{int(cam_photo::priority),cam_photo::blend_s,cam_photo::blend_s,"Photo"});
    }
    void update(const sim::State& jet,const sim::Encounter& fight,const ui::Options& options,float dt) {
        const auto& effects=options.comfort;
        cameras.comfort=options.steady?engine::camera::Comfort{0,0,0}:
                                      engine::camera::Comfort{effects[0],effects[1],effects[2]};
        offer(jet,fight,dt,options.fov,options.steady,options.quality==4);
        if(photo)offerPhoto(jet);
        step(dt);
    }
};
