# Act 1 route review

See [the playtest guide](../playtest.md#fly-act-1) for the controls. The [first flight review](S3-act.md) covers the short approaches, the stopped clock during the reveal and the full bottle. The longer campaign keeps Wet Feet short so the first landing comes early. Each of the other four missions has a choice of approach and checkpoints along the way.

## Both ways to the objective

Run `ctest --preset cpu -V -R '(_route|ducks|chapters|logbook)$'` with the Florida tiles present. This table gives successful Easy flight times in seconds from the regular Tangent runs at `5f1f9de`. The primary route uses 18 ticks of reaction delay and the alternate uses 36. The Sim replays use both routes and vary the aircraft. These are simulation times. They exclude the live scenes and the replay.

| Mission | Primary | Alternate | Check |
| --- | ---: | ---: | --- |
| Swan Song | Marsh 974.5 | Lakes 963.2 | 22 saved positions and 7 hits |
| High Tide | Wide 798.9 | Tight 779.3 | 9 drops and 9 hits |
| Thread the Needle | Inland 809.7 | Water 764.3 | 23 saved positions and no firing |
| Going Bananas | North 795.4 | South 769.8 | 4 scouts and 9 hits |

The [duck replay](../../tests/replay/ducks.cpp) makes the extra pass only when the hidden duck signal appears. Two continuous logbooks, Easy on the primary routes and Sim on the alternates, collected all fifteen medals. Both waited 600 ms to respond. The ordinary routes earned the finish and clean medals without collecting a duck.

## Formation and sonar

[Inland](../images/S3-high.png) and [over water](../images/S3-low.png) show tick 6,780 of the same display at `5f1f9de`. The inland jet is at 3,049 ft and heading 027°. The other is at 920 ft and heading 310°. The guns, missiles and oranges remain locked on both approaches. The review at tick 5,080 found aliasing on the distant banks during the turn. [The bank survey](../references/approaches.md#reading-the-banks-from-the-air) checks the nearer, 160 m mesh against its source.

The first trip offshore caught an out-of-range vertex color in the sonar marker. The [first pulse](../images/S3-echo.png) at `53849a4` shows a scan at 64% after rescaling the crest. The [color test](../../tests/data.test.mjs) exercises the same limit. Repeat all three 960 × 540 Low captures with `pnpm play --approaches` on a WebGPU machine.

## Listening to the flight

For the reference level, set `RECORD_ACT=1` and `ACT_REFERENCE=1` before running `node tools/qa/act.mjs` against a pinned package. Choose a fresh `EVIDENCE_DIR` for each run. Set `ALT_ROUTE=1` for the other four approaches. The [mixer check](../../tools/qa/listen.mjs) reads the five recordings, compares the distinct voice files with the displayed speakers and captions and sends decoded samples to FFmpeg's EBU R128 meter. Run `node tools/qa/listen.mjs path/to/evidence`. It excludes the film and the time spent in menus. Peak readings include the browser recorder's Opus encoding.

[Thirteen seconds from Swan Song](../images/S3-radio.ogg) cover the order to listen, the rattle and Satsuma's reaction. [The route choice](../images/S3-marsh.png) follows the first fight and visit to Juice Box. Both come from the WebGPU run at `5f1f9de`. Its first 600 seconds of recorded play measured −18.9 LUFS and −1.2 dB true peak at full in-game gain.

## First flights, retries and storage

The WebGPU package at `4b8767a` ran in fresh profiles on the M5. Two Sim pilots used the same controller layout. The first ran off the runway at tick 1,484 and reached [Retry checkpoint](../images/S3-session.png). The second burst all three ducks, raised and lowered the gear, landed and stopped at tick 10,531. The test waited for **Next mission** after the replay.

- With pilot storage disabled, **Progress lasts until exit** stayed on the title, Campaign and debrief after the temporary notice expired. The test still reached the runway. In a separate Free Flight profile a rejected write left **Save failed** on Pause. A second save succeeded and reopened after reload.
- [Trying to put missiles on P](../images/S3-shortcut.png) left J assigned. Bank left stayed on A when the pilot tried M. An earlier profile with P and M in use recovered V and G. In Practice Range both inventories dropped by one, I still operated the gear and P opened Photo mode. The Windows F11 guard needs a keyboard check on Windows.
- The pilot interrupted the briefing 7.933 seconds in, during the gulp. After two mixer fade intervals the runway had one idle loop and Honeybell's takeoff order. No briefing line, pencil stroke or bottle sound remained. The browser test used the internal audio clock while leaving the system output device alone.
- [Continuing on the trail](../images/S3-return.png) placed the save message under the throttle, clear of the sight. After an interrupted download the returning pilot heard Satsuma's order with its caption for 166 ticks. A second copy arrived after the order had expired and stayed silent.

With the HTTP player running, set `NO_AUDIO_DEVICE=1` and `SKIP_DURING_GULP=1` and run `node tools/qa/sim.mjs <URL>`. Run `node tools/qa/bindings.mjs <URL>` separately. For the radio interruption use `CHECK_RESUME=1` and `SKIP_OPENING=1` with the Act 1 test. Use a fresh `EVIDENCE_DIR` each time.

## Reading the distant bank in motion

Compare [before](../images/S3-bank-before.png) and [after](../images/S3-bank.png) at tick 5,080. Two distant stretches of shoreline cross the view in Satsuma's low turn. The old drawing alternated sharply between uncovered water and ground at the grid join. At long range both surfaces now use one wet-silt finish where the bank is too narrow to resolve. The first finish at roughness 0.39 made the darker edge shimmer more at 720p. The second, 0.28, brought it below the original level.

The table measures changes in display luma. Each sample compares the picture with the mean of its two neighbors at the same tracked shoreline position. Lower values mean less flicker. The last column checks how much of the difference between the two distant banks survives.

| Preset and internal size | Dark flicker | Bright flicker | Contrast retained |
| --- | ---: | ---: | ---: |
| Low 960 × 540 | 3.119 → 1.911 | 1.818 → 1.035 | 95.6% |
| Low 1280 × 720 | 0.833 → 0.780 | 0.498 → 0.395 | 96.6% |
| Medium 960 × 540 | 0.416 → 0.343 | 0.616 → 0.556 | 94.6% |
| Medium 1920 × 1080 | 0.404 → 0.387 | 1.030 → 1.026 | 98.8% |

On Low at 960 × 540 the share of columns with a bright point at least 12 luma levels above both neighbors fell from 32.56% to 1.23%. A few points remain. Foreground island RGB values were identical on Low and changed by at most one level on Medium. This sample spans 0.4 seconds. The [comparison script](../../tools/qa/shore.py) fits roll from the captured bank angle and tracks the join on a flat water plane. Wave height and pixel alignment affect the result.

To reproduce, generate one input outside both checkouts with `python3 tools/qa/shore.py --flight`. Redirect it to `banks.json`. At `8130417`, run `./dev shot --web --input /path/to/banks.json --quality low --size 960x540 --out /path/to/low/bank-old-SD --timeout 2100`. At `e2abf36`, use `bank-new-SD`. Repeat at 1920 × 1080 with the suffix `-HD`, then repeat all four with `--quality medium` in a separate `medium` directory. With NumPy and Pillow, run `python3 tools/qa/shore.py --compare /path/to/low 8130417 e2abf36` and repeat for `medium`.
