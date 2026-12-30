# Florida approach review

Match the weather, time, view angle and output size when comparing shots. Take a wide view on arrival and a second pass near 100 m above local ground or water. Wait for the terrain queue to settle. Keep a separate capture of the arrival in motion to catch late tiles, displaced foam and objects appearing all at once.

## Comparisons in the player

| Place | First comparison | Closer inspection |
| --- | --- | --- |
| [Fort Loofah](fort-loofah.md) | Compare the runway view with the easy air start. The same paint, taxi joins and apron should be visible both times. | Look south across the sheltered spring. Check the two shores for a solid pale ring, repeating grass squares, gaps underneath the bath and steam clipping through the canopy. |
| [Skyway](tampa-bay.md#low-approaches) | Compare the approach from Fort Loofah with the opposite direction. Keep the frames clear of UI and the bridge clear of action. | Check the fishing piers where they touch each bank. Narrow spits can disappear in the coarser grid. The tidal openings should stay clear of land and the road should remain above the channel. |
| [Downtown Tampa](tampa-bay.md#hillsborough-waterfront) | Look north along the river. The expressway should cross in front of the central cluster. Compare the round tower and peaked roof against the reference skyline. | Follow the bend toward the covered walk. The west bank has a small inlet and broad areas of low-detail grass. Check the waterline against the stone wall, the clearance under each white roof, and the change to the regional ground outside downtown. |
| [Lake Eola](orlando.md) | The measured oval and east cove should hold as the shoreline fills the frame. Compare the landing and side streets against the aerial view. | Look across the water toward the low path. A dark brown inland surface should remain above sea level with no open-coast swell. Check the western transition to the coarser city and the edges of the elevated water in reflection. |

The eight CPU projections of downtown showed a clear skyline from the southern approach. A separate clearance check found that a covered section overlapped a low bridge by 0.85 m. Moving that canopy one surveyed segment downstream gives clearance on both sides. The west shore and distant blocks are less detailed than the east promenade. The [remaining chart pins](free-flight.md) need their own surveys before similar low passes can be judged against real landmarks.

Compare the same shots in each shipping player. The [round-trip test](../../tests/world/route.cpp) measures tile continuity. A frame-time trace and live footage of the route are still needed to judge smoothness.

## Detail in motion

For each scenery class, record a continuous descent and climb through all three distances in [Addendum C](../canon.md#addendum-c-scenery-at-flight-altitude). Use the same time, weather, speed and route on each comparison. Cross a detail boundary, bank while looking back at it, then cross it again. Pair each clip with the preset, frame times and the active and accepted tile keys. In the [stream report](../../src/world/stream.hpp), a change in `tileRevision` identifies an accepted tile even if an eviction leaves the resident count unchanged. A late read after a chart jump must keep the destination’s base visible until the finer terrain has loaded.

| View | Inspect on both passes |
| --- | --- |
| High over the district | Compare the silhouette and color against the aerial reference. Distinguish roof masses, open ground and clusters of trees. Check the texture maps at shallow angles and through mist. Watch for a visible grid, shimmer in the distance and whole groups appearing together. |
| Middle distance on approach | Look for separate crowns, varied roof heights, terraces, piers and edges of roads. Watch the material maps for a change in scale, roughness or color as the finer geometry arrives. Check the opposite bank in reflections. |
| Near ground or water | Inspect trunks, branches, foliage, façade depth and trim, roof edges, bridge cables, contact shadows and joins to the ground. Track the same features on departure to check that shapes, light and motion remain continuous. |

The preliminary M3 player uses [distance thresholds with hysteresis](../../src/world/florida.cpp) for groups of meshes. For example, the [downtown towers](../../data/world/downtown.json) enter at 93 km and their roof fittings at 11.2 km. [Waterfront geometry](../../data/world/riverfront.json) enters at 12.4 km and its trees at 7.5 km. Those distances measure slant range to the group origin. Groups can still appear in one frame. Much of the city ground beyond the modeled blocks uses color from above. Trees use cutout foliage, and buildings share families of materials. The owner’s later scenery review needs detailed meshes and material maps at all three distances, including for ordinary streets, buildings and trees. These static exports alone cannot establish that standard.

For the cloud and mist review, study the skydive and space station drop only in the owner’s [HoldMyHand Git repository](https://github.com/creditunionfruitfly/holdmyhand). Keep the repository read-only. Compare the depth, light and motion of each layer during descent. Use the sequences for visual reference only and build the game’s effects with original assets.

## Reading the banks from the air

On the lake and Gulf approaches, one 160 m cell could span 18 to 24 pixels at 960 × 540. Look for a string of right angles along an otherwise curved bank. The [terrain builder](../../src/world/shoreline.hpp) can now move a coarse vertex one 40 m survey step along either axis, staying on the same side of the waterline. The [two bank slopes](../../data/world/stream.json) rank nearby samples. The selected point takes its height, shore distance and material from the same source as contact. The collision field is unchanged.

Only a patch entirely within one loaded 40 m grid can use this fit. Its first two rows on each side stay fixed to preserve straight joins and edge normals. The fit also skips the source blend, all 10 m theater footprints, Fort Loofah and the Skyway reserve. Rebuilding a patch uses the existing four sample reads. There is no extra pass or transfer. The 298 terrain slots still contain 106,386 vertices and 190,720 triangles including skirts, or 9,097,344 bytes of vertices and indices.

For the [saved Easy views](../../data/world/review.json), project pixel centers onto mean water level. Count where the 160 m triangles disagree with the contact field about land or water. This local CPU comparison against `5f1f9de` includes unchanged seams and ignores occlusion, lighting and waves.

| View | Samples | Disagreements before → after | CPU µs per patch before → after |
| --- | ---: | ---: | ---: |
| Swan Song, trail | 30,584 | 1,207 → 926 | 128.5 → 102.1 |
| Swan Song, course | 21,355 | 381 → 339 | 132.2 → 101.4 |
| High Tide, open Gulf | 45,003 | 0 → 0 | 90.3 → 64.3 |
| High Satsuma approach | 56,290 | 1,389 → 1,227 | 111.3 → 84.6 |
| High formation turn | 81,643 | 499 → 472 | 94.9 → 69.0 |
| Low Satsuma approach | 6,246 | 0 → 0 | — |
| Low formation turn | 15,429 | 56 → 52 | — |

An independent sweep at 10 m intervals against the interpolated regional grids reduced disagreements from 4,919,957 to 4,664,414. All 42 regions with banks improved. The three open-water grids stayed identical. At 55 m altitude the nearest changed vertices were 3,037 m away over the Gulf and 3,091 m away over the lakes. Five views along the bridge, including the pass at 31.3 m, retained every original vertex.

Each rebuild time is the upper median of 16 alternating CPU batches of 27 patches after two warmups using the player tile sampler on an Apple M5. Other work was running on the machine. These timings exclude capture and rendering.

Run `ctest --preset cpu -R '^shoreline$' -V` with the Florida tiles present. The [regression](../../tests/world/shoreline.cpp) isolates changed patch interiors in the saved views and checks winding, shared edges, contact heights and low passes. Fly the same routes to check the change to finer geometry and measure frame time.

## Tree shapes in Act One

The first low projection over the eastern cove showed crossing sheets of leaves nearly reaching the ground. They hid the trunks. The [new stands](../../src/world/foliage.cpp) put shorter sprays around the shoulder and flatter tufts above it. That exposes the forks and the gaps between the stems. From above, solid crowns with a [broadleaf map](../../src/world/bark.hpp) hold the mass of each grove even when the individual leaflets become too small to resolve.

At the airfield the first palm masks merged into broad paddles nearby and vanished entirely at the two coarsest individual mip levels. Inspect the broken edges against the bright sky from the taxi lane. Follow the same row into the distance. Each folded frond flattens onto the same outer UV edges as it recedes. The last palm tiles retain the stem at the alpha threshold. The trunk uses continuous tapered rings with horizontal scars. Look for upright fissures on the hardwoods.

The [stage](../../src/world/levels.hpp) chooses the simpler triangle lists for each view using a surface error in metres. Shadows use the same lists with their own texel scale. Stands with enough trees split into four sectors. The crowns stay out to [18.4 km](../../data/world/foliage.json), beyond the district cut for the individual branches and fronds. Compare the shape of the base against the edge of the runway and the lake water. The original planting points and swept volumes are unchanged.

### Repeating the measurement

Build the review tool as below, then run `python -B tools/map/review.py eola --levels`. Repeat for `tampa`, `skyway` and `fort`. Each run checks UV area, winding and the material boundaries of every alternate index list. The pinned stage then selects the meshes over a [fixed descent and climb](../../data/world/review.json) on the CPU. The tool rejects a reversal in detail on either pass.

| Plantings, triangles before culling | 3,000 m | 780 m | 55 m |
| --- | ---: | ---: | ---: |
| Fort Loofah | 93,986 | 154,178 | 185,336 |
| Skyway approach | 7,368 | 12,144 | 16,128 |
| Tampa riverfront | 40,768 | 58,126 | 63,952 |
| Lake Eola and reeds | 43,800 | 57,036 | 59,460 |

These are local measurements with a 1,280 × 720 viewport and 60° vertical lens. The camera looks toward each group's origin from the south. The figures include every planting batch admitted to that view by the test. The player's visibility, actual camera, terrain streaming and GPU cost require a separate flight review. The projection used to inspect leaf shapes omits the player's lighting, wind, shadows and reflections.

## Western landing

From the center of Lake Eola look west toward the three slips. A projection along the first timber apron showed a gap of turf between it and the path. A short stone threshold now climbs to the walk between two lamps. The gaps in the reeds keep the lake access clear. The [lanterns](../../src/world/lakeside.hpp) have metal frames and glowing panes. Their warm color costs no separate lights. Check the bench slats and sealed timber from the bank and the run of the paving joints on approach.

The Lake Eola model contains the streets, courts, basin, path, seating, lights and landing. It selects 55,540 triangles at 3,000 m, 57,916 at 780 m and 63,592 at 55 m on the same [CPU flight](#repeating-the-measurement). Buildings and trees are measured separately.

## Reading the skyline

The first close projection along the river at Tampa showed dark plinths with no doors. The [entries](../../src/world/arcades.hpp) now follow the grade beneath the measured towers in both districts. Tall glazed bays and pairs of doors sit under projecting rain covers. Each opening replaces part of the stone wall so a second surface cannot shimmer through the pane. Look for warm rooms among the cooler windows at dusk and the brighter horizontal lines of the awnings at noon.

Bank over a flat roof and look for the lip along the perimeter, pressed seams on the access rooms, hooded vents and six pitched blades in the [condensers](../../src/world/roofwork.hpp). Climb away in the same light. The outer rim of each fan becomes simpler, followed by the fine ribs and ledges. The towers retain their footprints, stepped profiles and [curtain wall maps](../../src/world/downtown.cpp). Equipment and shading details remain decorative. Collision uses the existing surveyed masses.

| Buildings, triangles before culling | 3,000 m | 780 m | 55 m |
| --- | ---: | ---: | ---: |
| Tampa skyline and fixtures | 18,960 | 42,424 | 53,892 |
| Orlando skyline and fixtures | 16,070 | 36,460 | 46,556 |

The [same flight](#repeating-the-measurement) drives both groups. Each district shares one set of glazing maps between the entries and upper floors. Four sectors let the stage choose different levels across a district on the same approach.

## The main span

Start at the southwest approach in golden light. Frame the orange-yellow stays against the sky, keep the channel clear of action and approach the center of the 55 m opening. Inspect the shadow under the deck, the lighter shoulder where the web meets the slab and the rhythm of the seams. On the return pass, check the wet stones around the pylon bases, the metal collars at each end of the stays and the change from single to paired boxes toward shore. The [source drawing and photo](tampa-bay.md#reference-photos) are references for the silhouette.

The [three sections of the crossing](../../src/world/deck_finish.hpp) select their own level but retain a full perimeter at the joins. Climb out while looking back at each join. Watch for a thin opening in the deck, and check that the fan of stays reads continuously on a moving camera. The crossing and its fittings together select 112,332 triangles at 3,000 m, 135,746 at 780 m and 151,566 at 55 m on the [CPU flight](#repeating-the-measurement). The distant view at 6,800 m selects 92,018.

In the 960 × 540 Low approach, the yellow stays broke into dotted lines about 485 m before the crossing. For distant side views, [a filtered fan](../../src/world/stay_fan.hpp) follows the same 84 centerlines. It replaces the round jackets with one 1,008-triangle draw. The numbers above include the round jackets. Fly through the transition both ways, then look along the span. Check for an unbroken silhouette at 485 m and a clear view of the shoulder and panel seams at 62 m.

## Training island

The first close projection at the training island showed a blank tail on each tug and upright posts protruding well above the tower handrail. The current [fixtures](../../src/world/structures.cpp) have bumpers, grilles and lamps, and the railing closes at hand height. Use the [apron walk](fort-loofah.md#apron-walk) for the shutters, windows, gables and tapered sleeve. A climb should simplify the railings, fans and window fittings before the citrus stripe recedes.

The facilities alone select 17,630 triangles at 3,000 m, 23,514 at 780 m and 34,760 at 55 m on the [CPU flight](#repeating-the-measurement). An oblique climb past the windsock briefly brings the cloth closer while the hangars recede. The review checks the direction of each draw's level change against its own camera depth so the other buildings cannot hide a reversal.

## Static geometry in Blender

The optional [review tool](../../tools/map/review.cpp) calls the same mesh builders as the player. The [packer](../../tools/map/review.py) preserves positions, normals, UVs, tangent frames, vertex colors, lamp emission and material maps in [glTF 2.0](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html) with [emission strength](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Khronos/KHR_materials_emissive_strength/README.md) for bright lamps.

Use the pinned renderer, the [map Python environment](tampa-bay.md#map-build-and-review) and a local copy of `theaters/florida/florida.tile` from Git LFS. The exporter loads the initial terrain before placing the scenery. From the repository root, run

```sh
cmake --preset cpu
cmake -S tools/map -B art/map/raw/review-build -DCMAKE_BUILD_TYPE=Release
cmake --build art/map/raw/review-build --config Release --parallel 1
python -B tools/map/review.py tampa
```

If using a separate renderer checkout, pass its pinned source folder with `-DRENDERER=...` on the second line. Choose `fort`, `skyway`, `tampa` or `eola` on the last line. Import the resulting `.glb` in Blender at metre scale in an empty scene. Open Material Preview and inspect the imported groups individually before comparing their contact points together.

An earlier M3 Blender 5.3.1 background import of the four files retained 16 mesh groups, 555,158 triangles and all 69 embedded images. Mesh validation, UVs, vertex colors, material slots and unpacked image pixels passed inspection. This checks the handoff. The in-game comparisons above still require moving footage.

The origins are the runway, bridge, downtown and lake reference points. The review includes static district geometry. Streamed land outside those groups, sky, atmospheric perspective, moving water, wakes, steam and live distance changes belong to the player comparison. Leave review files in the ignored `art/map/raw/` directory.
