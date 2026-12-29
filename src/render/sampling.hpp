#pragma once

namespace raster {
enum class Upscaler { unavailable, atStartup, onRequest };

// A pipeline's sample count and upscaling reservation are fixed at creation.
// In Off a prepared pipeline remains reusable. A new single-sample pipeline
// can defer the reservation until the player actually asks for it.
struct Sampling {
    unsigned count=1;
    bool upscalePrepared=true;

    bool select(unsigned samples,bool requested,Upscaler policy,bool initial) {
        const bool retain=!initial&&upscalePrepared;
        const bool prepare=samples==1&&policy!=Upscaler::unavailable&&
                           (policy==Upscaler::atStartup||requested||retain);
        const bool rebuild=!initial&&(count!=samples||upscalePrepared!=prepare);
        count=samples;
        upscalePrepared=prepare;
        return rebuild;
    }
};
} // namespace raster
