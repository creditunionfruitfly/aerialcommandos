# Flight deck playtest · 30 December 2026

The release at `960bb12` is the reference flight. The owner wanted more movement on the water, more room on the title screen and a distinct mark in Finder. The owner's skating game supplied a reference for spacing, bright lettering and legibility at small sizes. The aircraft, drawings and lettering here belong to this game.

## Apple M5 and WebGPU

An ad hoc signed arm64 Electron app and a browser both loaded the pinned web package at `2aff354`. The Mac app used the Metal adapter. The smoke test checked the build ID, decoded the browser icon under the Pages subfolder and reached Easy flight. `./dev check --web --json` returned no problems and zero drops. Windows needs its CI build and an owner flight on D3D12.

The [new menu](../images/S3-deck.png) uses the existing Blender portrait. On a [4∶3 screen](../images/S3-deck-narrow.png), the Campaign strip now stops before the silhouette. The original layout covered part of its wing. Keyboard, mouse, the space between buttons, simulated touch, a browser gamepad and a returning pilot's Continue selection passed `node tools/qa/deck.mjs`. The [climbing Tangent](../images/S3-tangent.png) has separate small drawings to keep the windscreen and wing edges distinct. The iconset checks round-trip the actual Mac resource.

| Title capture | Frames | Submitted fps | Median ms | 95th percentile ms |
| --- | ---: | ---: | ---: | ---: |
| Electron | 90 | 60 | 16.7 | 17.8 |
| Narrow browser | 90 | 60 | 16.7 | 16.7 |
| Wide browser at 2× | 90 | 60 | 16.7 | 16.8 |

## Water in motion

Compare [before](../images/S3-ripples-before.png) and [after](../images/S3-ripples.png) at frame 1,200 of the [same turn](../../tests/flights/sea-motion.json). Aircraft positions matched at all five stops. The new bands move across the swell, so highlights break up between turns. The color map, height and buoyancy are unchanged.

To reproduce the cost comparison, copy the flight script into the reference checkout and keep that player with `./dev measure --web --keep m3shore --input tests/flights/sea-motion.json --runs 12 --json`. On the changed build use `--against m3shore` in place of `--keep m3shore`. The 20-second flight used Medium at 960 × 540. Each run measured 1,140 frames after warm-up. The comparison at `ba0df5c` predates the final title-only layout fix.

| GPU | Before ms | After ms | Paired change | Engine range |
| --- | ---: | ---: | ---: | ---: |
| Median | 16.302 | 16.324 | +0.2% | −1.6 to +2.9% |
| 95th percentile | 21.051 | 20.838 | −1.3% | −2.9 to +2.8% |

The renderer classified both GPU results as the same within 5%. CPU timings varied during concurrent work. The combined verdict was inconclusive. One hitch and zero drops were reported. The instrumented Medium run exceeded 16.67 ms on slow frames.

On the final app `node tools/qa/chart.mjs M3-deck --coasts --glints` visited 15 starts, including the return to Fort Loofah, with no request errors and a maximum arrival error of 2.96 m. The bank through the sun reached 116.8 m above sea level. Auto chose Low at 1,264 × 729 for all six coastal samples. Each 360-frame run submitted 59.99–60.02 fps, with a 95th percentile of 18.1–18.3 ms. The measurements describe this Mac and this route.
