# Coastal color and sunlight

World review, 29 December 2026. The [owner’s palette](../canon.md#addendum-b-florida-coastal-water) determines the art direction. The observations below come from the CPU water function, the projected map and the pinned renderer’s sky calculation. They can be checked without a graphics device. Final appearance and frame time require the live players.

## Water

The [coastal mask](../../tools/map/coast.py) starts from the exterior connected water in the USGS Annual NLCD grid. A smooth estuary margin keeps the sea separate from inland water. The [projected samples](../../data/sea/coast.sources.json) and [color settings](../../data/sea/geography.json) drive [the CPU model](../../src/world/sea.cpp), [the raster palette](../../shaders/palette.slang) and [the tracing callback](../../shaders/path-medium.slang). These colors are linear RGB inputs to shading. Lighting, depth and the sky change their appearance.

| Location | Deep color | Reflection multiplier |
| --- | --- | --- |
| Skyway, Keys, Gulf south of the Bend, southeast and central Atlantic | 0.009, 0.244, 0.325 | 0.837, 0.977, 1.000 |
| Jacksonville and the Panhandle | 0.113, 0.064, 0.029 | 1.000, 0.912, 0.748 |
| Open lake around Fort Loofah and the water at Eola | 0.019, 0.083, 0.060 | 0.937, 1.000, 0.897 |
| Fort’s sheltered spring | 0.012, 0.217, 0.180 | 0.882, 1.000, 0.978 |

For each leg, linearly interpolate the named latitude and longitude pairs in 2,000 equal steps, including both endpoints. Project each sample into [EPSG:3086](https://epsg.io/3086), subtract the Fort origin, reverse northing for the scene and evaluate `world::sea::palette`. The table records Euclidean differences between adjacent linear color triples, with all maxima rounded up. Both routes stayed entirely in the exterior water mask and progressed from zero to full brown tint without a reversal.

| Coast and named points in the settings | Samples | Largest spacing | Largest deep-color change | Largest reflection change |
| --- | ---: | ---: | ---: | ---: |
| Atlantic, `midEast` to `jacksonville` | 2,001 | 116.1 m | 0.000350 | 0.000297 |
| Gulf, `midWest` to `bend` to `panhandle` | 4,002 | 114.9 m | 0.000305 | 0.000259 |

The [water tests](../../tests/world/swell.cpp) split origin and local coordinates before projecting in double precision. They compare the results at 16 points with the float path used for water color. The two western boundary probes in the settings are inland and check the mathematical blend in isolation. An additional offshore check along 29.15° N between 83.15° W and 85.21° W found one reversal of 0.0000022 in the float blend weight. Adjacent deep-color differences on that line stayed below 0.000110.

## Moving water

[Wave settings](../../data/sea/style.json) describe an authored clear morning. Eleven aligned carriers use different lake and Gulf depths. Three fronts move across absolute map coordinates and change the spacing, direction and strength of the crests over time. Only the short carriers wrap at 4,096 m. The smaller wind ripples change the reflection normal. They add no force to the boats.

The [generator](../../tools/sea/spectrum.mjs) checks both projected axes of every carrier before emitting tables. For amplitudes A and independent fronts with strengths m, s and c, the predicted mean square vertical displacement is (m² + s²/2 + c²/4) × ΣA²/2. The CPU check samples four lattice cells on a 97 by 97 grid at four times. The 10 percent tolerance accounts for interference and sample spacing.

| Sea state | Nominal RMS | Sampled RMS |
| --- | ---: | ---: |
| Fort Loofah | 0.06266 m | 0.06277 m |
| Skyway | 0.19131 m | 0.19281 m |

The [frame parameters](../../src/world/sea-frame.hpp) keep the foam and mesh aligned on the same 24 m grid. A half-offset preserves the continuous focus for displacement falloff without changing the 4,096 m phases. At full height fade the material receives the exact center. This also preserves the elevated lake pin.

On 29 December 2026 a split-phase check over 1,536 point and time pairs measured a maximum displacement error of 1.27 mm, rounded up. The 4,200 signed grid and altitude cases bounded additional error from the packed focus at 0.86 mm. A separate CPU evaluation of the [shared Slang functions](../../shaders/sea-field.slang) and [path callback](../../shaders/path-medium.slang) used 48,000 cases with empty wake samples. The two shader paths agreed on displacement and normal. Their largest displacement difference from the C++ model with the same distance and height falloff was 0.54 mm. All 6,000 paused repeats matched bit for bit. These checks cover arithmetic only. Verify wake texture sampling, coverage, glints and timing in the players.

## Sun

The [geographic helper](../../src/world/geo.cpp) evaluates the same fitted inverse projection as the water model at double precision. Latitude increases north. Longitude increases east and is negative throughout Florida. The maximum fit errors on the 97 by 97 verification grid were 0.0000025° latitude and 0.0000021° longitude. The [geography tests](../../tests/world/geo.cpp) compare the eleven theater centers and fourteen points against the owner’s coordinates.

These lighting references use 21 June 2026, the [training date](../../data/loofah.json). Use `placeSky` with the signed coordinates and UTC. Elevation is the angle above the horizon. Bearing is clockwise from scene north (−Z), computed as `atan2(sun.x, -sun.z)`. The two columns on the right give an independent check using the [NOAA general solar position equations](https://gml.noaa.gov/grad/solcalc/solareqns.PDF).

| Place | UTC | Engine elevation | Engine bearing | NOAA elevation | NOAA bearing |
| --- | --- | ---: | ---: | ---: | ---: |
| Fort Loofah | 13:30 | 37.21° | 79.96° | 37.30° | 79.98° |
| Skyway | 13:30 | 35.70° | 79.81° | 35.80° | 79.84° |
| Downtown Tampa | 13:30 | 35.93° | 80.12° | 36.02° | 80.14° |
| Lake Eola | 13:30 | 36.97° | 80.95° | 37.06° | 80.97° |
| Britton Hill | 13:30 | 33.16° | 80.68° | 33.25° | 80.71° |
| Downtown Tampa | 16:00 | 68.90° | 97.13° | 69.00° | 97.18° |
| Skyway | 23:30 | 11.24° | 290.75° | 11.06° | 290.82° |

Across all 25 locations at those three times the largest differences were 0.201° in elevation and 0.087° in bearing. The renderer includes an atmospheric lift. The independent calculation uses the approximate geometric solar center. Grid north is treated as true north in this comparison. The map’s [meridian convergence](https://pyproj4.github.io/pyproj/stable/api/proj.html#pyproj.Proj.get_factors) is 1.49° at Fort Loofah and 0.62° at the Skyway. The afternoon and evening rows are lighting studies for the [Tampa dossier](tampa-bay.md#light-and-weather).

## Campaign departures

In the Florida afternoon a broken line of silver cloud tops gives way to a thin warm horizon, and a bank toward the west brings out moving patches of light on the water.

The two descent references come from the owner's Git repository at `d01f85b`. In the [skydive](https://github.com/creditunionfruitfly/holdmyhand/blob/d01f85b660bb4d61c9d4a74349b7f2d14ada3545/docs/references/sky.md), watch the contrast between open blue gaps and the nearer backlit edges. In the [station drop](https://github.com/creditunionfruitfly/holdmyhand/blob/d01f85b660bb4d61c9d4a74349b7f2d14ada3545/docs/references/station.md), follow the narrow strip of light at the horizon as the descent gathers speed. Those are the cues to compare in flight. The cloud field, timing and lighting here are original.

Use the same 21 June 2026 local date as the training sky. These are design times. Elevation and bearing below are from the pinned renderer at the flight pin and the start of the sortie. A plane arriving from another direction sees the sun from its own position. Orlando passes UTC midnight.

| Departure | Local EDT | UTC | Elevation | Bearing | What to watch |
| --- | --- | --- | ---: | ---: | --- |
| [Wet Feet](../../data/skies/wet-feet.json) | 09:30 | 13:30 | 37.21° | 79.96° | Bright runway, clear horizon and lit cloud puffs |
| [Swan Song](../../data/skies/swan-song.json) | 20:03 | 00:03 next day | 3.95° | 294.71° | Cool reflections below a thin warm strip behind the towers |
| [High Tide](../../data/skies/high-tide.json) | 13:30 | 17:30 | 85.47° | 175.03° | Compact shadows on the channel and broken cloud edges over the city |
| [Thread the Needle](../../data/skies/thread-the-needle.json) | 19:51 | 23:51 | 6.96° | 292.91° | Warm side light on the stays and legible clearance under the span |
| [Going Bananas](../../data/skies/going-bananas.json) | 16:06 | 20:06 | 55.62° | 272.91° | Tall cloud groups above a salt haze and spray against darker troughs |

The [flight sky](../../src/render/morning.hpp) thins the mist with height. From above the base, look for the clouds separating in depth. On descent the nearest torn edges should gain speed against the slower cirrus, then the low haze should soften distant shore detail without veiling the aircraft. Pause and orbit to check that the wind has stopped. Repeat a climbing turn through an origin shift. Watch the reflected cloud as well as the one in the sky.

At the lowest sky tier, hold the Wet Feet low clouds across cuts. This avoids a second low-cloud field during the weather transition. The time, sun, mist, high clouds, edge light and exposure still follow the mission. The other tiers also change cloud shape, base and wind. Compare both the manual and automatic meters at dusk near the end of the sortie. The [CPU check](../../tests/world/daylight.cpp) covers the mission order and stationary sky at an origin shift.

## Player checks

Run `pnpm map` and, after the CPU build, `ctest --preset cpu -R 'geo|swell|route'`. Compare the [approach views](free-flight.md#review-priorities) at matching time and quality. Cross each coastal transition without a cut, watch the horizon during an origin shift and compare the reflected sky with the water surface. Repeat the check in a still traced photo where supported. Record the active rendering technique, output size and frame times alongside captures.

Use `node tools/qa/chart.mjs --coasts --glints` after a pinned web package. The [low pass](../../tools/qa/sea.mjs) starts northbound over Green Banana Hole, pulls out of a dive and banks right across the morning sun. The [test route](../../data/measurement.json) specifies the height and timing for the pullout. In `builds/qa/chart/glints/`, check the headings against the recorded bank and height in `flight.json`. Look for small broken glints riding the broad swells, with no grid following the camera. The captures check the changing view. The six separate straight flight samples for frame timing run without image copies.
