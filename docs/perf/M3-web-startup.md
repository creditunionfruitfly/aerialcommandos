# WebGPU startup and the first briefing

In a WebKit capture using Auto, Performance lighting and no upscaling, the browser created FSR and upscaling camera modules at title frame 4. Between frames 12 and 182 it started 20 more `psScene` and two more `psDepth` pipelines. The first briefing frame was 32. These names are shared by several passes, so the trace alone cannot attribute every delay to upscaling.

The [pinned renderer's upscaling guide](https://github.com/creditunionfruitfly/raysynapse/blob/2c1621c4eecc4f7f28db6061756b93da0330cdea/docs/upscaling.md) explains why Off can incur this cost. An upscaler reserved at construction starts background compilation even while drawing at native size.

## Player behavior

Live WebGPU sessions that start with Off omit that reservation. The first selection of any upscaling mode rebuilds the renderer through the existing graphics menu, so it may take longer than subsequent changes. The menu requests its last picture during the switch. A saved non-Off mode reserves the scaler at startup. Returning to Off keeps that reservation until a sample-count change replaces the pipeline.

Four samples always exclude upscaling. Without a reservation the renderer reports zero upscale output dimensions even after drawing. The game checks sky and shader readiness in that case. A live first briefing holds the first pose for three ordinary frame intervals, up to 48 draws, with skip still active. The limits and the notice delay live in [data/cinema.json](../../data/cinema.json).

Windows, scripted shots and benchmark builds retain their existing upscaling preparation. The camera, quality presets and available menu modes are unchanged.

## First checks on Apple M5

With upscaling deferred the next WebKit trace submitted 160 shader modules, down from 188. Asynchronous compute pipelines fell from 47 to 35 and asynchronous render pipelines from 85 to 57. None started after frame 11. The first moving line arrived within 188 ms of the New Campaign command in this test without the film. The longest interval in the moving scene fell from 256 to 90 ms. Both traces used instrumented browser calls while Cycles was running. The [browser test](S2-browser.md) measures the game without those calls.

A separate Chromium test covered the visible output at 960 × 540. The first Native AA request took 2,222 ms from input to a ready view. A second request after selecting Off took 143 ms. Quality was active after reload. Cycling through the presets, changing to four samples, returning to one and enabling the scaler again preserved the paused simulation tick. Across 403 compositor frames, the screen never went blank.

## Reproduce

The [browser review](S2-browser.md) gives the test setup and the earlier measurements.

1. Run `ctest --preset cpu -R "sampling|first-pose|materials|photo"`.
2. With a freshly packaged player, run `node tools/qa/briefing.mjs` in a fresh profile and again on the same machine. Set `BROWSER` to `firefox`, `webkit` or `chromium`. Record title time, first-pose wait, B01 timings and total briefing time separately. Browser profiles may share a driver cache.
3. Run `node tools/qa/presets.mjs` to verify the real compositor while changing modes. For manual review, open Graphics and switch from Off to Quality and back, then repeat after changing to four samples and back to one. Check `game.upscalePrepared`, `game.viewReady` and the active technique in the renderer state. Save an enabled mode, restart and verify the same request. Check for blank frames, rendering errors and missing materials.
