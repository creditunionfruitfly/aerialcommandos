#pragma once
#include "host/game.hpp"
#include "host/world.hpp"
#include <engine/device/pipeline.hpp>
#include <string>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace platform {
inline void quality(int profile) {
#ifdef __EMSCRIPTEN__
    if(!host::quiet)EM_ASM({window.flightDeck?.quality($0);},profile);
#else
    (void)profile;
#endif
}
inline void active(bool flying,bool mission) {
#ifdef __EMSCRIPTEN__
    if(!host::quiet)EM_ASM({window.flightDeck?.show($0?'flight':'menu',!!$1);},flying,mission);
#else
    (void)flying;(void)mission;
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
