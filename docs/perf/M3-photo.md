# Still photographs

Press **P** in flight or choose **Photo mode** from Pause. The aircraft, pilots, spray and sea stop on their current frame. The camera remains free. **Enter** saves the current picture without the framing controls. **P** or **Escape** returns to flight.

| Control | Action |
| --- | --- |
| W A S D, Q E, mouse | Move, change height and aim |
| [ ] and − + | Roll and zoom |
| J L, I K, U O | Set focus, aperture and shutter |
| H | Hide or reveal the controls |
| T or the west face button | Switch between raster and Path Traced in Photo mode |
| N or the Select button | Switch the trace filter on or off |

## Lighting

The first photo uses the current raster preset. On a compatible Windows player, choose **Options → Graphics → Path Traced** or press **T** in Photo mode. The choice and the filter survive a restart. T keeps its flight control outside Photo mode. The upper right of the view shows the active technique and sample count.

A traced still needs Direct3D 12, DXR 1.1 and Shader Model 6.5. Use any preset other than Cinematic, set 4× MSAA to Off and choose Off under Upscaling. The game leaves those settings alone. The browser and the Mac app use WebGPU. Their grey Path Traced row gives the renderer’s reason. They can keep taking raster pictures.

Hold the camera still while the scene loads. The exposure locks to the last completed meter reading. Each completed frame adds a sample with up to eight bounces. Moving the camera, changing the filter, resizing or receiving a new piece of visible terrain starts a fresh accumulation. The meter fills at [512 samples](../../data/presets.json) and sampling continues. Capture any completed sample. If the renderer runs out of room, the picture returns to raster and the panel keeps the reason. Press T to switch off and again to retry, or leave Photo mode.

## Checks

Run `ctest --preset cpu -R '^photo$'` after building the CPU preset. The [browser scenario](../../tools/qa/scenario.mjs) moves the camera and checks that the unsupported controls leave the paused tick count and saved choices intact. Use the [game state](../../src/render/photograph.hpp) to inspect a native sequence.

Run `pnpm play` for the complete playtest or `./dev shot --input tests/flights/photo.json --json` for just this scene. The [recorder](../../tests/flights/photo.json) uses backtick for P and, while paused, digit1 for T and digit2 for N. These aliases are limited to automated captures. The [state checks](../../tools/qa/photo.mjs) run in `pnpm play`.

1. In flight, `pathRequested` and `pathDrawn` stay false even with a saved preference. Check `pathPrepared` for device support, `pathAvailable` for current window settings and `pathReason` for the last refusal.
2. Open Photo mode above the coast. Enable tracing and wait for `pathEpoch` to settle. Check that `pathDrawn` becomes true, `pathBounces` is eight and `pathSamples` rises. Record `pathBytes` and the technique. Compare a captured still with the raster view, including the horizon, transparent canopy, wake, sea colour and cloud edges.
3. Move, stop and confirm a fresh count. Toggle N and check the new `pathDenoise` value. Switch T off and confirm that the original raster preset returns. Leave Photo mode and confirm normal flight. Repeat with MSAA or upscaling selected and check that neither option changes.

## Driver qualification

Native image quality still needs a Windows hardware run. Build `kit-check-open-sky` from the pinned renderer’s `examples/kit-check` with the Direct3D debug layer installed. From the renderer root, use the player folder containing the executable and new output directories.

```sh
node examples/kit-check/open-sky.mjs --path-native out/kit-native/open-sky-player out/stills
blender --background --factory-startup --python-exit-code 1 --python examples/kit-check/path-reference.py -- out/path-reference
node examples/kit-check/open-sky.mjs --path-native out/kit-native/open-sky-player out/stills-cycles out/path-reference
```

Record the GPU, driver and results from `analytic.json` and `cycles.json` with the pictures. The renderer’s hardware checks require a clean debug log, repeatable samples, a diffuse room within 2.5% at 128 samples and a white sphere within 1% at 64. In the shared 512-sample scene, each linear colour channel must have summed absolute error below 8% of that channel’s Cycles sum.

Flight stays on raster. The [play preset gate](../../README.md#path-tracing) requires a measured 95th percentile of 33.3 ms or better after upscaling on the reference machine.
