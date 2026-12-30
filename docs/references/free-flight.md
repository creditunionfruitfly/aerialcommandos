# Free Flight coverage

The chart has fifteen selectable places. Fort Loofah, the Sunshine Skyway, downtown Tampa and Lake Eola have modeled landmarks. Nine coastal starts add regional surveys to the statewide terrain. Britton Hill and Green Banana Hole use the permanent base. A pin marks a geographic location even where the building, bridge or town has yet to be modeled.

## What the player reaches

The [arrival test](../../tests/world/destinations.cpp) uses the chart order, waits for tile delivery, checks both endpoints and sweeps the level approach. It then casts a vertical ray above the selected point. The numbers below are **game measurements**, rounded to 0.1 m. The first contact may be a roof, bridge, runway, land or water. It is neither a survey nor the height of the tallest landmark. Terrain spacing is the finest resident sample interval at both endpoints. Actual mesh spacing also depends on the eye height.

Free Flight starts at Fort Loofah 320 m above the map datum. The other starts are 2,700 m south of the pin, 780 m above the pin’s terrain or water elevation. These settings come from [Easy flight](../../data/flight/easy.json) and the play configuration. Positions are the [owner’s projected places](../../data/pois.json).

| Chart locality | Grid | First contact | Visible detail or gap |
| --- | ---: | ---: | --- |
| [Fort Loofah](fort-loofah.md) | 40 m | 5.0 m | Original island profile, marked runway, apron, tower, hangars, vegetation and sheltered spring |
| Britton Hill | 200 m | 101.9 m | Rolling terrain only. The relief softens the summit. |
| Miami and Brickell | 40 m | 0.6 m | Coast and developed ground. The skyline remains to be built. |
| [Sunshine Skyway](tampa-bay.md) | 10 m | 60.8 m | Stay fans, pylons, curved low approaches and both fishing piers. The channel below the pin is 16.8 m deep. |
| [Downtown Orlando and Lake Eola](orlando.md) | 10 m | 26.6 m | Aerial color and inland lake elevations around the raised water, measured shore, timber landing, promenade and canopy. The western skyline and road markings follow local references. |
| Green Banana Hole | 200 m | 0.0 m | Open water, as intended from the air. The game floor at the pin is 17.9 m below the surface and does not resolve the deeper rim. |
| Vehicle Assembly Building | 40 m | 2.7 m | Ground and surrounding wetlands only. No building or lettering. |
| Cape Canaveral | 40 m | 2.5 m | Land and water only. No facility models. |
| Patrick | 40 m | 1.0 m | Barrier coast only. No facility models. |
| Mayport | 40 m | 3.6 m | Coast and river mouth only. No facility models. |
| Naval Air Station Jacksonville | 40 m | 4.8 m | Riverbank and land cover only. No facility models. |
| [Downtown Tampa](tampa-bay.md) | 10 m | 4.9 m | Surveyed channel and downtown grid. Quays, covered walk, low bridges and stepped skyline. The pin is at grade in a street gap. |
| Naples Pier | 40 m | 1.6 m | Coast only. A future model needs the construction state in the current brief. |
| Seven Mile Bridge | 40 m | 0.0 m | Sea and island relief. Neither bridge is modeled. |
| Key West | 40 m | 0.0 m | Island outline and developed ground. The pin is at the waterline in this approximation. No surveyed streets or waterfront buildings. |

## Outlying coastal approaches

Eight [32 km regions](../../data/world/stream.json) use the same 40 m spacing, 1.2 km blend, loading rules and memory pool as the Fort to Skyway route. The Kennedy and Cape Canaveral approaches share a region. The two Jacksonville grids share their east and west edge. The Cape and Patrick grids share their north and south edge. The [bake](../../tools/map/tiles.py) takes the common height, cover and shore-distance samples once from the north or west grid. The four other regions are isolated and feather into the permanent base.

