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

Repeating the evaluation after subtracting and restoring the local 4,096 m origin produced identical colors. The two western boundary probes in the settings are inland and check the mathematical blend in isolation. An additional offshore check along 29.15° N between 83.15° W and 85.21° W found one reversal of 0.0000022 in the float blend weight. Adjacent deep-color differences on that line stayed below 0.000110.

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

## Player checks

Run `pnpm map` and, after the CPU build, `ctest --preset cpu -R 'geo|swell|route'`. Compare the [approach views](free-flight.md#review-priorities) at matching time and quality. Cross each coastal transition without a cut, watch the horizon during an origin shift and compare the reflected sky with the water surface. Repeat the check in a still traced photo where supported. Record the active rendering technique, output size and frame times alongside captures.
