# Fort Loofah briefing visibility

The [cast selection](../../src/film/briefing-cast.hpp) runs before animation on the low tier of browser Auto. It uses the shot and canvas size for the frame being drawn. The stage advances hidden clips without skinning them. A cut or a resize outside the tested range restores the required actors on the same frame. The name tape, bottle cues, voices and captions keep their existing timing.

## Camera and shadow survey

I sampled the [Blender tracks](../../data/art/previs.json) through the [camera conversion](../../tools/film/cut.mjs) and the engine's cubic interpolation at 60 Hz. The test frustum combines the widest horizontal view at 2.35∶1 with the tallest vertical view at 4∶3. It includes the picture under the bars. I used the Fort Loofah morning sun direction (0.78425, 0.60470, −0.13892) in engine coordinates.

| Shot | Hidden | Smallest measured clearance |
| --- | --- | --- |
| B01 Step | Juice Box | Its 250 m half-extent box and shadow down to the apron stay over 3,200 m behind the camera. Keep the wing behind the stairs. |
| B02 Call | Juice Box, Marmalade and stairs | The officer clears the right edge by 0.325 m and the steps by 0.271 m. Sun shadows travel farther right. The tanker remains over 3,399 m behind the camera. |
| B03 Name | Juice Box, aircraft and pilot | The tanker and shadow clear the right edge by 2,044 m. The parked airframes and shadows clear the picture by 0.501 m and the pilot by 0.418 m. |

For Marmalade I enclosed weighted mesh vertices per joint, included facial morphs, sampled the idle clip with head and jaw offsets and padded the result by 20 cm. I checked the stair mesh directly. The stairs enter the full camera frustum at 32∶9.

For B03 I tested every parked triangle on all three jets and padded the seated pilot's joint bounds by 4 cm after sampling idle, nod and scan. I bounded the plane coefficients over the shot and checked the corners against each plane. For shadows I kept planes whose clearance increases along the shadow ray and combined opposing planes into planes parallel to that ray.

## Measured pose ranges

The WebKit, installed Firefox and Chromium captures at `a4dac0b` each recorded these spans for the Tangent in Auto. The unit is the range of the latest contiguous CPU deformation edit. The GPU can combine several edits.

| Scene | Bytes | Tankers shown | Aircraft shown |
| --- | ---: | ---: | ---: |
| Step | 9,005,376 | 0 | 1 |
| Call | 6,001,024 | 0 | 1 |
| Name | 1,511,616 | 0 | 0 |
| Runway | 7,493,760 | 1 | 1 |

In [the resize test](../../tools/qa/briefing-cast.mjs), Chromium starts at 1280 × 720. During Call it widens the window to 1280 × 512. Both ends of the moving range return, restoring 9,005,376 bytes for Call and Name. The tanker returns too. It lies between the endpoints, so its visibility is tested independently. Returning to the original aspect during Name restored the officer-only span. The jet, shadow, stores and tanker returned on the runway. These captures are separate from the [frame timing runs](S2-browser.md).

## Regression checks

Run `ctest --preset cpu -R briefing-cast` for the exact [aspect limits and starting positions](../../data/art/briefing.json), resize transitions, unknown shots, both control modes and all three aircraft. After a pinned web package run `node tools/qa/briefing-cast.mjs` for the cuts and resize, then `node tools/qa/briefing.mjs` for uninterrupted timing. Manual quality, scripted captures, desktop and out-of-range canvases keep the full cast. Repeat the survey after changing the cameras, blocking, models, gestures or light.
