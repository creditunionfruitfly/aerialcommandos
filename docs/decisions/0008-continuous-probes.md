# 0008 · Keep indirect light steady in continuous flight

## Reproduction

At 180 m/s a 100 ms draw advances the camera by 18 m. This exceeded the probe grid’s 12 m jump threshold. The renderer repeatedly performed ten settling passes, waited 30 frames and settled again. A 100-frame WebGPU pilot view on Apple Metal showed eight brightness steps above three luma codes, with a largest step of 24.85. The pulses were visible on the pilot’s face.

## Decision

Adopt [P7 on the project fork](https://github.com/creditunionfruitfly/raysynapse/commit/2c1621c4eecc4f7f28db6061756b93da0330cdea) after [P6](0007-sight-velocity.md). The game may set `engine::gpu::Effects::continuousProbes` during uninterrupted flight in open space. Disable the hint on explicit cuts and indoor views. A continuous view of overlapping cells updates at the ordinary rate. Surface lighting blends from distant light into local probe light as new cells gain observations. This fallback never feeds back into probe measurements.

Across a local origin shift the renderer first compares camera positions in a common coordinate system. It then replaces the old grid keys and updates each level once. The first view, a disjoint jump and a change of target retain their normal settling rules. The hint defaults to off.

## Verification and rollback

Run the renderer’s probe travel unit test and the open sky `travel-short`, `travel-long` and `travel-next` comparisons on both players. Check the pilot view at 3 and 18 m per draw on both sides of a change of origin. Start measuring after the camera blend. For each 960 × 540 frame, downsample to 256 × 144. Take the mean of `(R + 2G + B) / 4` across columns 50–201 and rows 15–123, inclusive. Compare successive means before encoding the screenshots. Include an intentional jump and a new target to verify the full reset.

WebGPU on Apple Metal measured the following largest frame-to-frame changes over 100 pilot frames. Each flight crossed a local origin boundary. No unrequested camera cuts occurred. The banked view in Balanced averaged 97.95 luma codes against 98.01 with shared light. Windows driver testing remains open.

| Motion | Balanced, luma codes | High, luma codes |
| --- | ---: | ---: |
| Banked, 18 m per draw | 0.45 | 0.49 |
| Straight, 18 m per draw | 0.60 | 0.61 |
| Straight, 3 m per draw | 0.26 | 0.23 |

If the fill flashes or leaks into a dark scene, restore shared indirect light for the affected views. Clear the hint before reverting the pin to P6.
