# S2 · Pilot and cockpit check

On 29 December 2026 the M1 preview at `bfe1aa24dab6` passed the subfolder test and the packaged Apple silicon app test. The machine was an Apple M5 running WebGPU over Metal. The Mac build uses Electron 45.8.2. It has a local ad hoc signature.

A later [close-up test and playthrough](S2-wet-feet.md) covers a shadow artifact that escaped this first check.

## What changed after cockpit review

Against the [pilot framing reference](../reference/commando-vitamin-c.png), the first flight export had an open helmet and flickering fur triangles. The closed liner, baked coat, tighter jaw and new instrument panel are visible below. All 69,149 triangles pass the joint, area, winding and overlap checks. The closest pilot camera previously sat about 31 mm from a glass face. Its 100 mm near plane cut into the second, inward face of the glass. Both eyes now clear the plane through the full shoulder lean and the single transparent outer surface remains visible from outside.

![Cockpit and shoulder in the Electron player](../images/S2-seat.png)
![The seated pilot in the revised Tangent](../images/S2-pilot.png)

1. `pnpm art --check` tests the flight mesh, placement and expression data.
2. Run `node tools/mac/rig.mjs M1 low`, then repeat with `auto`, `medium` and `high`. The tool keeps the full-resolution frames in the local build directory.
3. With Pillow installed, run `python3 tools/qa/continuity.py builds/M1/rig-*`. Inspect the frames too. A small defect can escape a test based on the area of changing pixels.

The previous camera failed the area and luminance test. In the corrected preview at `f12280a` all 216 recorded frames across those four settings passed, including banks and head motion. The largest adjacent change in mean luminance was 2.49 on a 0–255 scale. Repeating the full app walkthrough on `bfe1aa2` confirmed the theme, bindings, photo freeze, map, saved position across reload, runway start and approach. In the landing test the jet stopped 18.33 m south of runway center, at 0 m/s.

## Timing

| Pass | Result |
| --- | --- |
| Three simulated 20-minute flights through 96 changes of origin each | No shot number changed, no guessed cut in 52,730 uneven frames per rig |
| Electron Performance, 180 frames in flight at 1261 × 731 | 60.03 fps, 16.7 ms median and 18.3 ms p95 |
| Electron Auto, first 240 measured frames of M1 | 42.73 fps, including a change of tier |
| Electron Auto after settling over Tampa Bay, 360 frames at 1136 × 657 | 59.98 fps, 16.7 ms median, 18.6 ms p95 and 18.8 ms worst |

The app timings measure presentation intervals. They include the browser compositor. Hardware GPU percentiles and the full outbound and return flight are separate checks. The preview still needs the Windows PC, three first-time Easy pilots and owner approval of the look. Multiplayer remains locked.
