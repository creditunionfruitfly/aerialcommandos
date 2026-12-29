# Aircraft detail and film playback

## Aircraft at a camera change

A quick change of view can make the renderer request a smaller texture while the earlier, finer level is on its way. On one M2 Pages launch the browser canceled two requests to `tangent.pages`. On one local Florida chart run it canceled eight. Both servers supported HTTP 206. Starting Easy again worked, so a single successful start was a poor test for this problem.

The three flyable jets now carry the full set of texture levels in their model packs. The renderer can share the same 28 complete images between the three aircraft. This keeps the pilot, panel and airframe available when the camera crosses the canopy. Model streaming stays on for other eligible models. Florida tiles still arrive as the pilot moves.

### Compressed imports

The Engine Engineer imported each GLB twice using the same pinned importer, animated skeletons and compressed textures. Only the `--stream` switch differed. These are bytes on disk before any HTTP compression.

| Aircraft | Initial pack with streaming | Separate pages | Complete pack |
| --- | ---: | ---: | ---: |
| Tangent | 21,531,149 | 9,171,108 | 26,691,293 |
| Pulp Wagon | 22,273,148 | 9,193,572 | 27,455,720 |
| Zephyr Peel | 20,987,912 | 9,061,256 | 26,038,192 |
| Total | 64,792,209 | 27,425,936 | 80,185,205 |

The first download grows by 15,392,996 bytes. The complete set of files shrinks by 12,032,940 bytes. All 777 texture levels, 38 geometry pages, skeletons and mesh levels matched between the imports. Transcoding the resident UASTC data with the pinned Basis decoder reproduced all 751,872 deferred BC7 blocks.

Use a normal build for these comparisons. The live editor reads the global streaming settings when a model changes and can temporarily replace a resident cockpit or film miniature with a streamed model. After saving models, stop the editor and run `./dev package --web --pinned`. Exercise `pnpm site:test`, then `node tools/qa/aircraft.mjs` and `node tools/qa/chart.mjs`. The chart test waits for terrain, mesh changes and detail reads to settle before a photograph and records any failed request.

To check Commando’s face and the cockpit in motion, use the [Mac bundle](../../README.md#getting-started) with a fresh pilot. The rig test keeps its profile separate. Repeat with `high` and inspect any reported triangle against the preceding and following frames.

```sh
for jet in tangent pulp_wagon zephyr_peel; do
    node tools/mac/rig.mjs local medium --aircraft="$jet"
    python3 tools/qa/flicker.py "builds/local/rig-medium-$jet"
done
```

## Captions and the last frame

The Windows video surface sits above the game HUD. At 4:3 and 16:10 the earlier caption and skip positions overlapped it. The movie and the text now use one [layout](../../src/film/framing.hpp). During live briefings the captions sit inside the picture. During Windows movie playback the top and bottom bars hold the prompt and captions. The web player uses the video's English text track.

`ctest --preset cpu -R 'framing|playback'` checks eight window sizes, including odd dimensions and ultrawide, and clock readings one frame either side of the end. A clock reading of 90 s alone cannot end the screening. The decoder signals completion after presenting the last frame. A held skip still advances immediately when its timer fills. An error or stalled decoder returns control to the briefing or Extras.

On the Windows review PC, play the opening in a 4:3 window, resize it to 16:10 during dialogue and finish at 16:9. Confirm that the complete lower caption and the upper skip indicator stay clear of the picture. Let the final title run into the briefing, then use Extras for a second screening and a held skip. The portable checks do not test the Windows video driver.
