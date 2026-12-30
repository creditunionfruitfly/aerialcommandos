# Act 1 flight review

## The first uninterrupted campaign

On 30 December 2026 an isolated WebGPU profile on an Apple M5 played the 90-second film and all five missions at `373eb00f`. The pilot ran [the keyboard test](../../tools/qa/act.mjs) and followed the displayed Easy instructions. It did not inject simulation ticks, scores, positions or checkpoints. All 20 briefing clips played, each mission ended with two medals and all ten survived a reload. Each chapter finished with zero skipped sounds, zero missing terrain samples and no fallback camera cuts. These were the first, short approaches to the five objectives.

| Flight | Simulated ticks | What was checked |
| --- | ---: | --- |
| Wet Feet | 10,463 | Takeoff, gunfire, paired locks, turn home and runway stop |
| Swan Song | 2,877 | Swap between two crossing swans and finish on the gold one |
| High Tide | 6,274 | Four orange drops on moving decks |
| Thread the Needle | 4,693 | Six gates and the [unarmed span crossing](../images/S3-span.png) |
| Going Bananas | 4,690 | Two escorts, resupply, a stopped flight clock during the reveal and three chambers |

Selecting Campaign after the final debrief opened the logbook without relaunching the boss. The pilot equipped the last camouflage and the first nose art in the [Hangar](../images/S3-hangar.png). Both were still on the Tangent after a second reload and an air start. A separate Electron run at `f9a5cc1` covered the initial flight sequence before the end-of-act menu change.

## Close-up and sound

The [surface](../images/S3-emerge.png) at `45712c31` and [pour](../images/S3-command.png) at `a07d5dfe` show the revised cameras, bottle contact, whiskers and near eye. The bottle turns in the paw so that the lens sees the full label. The boss replay checks the projected edges from the pour to the cheek bulge. These are 960 × 540 WebGPU Low captures from [the focused boss flight](../../tests/replay/mission-05.json). The sonar ring disappears before the crew comes up. The cheeks and throat move in separate beats.

[Listen to 30 seconds in play](../images/S3-reveal.ogg) from the first test. The recording starts before Rind speaks and includes the rattle, clicks, pour, brief silence, gulp and return to play. It comes from the game mixer before the test browser’s muted output. The browser recorded two channels at 48 kHz. There is no microphone input. The five chapter recordings measured −23.8, −24.2, −24.8, −24.0 and −23.0 LUFS at the default in-game settings. The engine reported −23.91 LUFS at the end.

The recording caught Satsuma interrupting Commando after a third of a second on the first puncture. The next build queues that order, leaves subsequent lock confirmations to the lock tone and adds a full-level meter run. The [speech edit](../../data/audio/act.json) and [mix levels](../../data/mix.json) record the choices.

## Checkpoint radio

On the short route at `a07d5dfe`, the [landing card](../images/S3-south.png) explains the southbound leg while Marmalade gives the final landing direction. The pilot finished Wet Feet in 10,467 ticks with the two standard medals and all four briefing lines.

At the second Swan Song order, the pilot returned to the title, reloaded the page and chose Continue. The test delayed Satsuma’s audio until Pause. The [caption](../images/S3-continue.png) stayed visible for 141 flight ticks from the first audible sample after resume, covering the full 2.21 seconds. On the second reload, delivery came after the order expired. Neither the line nor its caption restarted. The HTTP test uses the same switch on the longer approach with the earlier tailing instruction.

## Reproduction

Use a clean checkout and install with `pnpm install --frozen-lockfile`. Run `./dev package --web --pinned`. On a WebGPU machine, run `node tools/qa/act.mjs` against that package. A full browser URL or a local Electron build label can be passed as the argument. `RECORD_ACT=1` captures a separate file per chapter. `ACT_REFERENCE=1` sets the isolated profile's in-game sliders to full for the meter. The test profile is deleted on exit.

Set `CHECK_RESUME=1` to stop at Swan Song’s first regional call. The pilot returns to the title screen, reloads the logbook and picks Continue. Over HTTP the test holds the radio download open through a pause, then checks that the resumed speech keeps its whole caption. It repeats the flight with a late delivery to make sure an expired order stays silent. The Electron check reads the installed sound through the app’s own file handler.

Windows packaging runs in CI. A reference Windows hardware flight and a first-time human playthrough remain owner checks. Rendering ran concurrently during the first automated campaign, so the flight times above establish gameplay progression only.

## Wet Feet with a controller

At `6263ebc`, run `node tools/qa/sim.mjs` after the CPU build and the pinned web package. Four isolated WebGPU profiles check a missed takeoff, a clean landing, the [inverted keyboard](../images/S3-sim-controls.png) and three power-down bindings. The controller is a recording delivered through the browser's Gamepad API. Physical stick feel remains a separate check.

The first pilot ran off the runway at tick 1,484 and reached Retry checkpoint. The second popped all three ducks, turned north and stopped at tick 10,531. On return the cue asked for D-pad left at tick 5,840. At 7,388 the gear and flaps were both moving. The first sampled confirmation at 7,476 had both levers and both surfaces fully extended. The rollout cue asked for the right side of the D-pad and the left trigger.

With inverted pitch, the third pilot changed the forward binding to J and power to K. The runway card named both controls, and K raised the throttle. The last pilot checked the actual throttle response in Free Flight with X, then J as the alternate, then I as the primary. The active alternate matters because a windowed browser can reserve Left Control.

## Reference pass on the Mac

The Apple Silicon Electron package at `a07d5dfe` passed a second uninterrupted keyboard flight from the runway through the fifth debrief. This time the pilot skipped the opening and moved the isolated profile's sound sliders to full. All 20 briefing lines played, the flight log recorded no missed calls or truncated captions, and ten medals and both paint choices survived reload. On the first puncture Commando finished speaking before Satsuma came in.

The five stereo files, joined without the menus, measured 577.98 seconds, −18.6 LUFS integrated, 8.6 LU loudness range and −1.0 dBTP in FFmpeg's EBU R128 meter. The individual readings were −18.4, −19.3, −19.6, −18.7 and −17.7 LUFS. The internal limiter's largest reduction was 2.15 dB during Wet Feet. These short approaches leave the reference recording 22 seconds shy of the sound bible's ten minutes.

The timing run used Electron 45.8.2, WebGPU on Apple M5 Metal and Auto at 1264 × 729 with Performance lighting. Blender was off the GPU. These are intervals between displayed frames, including the display clock. They establish 60 Hz delivery on this Mac. The README's per-preset GPU budgets require separate measurements on the reference machines.

| Flight | Frames | Submitted fps | Median | 95th | 99th | Longest | Over twice median |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Departure | 240 | 60.01 | 16.7 ms | 18.1 ms | 18.6 ms | 18.7 ms | 0 |
| Tampa Bay | 360 | 60.00 | 16.7 ms | 18.2 ms | 18.5 ms | 18.7 ms | 0 |
