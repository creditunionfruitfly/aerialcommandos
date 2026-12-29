# S2 · Wet Feet and the seated cameras

The M2 Mac playtest uses WebGPU over Metal on an Apple M5. The app is an ad hoc signed arm64 Electron bundle. All tests used fresh local pilot profiles. The [milestone exit checks](../../README.md#milestones) still require play on a Direct3D 12 PC and first-time Easy pilots.

## What the first camera test missed

The [earlier test](S2-flight.md) checked how much of the picture changed. A flashing dark patch under Commando’s chin occupied only a small part of the frame. The owner could see it from the cockpit. I reproduced it by holding the close camera still and examining three successive frames.

![The shadow under the pilot's jaw darkens sharply in the middle of the top row. The same three instants after the correction are shown below.](../images/S2-shoulder.png)

The closed jaw uses opaque hair shading. The close cameras use a logarithmic split for the sun shadow maps. The exterior view keeps its longer-range lighting. The shoulder camera also moved clear of the headset. The revised canopy has outward-facing glass. Blender clearance checks covered 263 poses, including the widest field of view.

| Matched WebGPU sequence | Largest single-frame patch before | After |
| --- | ---: | ---: |
| Cockpit, 42 frames | 1,724 px | 2 px |
| Pilot, 85 frames | 1,835 px | 1 px |

These are connected areas at 1280 × 720. The focused rerun covered 768 frames at Balanced and High, including banks. The largest remaining patch measured 42 pixels at the edge of the HUD. The local check uses both neighbors and accounts for moving objects before flagging an isolated brightness change. Its limits and regions are in [continuity.json](../../data/art/continuity.json). Passing the test only covers the recorded views.

## Lighting during a bank

The five-preset review found a second problem. On slow frames at cruising speed the jet could travel farther than the renderer’s 12 m threshold for a teleport. The indirect light would settle again after its 30-frame cooldown. In a controlled replay at the web host’s maximum 100 ms step, the pilot lit up at samples 16, 47 and 78. The director registered zero cuts. Selecting surface bounce in place of probes in build `20080e6` kept indirect light enabled and removed all three pulses.

![In the upper strip Commando lights up between frames one and two. The same three instants below stay evenly lit.](../images/S2-light.png)

The [lighting test](../../tools/qa/lighting.mjs) compares 100 consecutive frames of the same pilot view after a right bank. Its largest step in mean brightness at Balanced fell from 25.79 to 0.45 or less on a 0–255 scale. High measured 0.49. The limit is 7. The test uses the host’s scripted clock to provoke the issue. It does not measure speed on the display.

One press now advances graphics settings once, including when a slow switch to 4× MSAA holds up the release of the key. The preset test holds the key for 40 frames and checks the selected setting and the finished view.

## Changing quality in flight

A canvas readback can miss a change that the player sees. On two automatic changes during a flight the browser compositor displayed the solid page background for 1.55 s and 0.68 s while the new view was compiling. Build `81c3c7d` keeps the last completed picture visible through that wait. It releases the spare canvas when the pilot leaves graphics settings and Auto can no longer lower the tier. The same two changes produced zero blank pictures in 318 frames of compositor output. A held frame still counts as a pause when measuring play.

The test uses the browser compositor in [presets.mjs](../../tools/qa/presets.mjs) because the player’s own frame count can stop during a resize. Camera tests continue to inspect the actual flight images between changes.

## Mac playthrough

Build `7bea12e95624` entered New Campaign, played the boarding sequence, took the runway, saved, reloaded and continued the mission. Cancelling the quit prompt left the campaign active. On the range I checked lock, missile, orange, peel, target selection, sustained fire and a reset. A chart jump away from Fort Loofah changed the origin. Coming back through Extras restored the menu and title music.

The title, pilot and boarding shots below are from that build. The full-size app icon and the Finder sizes show Commando on the dark instrument dial.

![The pilot and the wingman beside the new title lettering](../images/S2-title.jpg)
![The boarding scene in the game](../images/S2-boarding.png)
![The pilot's seated view](../images/S2-shoulder-flight.jpg)

The menu starts the theme before preloading flight sounds. Each briefing line, the bottle cues, the pencil and the first takeoff transmission were heard by the game mixer. In the first run the takeoff call had arrived too late. The test now fails on a skipped cue. The boarding reference is [the owner’s vitamin sequence](../reference/commando-vitamin-c.png).

The unfinished opening remains outside the playtest. The developer camera test followed twelve shots on ten Blender tracks, including the two insert cuts. The 2,160-, 5,400- and 3,953-frame runs all completed with zero guessed cuts. Each of the three flight rigs also passed 52,730 uneven intervals across 96 origin shifts.

## Water uploads on the duck range

The owner reported a 4,192,512-byte source and a 5,226,752-byte request. A strip 64 texels across and 320 rows high starting at (448, 0) reproduces both counts. The source advances in four-byte pixels. RaySynapse takes the row stride in texels. Passing 1,024 instead of 4,096 leaves a 1,306,880-byte request and keeps the rows aligned.

The [CPU test](../../tests/world/swell.cpp) copies rows into a separate texture and checks every pixel, including the bottom right corner. The [browser drill](../../tests/flights/wakes.json) fired through the surface and both workboat wakes. Its largest update was 384 rows. The Mac run reached a 320-row update at tick 736 and continued through the chart, title and saved campaign.

![Training pass over the water after the Mac player uploaded a 320-row strip](../images/S2-wakes.jpg)

## Timings and limits

The browser drill took 14.6 ms at the median and 154.6 ms at worst over 1,686 frames at 960 × 540. The early Wet Feet replay at 1280 × 720 took 7.5 ms at the median and 182.4 ms at worst over 11,521 frames. These are scripted runs on Apple Metal 3. Rendering the film in Blender at the same time affects the results.

With that load, manual High in Electron at 2524 × 1460 measured 83.4 ms median and 216.7 ms p95 over 180 presentation intervals. Auto uses a smaller flight buffer. Performance under these conditions falls short of the 60 Hz goal. The graphics menu can incur an extra pause when switching between profiles. M2 recreates the WebGPU pipeline to release old reflection bindings.

Hard banks in this slow High run produced 30 guessed cuts. A repeatable 14-second test with Easy controls at up to 100 ms per frame reproduced seven per rig. Over a turn, the aircraft’s acceleration can put it more than 25 cm from the director’s constant-velocity prediction. The M3 review must cover this case and the cost of switching settings.

The CPU suite flew wins with the Tangent, Pulp Wagon and Zephyr Peel in Easy and Sim. An uncorrected departure also lost the mission in both modes. The Windows CI job runs portable code and packages the player. It cannot validate a hardware cockpit view.

## Reproduce

Run these commands at the project root on a Mac with the app dependencies described in [Getting started](../../README.md#getting-started). The tools use disposable profiles. Captures and state files stay beside the app.

```sh
./dev package --web --pinned
node tools/qa/lighting.mjs
TIER=high node tools/qa/lighting.mjs
node tools/qa/presets.mjs
pnpm package:mac M2-wakes
node tools/mac/smoke.mjs M2-wakes
node tools/mac/campaign.mjs M2-wakes
LAND=1 node tools/mac/fly.mjs M2-wakes
for quality in auto low medium high cinematic
do
  node tools/mac/rig.mjs M2-wakes "$quality"
done
python3 tools/qa/continuity.py builds/M2-wakes/rig-*
python3 tools/qa/flicker.py builds/M2-wakes/rig-*
node tools/qa/camera-switch.mjs
pnpm play
```

The continuity tools require Pillow, NumPy and OpenCV. Inspect every flagged frame at full resolution, especially while banking. Significant motion at a silhouette can create a large difference without a change in the underlying surface.
