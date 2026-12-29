# 0005 · Accumulate light paths in Photo mode

## Problem

The owner requested the material and reflection work during the Florida playtest. The renderer needs a separate still-image route for compatible Windows hardware. Samples from one camera, exposure, mesh set or water state must never contaminate the next photograph.

## Decision

Adopt [P4 on the project fork](https://github.com/creditunionfruitfly/raysynapse/commit/2d85524874c5f09338be49cab76d22a6d2446814) after [P3](0004-cloud-occlusion.md). Path tracing is optional and starts off. The game requests it in Photo mode on Direct3D 12 with DXR 1.1, at native resolution with one sample. Keep the pose, exposure, lighting clock and liquid state fixed while accumulating. Restart after motion or a change to the displayed terrain. The game supplies its water callbacks in `shaders/path-medium.slang`. All geographic policy stays outside the renderer.

The browser and unsupported Windows hardware retain raster lighting. Leave the compatibility reason visible. The path tracer supports one active medium and approximates thin glass. The raster compositor still draws clouds, smoke and weather, so secondary reflections need separate visual review. Flight uses the normal real-time presets.

## Verification and rollback

Run the fork's scalar, raster-option and ray tests and the game’s photo controls tests. Check the unavailable path on WebGPU. On a DXR PC confirm accumulation, restart, still capture and resource release, then compare the undenoised output with the reference renders under README's numerical criteria. Compilation alone leaves this hardware gate open.

Disable `path_tracing` in `data/flags.json` to withdraw the preview. Reverting the engine patch also requires reverting the staging call and game controls before restoring the prior pin.
