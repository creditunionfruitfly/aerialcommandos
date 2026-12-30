#pragma once

namespace raster {
enum class Upscaler { unavailable, atStartup, onRequest };
enum class Focus { layered, compact };

// Sample count, lens filters and upscaling are fixed at pipeline creation.
// In Off a prepared pipeline remains reusable. A new single-sample pipeline
// can defer the reservation until the player actually asks for it.
struct Sampling {
    unsigned count=1;
    bool upscalePrepared=true;
    Focus focus=Focus::layered;

    bool select(unsigned samples,bool requested,Upscaler policy,bool initial,
                Focus filter=Focus::layered) {
        const bool retain=!initial&&upscalePrepared;
        const bool prepare=samples==1&&policy!=Upscaler::unavailable&&
                           (policy==Upscaler::atStartup||requested||retain);
        const bool rebuild=!initial&&(count!=samples||upscalePrepared!=prepare||focus!=filter);
        count=samples;
        upscalePrepared=prepare;
        focus=filter;
        return rebuild;
    }
};
} // namespace raster
