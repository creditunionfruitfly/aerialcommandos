#pragma once
#include "render/photo.hpp"
#include "sea_settings.hpp"
#include "host/state.hpp"
#include <engine/device/pipeline.hpp>

namespace photography {
// Keep normal flight on the selected raster profile. The single sample
// view disables temporal jitter for the duration of a requested still.
inline void apply(engine::gpu::Effects& effects,Request request,glm::vec3 origin) {
#ifdef RAYSYNAPSE_PATH_TRACING
    if(!request.enabled)return;
    static_assert(CAPY_PHOTO_BOUNCES>0&&CAPY_PHOTO_BOUNCES<=8);
    effects.exposure.mode=engine::gpu::ExposureMode::manual;
    effects.pathTracing={.enabled=true,.bounces=CAPY_PHOTO_BOUNCES,.seed=unsigned(photo_settings::seed),
                         .origin=origin,.epoch=request.epoch,.denoise=request.denoise};
#ifdef CAPY_PHOTO_MEDIUM
    effects.pathTracing.mediumShader=unsigned(sea_settings::shader_slot);
#endif
#else
    (void)effects;(void)request;(void)origin;
#endif
}
inline void read(Panel& panel,const engine::gpu::Pipeline& pipeline,bool photo=false,Request request={}) {
#ifdef RAYSYNAPSE_PATH_TRACING
    panel.observe(pipeline.pathTracing(),photo,request);
#else
    (void)pipeline;(void)photo;(void)request;
#ifdef __EMSCRIPTEN__
    panel.reason="WebGPU has no DXR 1.1. Use the Direct3D 12 player for path tracing.";
#else
    panel.reason="This renderer has no photo tracer. Select a raster preset.";
#endif
#endif
}
inline void report(host::StateWriter& out,const Panel& panel,Preferences choice) {
    out.flag("pathPrepared",panel.prepared);
    out.flag("pathAvailable",panel.available);
    out.flag("pathPreferred",choice.trace);
    out.flag("pathRequested",panel.requested.enabled);
    out.flag("pathDrawn",panel.drawn);
    out.flag("pathDenoise",choice.denoise);
    out.integer("pathSamples",panel.samples);
    out.integer("pathBounces",panel.bounces);
    out.integer("pathEpoch",std::int64_t(panel.requested.epoch));
    out.integer("pathBytes",std::int64_t(panel.bytes));
    out.text("pathTechnique",panel.technique);
    out.text("pathReason",panel.failure.empty()?panel.reason:panel.failure);
}
} // namespace photography
