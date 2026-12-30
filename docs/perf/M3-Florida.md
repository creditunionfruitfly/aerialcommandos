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
| Key West | 60.00 | 17.4 | 60.00 | 16.7 |

The [long flight](../../tests/flights/skyway.json) separately measures GPU time, tile arrivals and the committed WebAssembly heap. The owner selects [reference machines](machines.md) for qualification.

## Camera continuity

The trip to Green Banana Hole exposed a jump on entering Photo between simulation ticks. The camera inherited flight velocity while the aircraft was paused. The director now receives a stationary subject and the current jump counter on every Photo draw. The [camera regression](../../tests/camera/uneven.cc) starts with a 16 ms frame, moves the eye, resumes flight and checks a coordinate shift. It also verifies that a real unexplained jump still registers.

An independent review examined all 324 frames of three aircraft on Medium and High in Electron at `38fd513`. Across 36 nine-frame sequences, the [detector](../../tools/qa/flicker.py) flagged 43 of 252 middle frames. Inspection against the two neighboring frames identified 33 moving clouds, six wing or tail edges, two microphone booms, one headset edge and one moving whisker. No disappearing rig triangle was visible. The raw detector still flags these events. Medium cloud edges can look coarse in a bank.

## Reproduce

Run from the repository root on a WebGPU machine. The second run requires an existing Electron bundle named M3.

```sh
./dev package --web --pinned
EVIDENCE_DIR=builds/qa/web-chart node tools/qa/chart.mjs --coasts --glints
EVIDENCE_DIR=builds/qa/mac-chart node tools/qa/chart.mjs M3 --coasts --glints
./dev measure --web --input tests/flights/skyway.json --runs 3 --budget 16.6 --timeout 3600 --out builds/qa/skyway --json
for i in 1 2 3
do
  python3 tools/qa/route.py "builds/qa/skyway/run-$i/frames.csv"
done
```
