# Florida flight review

The [chart flight](../../tools/qa/chart.mjs) visited all 15 starts in the pinned web package and the Electron app at `a4dac0b`. Both loaded 22 different tile files, held at most 11 at a time and completed the route without a failed request, a missing tile or an unplanned camera cut. The largest difference between the expected approach position and the first measured aircraft position was 3.01 m to two decimal places. This includes movement before the sample. See the [coverage sheet](../references/free-flight.md) for the four modeled districts, nine additional coastal surveys and two starts on statewide terrain.

![The chart with Britton Hill selected and a line from Fort Loofah](../images/M3-chart.png)

## Changing coasts

The [coastal survey](../references/coastal-light.md) and the [owner's palette](../canon.md#addendum-b-florida-coastal-water) set the references. The same morning light appears in both pictures. Naples shows blue-green water through the shallows. Mayport shows the browner northern Atlantic. The transition also affects the light reflected from the sky.

| Naples | Mayport |
| --- | --- |
| ![Clear turquoise Gulf water off Naples](../images/M3-naples.png) | ![Brown Atlantic water near Jacksonville](../images/M3-mayport.png) |

The [low pass](../../tools/qa/sea.mjs) crosses the sun's reflection over Green Banana Hole. The aircraft pulled out at 116.8 m on each player. Thirteen captures from north to 110° show the band of glints moving across the turn. The long crests bend and change height in groups. Wind ripples cross those fronts and fade with distance. The [common water function](../../shaders/sea-field.slang) feeds both raster shading and ray hits. The pictures here use raster lighting. The Windows DXR comparison still needs hardware.

![The Tangent banking right through the morning reflection](../images/M3-glint.png)

## Coastal timing

These runs used Auto on an Apple M5 with 16 GB of memory. Each row covers 360 display callbacks after the approach settled. Rates count game submissions. The slowest interval on the display was 17.7 ms in Electron and 16.8 ms in local Chromium. The app used WebGPU on Metal. The browser ran on the loopback site with a fresh profile.

| Approach | Electron 1263 × 730 FPS | p95 ms | Chromium 1280 × 720 FPS | p95 ms |
| --- | ---: | ---: | ---: | ---: |
| Miami and Brickell | 60.00 | 17.3 | 60.00 | 16.7 |
| Sunshine Skyway | 59.99 | 17.3 | 60.00 | 16.8 |
| Patrick | 60.00 | 17.4 | 60.00 | 16.8 |
| Mayport | 60.00 | 17.4 | 60.00 | 16.7 |
| Naples Pier | 60.00 | 17.5 | 60.00 | 16.7 |
| Key West | 60.00 | 17.4 | 60.00 | 16.8 |

## Cloud lighting during a bank

Small changes in altitude were resetting the renderer’s lighting history. The [chase camera fit](../../src/render/sun-fit.hpp) now keeps its last shadow distances through one metre of drift. The sun still follows the camera every frame. The next climb beyond that margin, a cut, a close-up or a preset change gets a fresh fit. At 320 m the maximum difference in reach is 7.68 m, less than 0.3%. Both runs used three 1024 px shadow cascades.

The [short replay](../../tests/flights/skyway-bank.json) starts with the acceleration and bank from the full route and holds power for another 387 frames. Both builds used the same P8 renderer on Apple M5 at Medium, 960 × 540. The script advances the simulation by 1/20 s per draw. Timings measure the work to draw each frame. RaySynapse excludes the first 60 frames and reports the median of three runs. Each run supplied 817 GPU timestamps for 820 timed frames, with three outstanding at exit.

| Build | GPU p95 | GPU p99 | GPU frames over 20 ms in each run | Cloud lighting passes over 5 ms in each trace |
| --- | ---: | ---: | --- | --- |
| [Continuous refit](https://github.com/creditunionfruitfly/aerialcommandos/commit/90896f9727f108c655db87c84b5fd70d62367d11) | 21.87 ms | 26.82 ms | 74, 83, 65 | 79, 79, 79 |
| [One metre tolerance](https://github.com/creditunionfruitfly/aerialcommandos/commit/22a580ea78f3e28d7f59ce1b93644be6c0c72f37) | 15.11 ms | 17.32 ms | 1, 1, 1 | 2, 2, 2 |

The five millisecond cutoff isolates the expensive work in `Clouds and their light` in each complete trace. The longer flight retains the [project budgets](../../data/measurement.json). At all three capture points the aircraft position, controls, flight state and camera matched. The cloud edges above the right wing now remain smooth during the roll. Full frame mean luma changed by less than one code value out of 255 in all three pairs.

| Continuous refit | One metre tolerance |
| --- | --- |
| ![Coarse edges on the clouds during the bank to the northwest](../images/M3-bank-a.png) | ![Smooth edges on the same clouds at the same heading and bank](../images/M3-bank-b.png) |

## Fort Loofah to the Skyway and back

All three [scripted round trips](../../tests/flights/skyway.json) passed the [GPU, memory and streaming checks](../../tools/qa/route.py) on Apple M5 with WebGPU on Metal at [df919ce](https://github.com/creditunionfruitfly/aerialcommandos/commit/df919ce4ec2f56299c543db3782cb770fab60020). The flight uses Medium at 960 × 540, with 30,302 draws per run. The first 60 warm the player. Each run recorded 30,239 GPU times, three pending readbacks at exit and zero lost samples. The peak committed WebAssembly heap was 755,236,864 bytes. All 90 tile arrivals stayed below twice the median wall time. No terrain request went unresolved.

| Run | GPU p95 ms | GPU p99 ms | Wall median ms | Wall p95 ms | Wall maximum ms | Slowest tile arrival / wall median | Profiler hitches |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 14.60 | 15.89 | 13.90 | 19.00 | 53.39 | 1.351 | 2 |
| 2 | 15.87 | 19.27 | 15.52 | 21.67 | 64.10 | 1.366 | 6 |
| 3 | 16.03 | 18.37 | 15.61 | 22.06 | 80.72 | 1.598 | 13 |

RaySynapse reported a median GPU p95 of 15.87 ms against the 16.6 ms budget. The median GPU p99 was 18.37 ms. The [owner’s reference machines](machines.md) still need their own runs.

**Long frames remain visible in the timing data.** Of 21 flagged intervals, three were the final draw. The [web recorder](../../host/web/host.js) waits for outstanding queue submissions before ending that frame. The other 18 occurred at different frames on each pass. None coincided with a tile arrival. One was four draws later, at frame 25,339 on run 3. Recording commands took 3.2 ms there, compared with the usual 0.9 ms. The slowest interval came 306 frames before the nearest tile change, with 14.62 ms on the CPU and 10.59 ms on the GPU. The trace does not account for the rest of that interval. The stricter hitch-free flight goal remains open.

## Camera continuity

The trip to Green Banana Hole exposed a jump on entering Photo between simulation ticks. The camera inherited flight velocity while the aircraft was paused. The director now receives a stationary subject and the current jump counter on every Photo draw. The [camera regression](../../tests/camera/uneven.cc) starts with a 16 ms frame, moves the eye, resumes flight and checks a coordinate shift. It also verifies that a real unexplained jump still registers.

An independent review examined all 324 frames of three aircraft on Medium and High in Electron at `38fd513`. Across 36 nine-frame sequences, the [detector](../../tools/qa/flicker.py) flagged 43 of 252 middle frames. Inspection against the two neighboring frames identified 33 moving clouds, six wing or tail edges, two microphone booms, one headset edge and one moving whisker. No disappearing rig triangle was visible. The raw detector still flags these events. Medium cloud edges can look coarse in a bank.

## Reproduce

Run from the repository root on a WebGPU machine. The second run requires an existing Electron bundle named M3.

```sh
./dev package --web --pinned
EVIDENCE_DIR=builds/qa/web-chart node tools/qa/chart.mjs --coasts --glints
EVIDENCE_DIR=builds/qa/mac-chart node tools/qa/chart.mjs M3 --coasts --glints
./dev shot --web --input tests/flights/skyway-bank.json --json
./dev measure --web --input tests/flights/skyway-bank.json --runs 3 --budget 16.6 --out builds/qa/bank --json
./dev measure --web --input tests/flights/skyway.json --runs 3 --budget 16.6 --timeout 3600 --out builds/qa/skyway --json
for i in 1 2 3
do
  python3 tools/qa/route.py "builds/qa/skyway/run-$i/frames.csv"
done
```