[Annual NLCD 2024](https://www.usgs.gov/centers/eros/science/annual-nlcd-data-access) supplies land and water classes. [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) supplies one arcsecond elevations with NAVD88 metadata. The Naples and Keys regions include [NOAA CUDEM](https://www.ncei.noaa.gov/products/coastal-elevation-models) samples with a verified vertical datum. Miami, Jacksonville and the Space Coast retain the [illustrative floor profile](tampa-bay.md#map-build-and-review) where the available files lack that datum. The [source ledger](../../theaters/florida/manifest.json) records the input URLs, hashes and excluded files. These are game surfaces. Tides, piers, causeways and canals narrower than a sample can differ from a current chart.

The extra regions total 2,778,001 bytes. The browser stages them as separate files. Only the original 5,816,707-byte base grid joins the startup data. The [launch test](../../tests/world/map.test.mjs) checks every new region against Fort Loofah’s streaming radius. Run `pnpm map` and `ctest --preset cpu -R 'tiles|route|destinations' -V` to check 40 payloads, 45 complete shared borders, the initial resident set and the approaches.

### Shoreline comparison

For a repeatable comparison, request a separate Annual NLCD window around each listed pin via [the map reader](../../tools/map/tiles.py). Round both projected coordinates to the nearest metre, center a 241 × 241 grid at 30 m spacing with no guard and call `cover_grid`. Its WCS request extends 3,615 m each way from the rounded point. The covered distance between first and last sample centers is 7,200 m. The table gives the percentage of mismatched samples. Compare the [water classes](../../data/world/map.json) to negative bilinear height on each game grid at the same positions. The shoreline subset contains samples at most 60 m from the nearest opposite class in the reference window. This checks sampling of one land-cover dataset at different resolutions. The reference shares the source of the game cover, so this measures agreement with that source. It cannot establish absolute geographic accuracy.

| Window | All samples, 200 m | All samples, 40 m | Near shore, 200 m | Near shore, 40 m |
| --- | ---: | ---: | ---: | ---: |
| Miami and Brickell | 8.8% | 3.4% | 41.7% | 26.8% |
| Key West | 5.8% | 2.6% | 41.8% | 24.6% |
| Seven Mile Bridge | 1.4% | 0.6% | 28.4% | 19.0% |
| Naples Pier | 5.8% | 2.1% | 38.7% | 20.1% |
| Naval Air Station Jacksonville | 5.5% | 2.6% | 42.2% | 31.5% |
| Mayport | 8.6% | 3.6% | 41.6% | 28.3% |
| Vehicle Assembly Building | 10.4% | 3.3% | 39.5% | 22.5% |
| Cape Canaveral | 4.2% | 1.5% | 42.1% | 24.7% |
| Patrick | 5.1% | 1.6% | 42.2% | 23.2% |

Across 522,729 comparisons, mismatches fell from 32,374 to 12,369. Of the 45,838 near shore, 18,558 differed on the base and 11,392 differed at 40 m. The largest remaining near-shore fraction is on the Jacksonville riverbank. Check the small channels from a low approach before expanding detail there.

### Sand at the Naples waterfront

The initial region raised a broken strip of sand off the beach. Both elevation grids placed it underwater. At 40 m spacing that left a false inlet between the strip and the coast. On the outlying regions the [map bake](../../tools/map/tiles.py) now keeps an Annual NLCD sand sample underwater only when the 3DEP elevation and the NOAA sounding both lie below −0.55 m NAVD88, the minimum modeled depth. Both observations must be present. The [offline regression](../../tests/world/map_cache.py) covers missing observations, an exposed bank, the exact cutoff, marsh and bridge samples. Run `python -B tests/world/map_cache.py` with the map dependencies installed.

For a profile check, take the 140 east–west rows closest to offsets of 3,000 m north to 2,560 m south of Naples Pier, every 40 m. Within 1,800 m east or west, count rows whose westernmost dry run of at most eight samples is separated from a second dry run of more than eight. The count fell from 43 to zero. Comparing the three regions with soundings to the first regional bake, 308 sand samples at Naples and two at Key West became wet. All 2,535 positive-grade sand samples and the depths under 1,873 bridge-class samples were preserved. No previously open water became dry. The shoreline-distance update shifted 141 existing wet samples by one decimetre. The Middle Keys payload and all region borders stayed byte-identical.

A CPU comparison sampled both axes for 80 m on each side of those 310 edits, at 1 m intervals. The floor query and the geometry sampler agreed at all 99,820 positions. Surface contact in local float coordinates agreed within 0.5 mm. At each edited grid point the floating-body sampler ran for 600 ticks at 60 Hz. All 186,000 results matched the prior bake exactly. This tests mean contact and water motion at the edited sites. It does not establish navigable depth.

## Ground at flight altitude

The state and regional grids use USGS Annual NLCD for the cover family. The [Florida manifest](../../theaters/florida/manifest.json) identifies the source dates, sample spacing and the districts with USDA aerial color. A [projected surface](../../src/world/cover.hpp) adds fine shade, growth and small developed surfaces to the mapped colors. Individual roof edges, plants and lanes in the 2 m material are fictional. Nearby developed ground now raises some of those marks into [low residential scenery](#residential-approaches).

The material uses projected metres throughout. A slow variation in local scale breaks up repeated blocks without moving the survey, coast or airfield. Color, normal and roughness maps are shared across the terrain and both downtown meshes. Developed detail fades between the waterline and the lowest whole dry grade. The raster shader lights the slopes of the filtered parcel map on built land. Ray tracing keeps the underlying color and relief.

Check the [surface test](../../tests/world/cover.cpp) with `ctest --preset cpu -R cover -V`. It compares the surveyed color at a district edge, the phase after a rebase, and contrast on each side of a full texture wrap. In flight, cross the west edge of each downtown district from 850 m and review the Miami shore from 120 m. The 40 m regions still simplify small coves. The lowest dry grades near the water retain only the painted roofs. The 200 m grid takes over away from the surveyed starts. Keep the ground texture continuous until mapped cover changes. Check the horizon again with distant detail reduced.

### Low coastal ground

The old fade used the underwater relief interval of 2.4 m on both sides of the waterline. That muted the developed texture across dry, low-lying blocks. The [surface settings](../../data/world/ground.json) now fade parcel contrast from zero at the waterline to full strength at 0.4 m, the minimum dry height of 0.35 m rounded to a decimetre. The existing underwater fade, foam, sea color, flight queries and surface geometry are unchanged by this material adjustment.

In the [shoreline comparison](#shoreline-comparison) there were 108,781 positions with positive regional height and a developed reference class of 22, 23 or 24. Mean parcel weight rose from 0.682 to 0.898 at those positions. Repeat by multiplying the bilinear developed weight by a smoothstep from 0 to the chosen dry height. Mixed cover can still reduce parcel weight even where the sample stays dry.

### Developed ground at 2 m

The [material settings](../../data/world/ground.json) use the [Tampa](tampa-bay.md#downtown) and [Orlando](orlando.md#downtown-approach) National Map aerial exports already in the map workflow. The images guide the balance of crown shade, pale paving, dark roofs and lighter commercial areas. The design represents the appearance of a neighborhood. The mapped streets and building positions inside each district still come from its own survey.

To repeat the contrast check, use the 1,640 by 1,640 USDA NAIP exports [over Tampa](https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage?bbox=-82.4745,27.9303,-82.4450,27.9598&bboxSR=4326&imageSR=4326&format=tiff&size=1640,1640&f=image) and [over Orlando](https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage?bbox=-81.391,28.53,-81.36,28.557&bboxSR=4326&imageSR=4326&format=tiff&size=1640,1640&f=image). Read a 384 m square from each northwest corner below. Coordinates are metres east and south of the chart pin in EPSG 3086. Average the three color bands separately into 2 m cells. Estimate brightness with weights 0.2126, 0.7152 and 0.0722 for red, green and blue. At each spacing average square groups of these cells before dividing the population standard deviation by the mean.

| Pin | Residential sample corners | Commercial sample corners |
| --- | --- | --- |
| Orlando, Lake Eola | (180, −800), (450, −340) | (−720, −370), (−630, 0) |
| Tampa | (−1350, −830), (−1340, 1100) | (−80, −760), (0, −290) |

| Brightness variation | 2 m | 16 m | 32 m |
| --- | ---: | ---: | ---: |
| Four residential samples | 29–37% | 18–23% | 13–17% |
| Four commercial samples | 28–42% | 21–34% | 17–28% |
| Developed material on a neutral surface | 31% | 18% | 12% |

The [CPU test](../../tests/world/cover.cpp) uses the square root of the green-channel light factor as a brightness estimate. The measurements exclude direct sunlight, cloud shadows and color already carried by the terrain. The projected texture keeps one 1,024 by 1,024 RGBA image with the same normal and roughness maps. The raster material reads natural grain from green and adds chroma and shadow on developed land. The tracing fallback sees subtle tint through the standard RGB path. In the player, look for repeated bright commercial strips on the Miami approach and compare the same ground at the western edge of each district.

### Projected texture repeats

Use all 14 [point coordinates](../../data/pois.json) as centers of 384 by 384 samples spaced 16 m apart. A uniform developed material across each 6.144 km square makes visual repeats easier to spot. This deliberately ignores water and land classes for the test. The actual cover weights and measured elevations stay in place.

Box-average the signed alpha channel over each 8 by 8 texel group before sampling it bilinearly at the [warped UV](../../src/world/cover.hpp). Subtract the square’s mean. At each integer displacement, divide the sum of overlapping pair products by the overlap count and the square’s variance. Search within 24 samples of the nominal axial and diagonal repeat radii of 128 and 181 samples respectively. Record each site’s highest correlation. Lower values indicate less repeated detail.

| Warp and drift in metres | Median of 14 peaks | Highest peak |
| --- | ---: | ---: |
| 124 and 665 | 0.287 | 0.333 |
| 190 and 1,170 | 0.199 | 0.239 |
| 228 and 1,227 | 0.183 | 0.232 |
| 262 and 1,450 | 0.155 | 0.198 |
| 305 and 1,745 | 0.149 | 0.223 |
| 349 and 1,906 | 0.185 | 0.286 |

The 262 m warp with 1,450 m drift gave the smallest worst-case peak with identical texels. On the same 16 m grid, the maximum local stretch fell from 28% to 26%. The portable test samples the two exact repeat vectors and their diagonals for both natural and developed cover. It pools the chart anchors and uses nearest samples to keep the test inexpensive.

### Residential approaches

The first northeast approach to Lake Eola showed a flat surface stretching right to the towers. A [bounded mesh pool](../../src/world/parcel_pool.hpp) now follows the same warped projection as the material, with hip roofs, equipment on broad flat roofs and one dominant tree per suitable lot. A [shared map](../../src/world/parcel_material.hpp) carries the clay, shingles, siding, windows, vents, bark and leaves. Organic ground keeps its existing cover. The original paint remains underneath at every height.

The [placement pass](../../src/world/neighborhood.hpp) samples the live cover and grade. It keeps the residential layer clear of the surveyed tower footprints, road beds, park, quiet zone and river banks. The same checks apply to a new chart position and to a finer stream arriving there. These are decorative details, like roof vents and street trees. The surveyed collision shapes and flight code stay independent. The [design limits](../../data/world/neighborhood.json) keep these props lower than the Easy clearance less the flight radius, relative to each base.

The 2,048 m repeat is divided into 64 sectors. Each can move independently at a wrap. The player refreshes at most one per frame, with terrain changes and new sectors ahead of distance changes. Once the nearest sectors are current, roofs taper toward their painted footprints and the crowns recede over a staggered band. The highest flights use just the material. The [CPU test](../../tests/world/neighborhood.cpp) checks the unchanged paint, inverts each parcel address, flies through a repeat at boost speed, verifies dry foundations and checks that a stationary view stops issuing changes.

### Commercial edges

The low outer blocks use the same public point clouds as the [Hillsborough skyline](tampa-bay.md#downtown) and the [Lake Eola approach](orlando.md#downtown-approach). Transform levels 3 to 7 from EPSG 3857 into 3086, measure east and south from the chart pin, then compare with the 10 m 3DEP, Annual NLCD and USDA NAIP samples for that city. The following thresholds are art direction choices for selecting anonymous masses and groups of trees. They give no information about a building’s use or occupants.

* Compare the outer rows of the original commercial grid to the 80th percentile of returns above local grade. Require at least 25 samples between 3 m and 90 m. Where the estimate is below 77 percent of the block’s intended height, step down toward the low tier under 16 m or the middle tier under 23 m. Keep the individual landmark towers intact.
* Seek level groups of returns 4–30 m above grade on a 4 m grid, with at least two returns per cell or one building-class return. Keep cells with variance at most 1.05 m². Check windows between 20 and 44 m wide. Require two thirds of the cells to qualify and a standard deviation below 1.25 m among their mean elevations. For Orange County also require 70 percent building-class support. Hillsborough lacks that class in the sample, so the flatness and land-cover checks carry more weight. Inset the mass by 1 m and subtract median ground level. Keep each footprint dry and clear of roads, large buildings and existing trees.
* Look for foliage in dry green cells with at least three unclassified returns 3–24 m above grade and a standard deviation of at least 1 m. Use groups of neighboring cells with rounded mean heights of 8–15 m. Reassign part of the existing tree budget to these groups. Individual tree shapes remain artistic.

The [Tampa](../../data/world/downtown.json) and [Orlando](../../data/world/lakefront.json) plans store the rounded offsets. Run `ctest --preset cpu -R 'tiles|geo|destinations'` to compare them with the tiles and the collision model. The two cities keep their original roads and high-rise footprints. The west side of the Tampa district and the south side of the Orlando district still have open gaps. Review the abrupt ends of the road strips on low approaches.

## Review priorities

Use the [approach comparisons and Blender workflow](approaches.md) for paired wide and close views.

1. On the Loofah to Skyway route, compare the two wetland margins, shoreline resolution and continuity of the channel against the [Tampa reference views](tampa-bay.md#reference-photos). Review the gateway from both directions. The two [fishing piers](tampa-bay.md#low-approaches) outside the main crossing mark the low approaches. Check where they meet the shore, particularly during a change in terrain detail.
2. At downtown Tampa, check how the towers meet the water from the south. Follow the [covered walk](tampa-bay.md#hillsborough-waterfront) past the round tower. The west shore has trees and paths. Inspect the flat shop roofs as the outer blocks transition to painted color and grade.
3. Before calling another pin a finished theater, establish its dossier. Miami needs a measured skyline, and Seven Mile Bridge its characteristic two spans. None of the real facilities or crossings is a target.

Run `pnpm map` and `ctest --preset cpu -R destinations -V` after the CPU build with the Florida tiles fetched. A run that reports an LFS skip provides no terrain evidence. The separate [round-trip test](../../tests/world/route.cpp) checks coverage during movement. Neither CPU test measures presentation timing.
