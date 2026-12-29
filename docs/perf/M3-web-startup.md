# WebGPU startup and the first briefing

In a WebKit capture on Auto with Performance lighting with upscaling Off, the browser created FSR and upscaling camera modules at title frame 4. Between frames 12 and 182 it started 20 more `psScene` and two more `psDepth` pipelines. The first briefing frame was 32. These names are shared by several passes, so the trace alone cannot attribute every delay to upscaling.

The [pinned renderer's upscaling guide](https://github.com/creditunionfruitfly/raysynapse/blob/2c1621c4eecc4f7f28db6061756b93da0330cdea/docs/upscaling.md) explains why Off can incur this cost. An upscaler reserved at construction starts background compilation even while drawing at native size.

## Player behavior

Live WebGPU sessions that start with Off omit that reservation. The first selection of any upscaling mode rebuilds the renderer through the existing graphics menu, so it may take longer than subsequent changes. The menu requests its last picture during the switch. A saved non-Off mode reserves the scaler at startup. Returning to Off keeps that reservation until a sample-count change replaces the pipeline.

Four samples always exclude upscaling. Without a reservation the renderer reports zero upscale output dimensions even after drawing. The game checks sky and shader readiness in that case. A live first briefing holds the first pose for three ordinary frame intervals, up to 48 draws, with skip still active. The limits and the notice delay live in [data/cinema.json](../../data/cinema.json).

Windows, scripted shots and benchmark builds retain their existing upscaling preparation. The camera, quality presets and available menu modes are unchanged.

## Reproduce

1. Run `ctest --preset cpu -R "sampling|first-pose|materials|photo"`.
2. With a freshly packaged player, run `node tools/qa/briefing.mjs` in a fresh profile and again on the same machine. Set `BROWSER` to `firefox`, `webkit` or `chromium`. Record title time, first-pose wait, B01 timings and total briefing time separately. Browser profiles may share a driver cache.
3. From Graphics, switch Off to Quality and back, then repeat after changing to four samples and back to one. Check `game.upscalePrepared`, `game.viewReady` and the active technique in the renderer state. Save an enabled mode, restart and verify the same request. Check for blank frames, rendering errors and missing materials.
