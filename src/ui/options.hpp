#pragma once
#include "host/game.hpp"
#include "render/photo.hpp"
#include "sim/flight.hpp"
#include "clipping.hpp"
#include "choices.hpp"
#include <array>

namespace ui {
struct Options {
    photography::Preferences photos;
    sim::Mode mode{sim::Mode::easy};
    sim::Jet aircraft{sim::Jet::tangent};
    int quality{}, upscale{}, difficulty=1;
    bool metric{}, invert{}, captions=true, steady{}, msaa{}, hints=true;
    float fov=choices::fov_deg;
    std::array<float,5> gains{choices::volume,choices::music,choices::effects,choices::speech,choices::menus};
    std::array<float,3> comfort{choices::shake,choices::blur,choices::focus};
    static constexpr std::array names{"Master","Music","Effects","Speech","Menus"};
    static constexpr std::array sliders{"Camera shake","Motion blur","Focus blur"};
    static constexpr std::array planes{"Tangent","Pulp Wagon","Zephyr Peel"};
    static const char* plane(sim::Jet jet) {return planes.at(std::size_t(jet));}
    static constexpr std::array profiles{"Auto","Performance","Balanced","High","Cinematic"};
    static constexpr std::array scaling{"Off","Native AA","Quality","Balanced","Performance","Ultra performance"};
    static constexpr std::array challenges{"Mellow","Regular","Tangy"};

    Options() {
        const auto& s=host::settings();
        mode=static_cast<sim::Mode>(s.get("pilot.control",0,0,1));
        photos.trace=s.get("photo.path",false);
        photos.denoise=s.get("photo.denoise",photo_settings::denoise);
        aircraft=sim::Jet(s.get("pilot.aircraft",0,0,int(planes.size())-1));
        quality=s.get("video.quality",0,0,4);
        upscale=s.get("video.upscale",0,0,5);
        difficulty=s.get("pilot.skill",1,0,2);
        metric=s.get("ui.metric",false); invert=s.get("input.invert",false);
        captions=s.get("ui.captions",true); steady=s.get("ui.steady",false);
        msaa=s.get("video.msaa",false); hints=s.get("ui.hints",true);
        fov=s.get("video.fov",choices::fov_deg,clipping::fov_min_deg,clipping::fov_max_deg);
        for(std::size_t i=0;i<gains.size();++i) gains[i]=s.get(names[i],gains[i],0.f,1.f);
        for(std::size_t i=0;i<comfort.size();++i) comfort[i]=s.get(sliders[i],comfort[i],0.f,1.f);
        if(samples()==4) upscale=0;
    }
    unsigned samples() const {return msaa||quality==4?4u:1u;}
    const char* controlName() const {return mode==sim::Mode::easy?"Easy":"Sim";}
    void write() const {
        auto& s=host::settings();
        s.set("photo.path",photos.trace);
        s.set("photo.denoise",photos.denoise);
        s.set("pilot.aircraft",int(aircraft));
        s.set("pilot.control",int(mode)); s.set("video.quality",quality); s.set("video.upscale",upscale);
        s.set("pilot.skill",difficulty); s.set("ui.metric",metric); s.set("input.invert",invert);
        s.set("ui.captions",captions); s.set("ui.steady",steady); s.set("ui.hints",hints);
        s.set("video.msaa",msaa); s.set("video.fov",fov);
        for(std::size_t i=0;i<gains.size();++i) s.set(names[i],gains[i]);
        for(std::size_t i=0;i<comfort.size();++i) s.set(sliders[i],comfort[i]);
    }
};
} // namespace ui
