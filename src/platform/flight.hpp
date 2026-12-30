#pragma once
#include "host/game.hpp"
#include "host/world.hpp"
#include <engine/device/pipeline.hpp>
#include <string>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace platform {
inline bool browser() {
#if defined(__EMSCRIPTEN__) && !defined(ENGINE_STUDIO_BENCHMARK)
    return !host::quiet&&EM_ASM_INT({return location.protocol==='capy:'?0:1;})!=0;
#else
    return false;
#endif
}
// The host fits the canvas immediately before update. Read that frame's
// size here, including the first draw after a change of aspect or quality.
inline double automaticAspect() {
#ifdef __EMSCRIPTEN__
    if(browser())return EM_ASM_DOUBLE({
        const r=window.game?.resolution;
        return r?.mode==='auto'&&r.height>0?r.width/r.height:0;
    });
#endif
    return 0;
}
inline void holdView() {
#ifdef __EMSCRIPTEN__
    if(!host::quiet)EM_ASM({window.flightDeck?.hold();});
#endif
}
inline void submitted(bool graphics) {
#ifdef __EMSCRIPTEN__
    if(!host::quiet)EM_ASM({window.flightDeck?.submitted(!!$0);},graphics);
#else
    (void)graphics;
#endif
}
inline void quality(int profile) {
#ifdef __EMSCRIPTEN__
    if(!host::quiet)EM_ASM({window.flightDeck?.quality($0);},profile);
#else
    (void)profile;
#endif
}
inline void active(bool flying,bool mission,bool airborne=true) {
#ifdef __EMSCRIPTEN__
    if(!host::quiet)EM_ASM({window.flightDeck?.show($0?'flight':'menu',!!$1,!!$2);},flying,mission,airborne);
#else
    (void)flying;(void)mission;(void)airborne;
#endif
}
inline void photograph(const engine::gpu::Pipeline& pipeline) {
#ifdef __EMSCRIPTEN__
    (void)pipeline;
    EM_ASM({window.flightDeck?.capture();});
#else
    std::filesystem::path file;
    for(unsigned i=1;i!=0;++i) {
        file="Capy-"+std::to_string(i)+".png";
        if(!std::filesystem::exists(file))break;
    }
    pipeline.capture(file);
#endif
}
} // namespace platform
