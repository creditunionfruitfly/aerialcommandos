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
