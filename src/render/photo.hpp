#pragma once
#include "photo_settings.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

// The saved choice follows the pilot. A device or a single failed
// allocation can refuse it without changing the pilot's flight settings.
namespace photography {
struct Preferences {
    bool trace{}, denoise=photo_settings::denoise;
};

struct Request {
    bool enabled{}, denoise{};
    std::uint64_t epoch{};
};

template<class Scenery>
std::uint64_t revision(const Scenery& scenery) {
    // Old terrain stays fixed while paused. The streaming map publishes
    // a revision only when another piece of scenery actually reaches the view.
    if constexpr(requires {scenery.revision();})return scenery.revision();
    else return 0;
}

// Manual gain while tracing. Meter readings can land several frames late,
// so lock the latest complete value once, before the first sample.
struct ExposureLock {
    float gain{};
    void apply(bool tracing,float& exposure,const auto& meter) {
        if(!tracing) {
            gain=0;
            return;
        }
        if(gain==0) {
            const auto reading=meter();
            gain=reading&&std::isfinite(reading->gain)&&reading->gain>0?reading->gain:exposure;
        }
        exposure=gain;
    }
};

struct Panel {
    bool prepared{}, available{}, drawn{};
    unsigned samples{}, bounces{};
    std::uint64_t bytes{};
    std::string technique="Raster", reason="This renderer has no photo tracer.";
    std::string failure;
    Request requested{};

    std::string_view restriction(unsigned msaa,int upscale) const {
        if(!prepared)return reason;
        if(msaa!=1)return "Choose a preset other than Cinematic and turn off 4x MSAA.";
        if(upscale)return "Turn off upscaling in Graphics for path-traced photos.";
        return {};
    }
    bool canChoose(unsigned msaa,int upscale) const {
        return prepared&&msaa==1&&!upscale;
    }
    bool toggle(Preferences& choice,bool light,bool filter,unsigned msaa,int upscale) {
        if(!canChoose(msaa,upscale))return false;
        if(light) {
            choice.trace=!choice.trace;
            failure.clear();
            return true;
        }
        if(filter&&choice.trace&&failure.empty()) {
            choice.denoise=!choice.denoise;
            return true;
        }
        return false;
    }
    Request plan(bool photo,Preferences choice,unsigned msaa,int upscale,std::uint64_t epoch) const {
        return {photo&&choice.trace&&canChoose(msaa,upscale)&&failure.empty(),choice.denoise,epoch};
    }
    void observe(const auto& state,bool photo,Request request) {
        prepared=state.prepared;
        available=state.available;
        drawn=state.drawn;
        technique=state.technique;
        reason=state.reason;
        samples=state.samples;
        bounces=state.bounces;
        bytes=state.bytes;
        requested=request;
        // Keep the fallback image visible and avoid retrying an allocation
        // every frame. T off/on, or leaving Photo mode, permits a new try.
        if(!photo)failure.clear();
        else if(request.enabled&&!available)failure=reason;
    }
    bool captureReady() const {return !requested.enabled||drawn;}
    float progress() const {
        return std::min(1.f,float(samples)/photo_settings::samples);
    }
};
} // namespace photography
