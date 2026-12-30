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
