#include "render/photo.hpp"
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace {
void expect(bool value,const char* failure) {
    if(!value)throw std::runtime_error(failure);
}
struct Status {
    bool prepared{},available{},drawn{};
    unsigned samples{},bounces{};
    std::uint64_t bytes{};
    std::string_view technique="Raster",reason="WebGPU has no DXR 1.1.";
};

void unsupported() {
    photography::Panel panel;
    photography::Preferences choice;
    expect(!choice.trace,"the first photo must be raster");
    const Status web;
    panel.observe(web,true,{});
    expect(!panel.canChoose(1,0)&&panel.restriction(1,0)==web.reason,"preserve the engine's WebGPU explanation");
    expect(!panel.toggle(choice,true,false,1,0)&&!choice.trace,"no trace hotkey on WebGPU");
    choice.trace=true; // A preference brought from a second computer.
    expect(!panel.toggle(choice,false,true,1,0)&&choice.denoise==photo_settings::denoise,"locked denoiser");
    expect(!panel.plan(true,choice,1,0,0).enabled&&panel.captureReady(),"raster photos survive imported preferences");
}

void photograph() {
    photography::Panel panel;
    photography::Preferences choice;
    Status device;
    device.prepared=true;
    device.reason="Set antialiasing to one sample for path tracing";
    panel.observe(device,false,{});
    expect(!panel.toggle(choice,true,false,4,0)&&!choice.trace&&!panel.restriction(4,0).empty(),"4x must be explicit");
    expect(!panel.toggle(choice,true,false,1,1)&&!choice.trace&&!panel.restriction(1,1).empty(),"upscaling must be off");
    expect(!panel.toggle(choice,false,true,1,0),"filter is idle in raster");
    expect(panel.toggle(choice,true,false,1,0)&&choice.trace,"supported player can opt in after changing settings");
    expect(!panel.plan(false,choice,1,0,0).enabled,"no tracer in flight");
    expect(!panel.plan(true,choice,4,0,0).enabled&&!panel.plan(true,choice,1,1,0).enabled,"presets win over saved choice");
    expect(choice.trace,"preserve preference while incompatible");
    struct OldMap {};
    struct Map {
        std::uint64_t displayed{};
        std::uint64_t revision() const {return displayed;}
    } map{32};
    expect(photography::revision(OldMap{})==0,"static panorama");
    auto plan=[&]{return panel.plan(true,choice,1,0,photography::revision(map));};
    auto request=plan();
    expect(request.enabled&&request.epoch==map.displayed&&request.denoise==photo_settings::denoise,"map revision reaches request");
    device.available=true;
    device.reason="Preparing the scene";
    panel.observe(device,true,request);
    expect(!panel.captureReady()&&panel.failure.empty(),"do not capture raster as a traced photo");
    device.drawn=true;
    device.samples=unsigned(photo_settings::samples)/2;
    device.bounces=8;
    device.bytes=512;
    device.technique="Path traced";
    panel.observe(device,true,request);
    expect(panel.captureReady()&&panel.progress()==.5f&&panel.bounces==8&&panel.bytes==512,"partial accumulation");
    expect(plan().epoch==request.epoch,"stable view preserves sample history");
    ++map.displayed;
    expect(plan().epoch!=request.epoch,"deferred geometry invalidates sample history");
    device.samples=unsigned(photo_settings::samples)+1;
    panel.observe(device,true,plan());
    expect(panel.progress()==1,"meter saturates without stopping accumulation");
    expect(panel.toggle(choice,false,true,1,0)&&plan().denoise!=request.denoise,"filter changes the request");
    device.available=device.drawn=false;
    device.reason="Insufficient memory";
    panel.observe(device,true,plan());
    expect(!plan().enabled&&panel.failure==device.reason,"avoid retrying allocations every frame");
    device.reason="Photo mode off";
    panel.observe(device,true,plan());
    expect(panel.captureReady()&&panel.failure=="Insufficient memory","failed still recovers raster with the original reason");
    expect(panel.toggle(choice,true,false,1,0)&&!choice.trace&&panel.failure.empty(),"back to raster");
    expect(panel.toggle(choice,true,false,1,0)&&plan().enabled,"explicit retry");
    panel.observe(device,true,plan());
    panel.observe(device,false,{});
    expect(panel.failure.empty()&&plan().enabled,"leaving photo permits another try");
}

void exposure() {
    struct Reading {float gain;};
    photography::ExposureLock lock;
    float gain=1;
    unsigned calls=0;
    auto meter=[&] {++calls;return std::optional<Reading>{{.25f}};};
    lock.apply(false,gain,meter);
    expect(!calls&&gain==1,"raster uses its own exposure");
    lock.apply(true,gain,meter);
    gain=1;
    lock.apply(true,gain,meter);
    expect(calls==1&&gain==.25f,"a delayed reading cannot change exposure during a still");
    gain=1;
    lock.apply(false,gain,meter);
    lock.apply(true,gain,[]{return std::optional<Reading>{};});
    expect(gain==1,"manual exposure without a completed reading");
    lock.apply(false,gain,meter);
    lock.apply(true,gain,[]{return std::optional<Reading>{{std::numeric_limits<float>::quiet_NaN()}};});
    expect(gain==1,"invalid meter reading cannot spoil the still");
}
} // namespace

int main() {
    unsupported();
    photograph();
    exposure();
}
