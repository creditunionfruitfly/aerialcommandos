# Free Flight coverage

The chart has fifteen selectable places. Fort Loofah, the Sunshine Skyway, downtown Tampa and Lake Eola have modeled landmarks. The eleven remaining places use the statewide terrain. A pin marks a geographic location even where the building, bridge or town has yet to be modeled.

## What the player reaches

The [arrival test](../../tests/world/destinations.cpp) uses the chart order, waits for tile delivery, checks both endpoints and sweeps the level approach. It then casts a vertical ray above the selected point. The numbers below are **game measurements**, rounded to 0.1 m. The first contact may be a roof, bridge, runway, land or water. It is neither a survey nor the height of the tallest landmark. Terrain spacing is the finest resident sample interval at both endpoints. Actual mesh spacing also depends on the eye height.

Free Flight starts at Fort Loofah 320 m above the map datum. The other starts are 2,700 m south of the pin, 780 m above the pin’s terrain or water elevation. These settings come from [Easy flight](../../data/flight/easy.json) and the play configuration. Positions are the [owner’s projected places](../../data/pois.json).

| Chart locality | Grid | First contact | Visible detail or gap |
| --- | ---: | ---: | --- |
| [Fort Loofah](fort-loofah.md) | 40 m | 5.0 m | Original island profile, marked runway, apron, tower, hangars, vegetation and sheltered spring |
| Britton Hill | 200 m | 101.9 m | Rolling terrain only. The relief softens the summit. |
| Miami and Brickell | 200 m | 1.2 m | Coast and developed ground. The skyline remains to be built. |
| [Sunshine Skyway](tampa-bay.md) | 10 m | 60.8 m | Stay fans, pylons, curved low approaches and both fishing piers. The channel below the pin is 16.8 m deep. |
| [Downtown Orlando and Lake Eola](orlando.md) | 10 m | 26.6 m | Aerial color and inland lake elevations around the raised water, measured shore, timber landing, promenade and canopy. The western skyline and road markings follow local references. |
| Green Banana Hole | 200 m | 0.0 m | Open water, as intended from the air. The game floor at the pin is 17.9 m below the surface and does not resolve the deeper rim. |
| Vehicle Assembly Building | 200 m | 2.3 m | Ground and surrounding wetlands only. No building or lettering. |
| Cape Canaveral | 200 m | 2.6 m | Land and water only. No facility models. |
| Patrick | 200 m | 1.0 m | Barrier coast only. No facility models. |
| Mayport | 200 m | 3.3 m | Coast and river mouth only. No facility models. |
| Naval Air Station Jacksonville | 200 m | 4.9 m | Riverbank and land cover only. No facility models. |
| [Downtown Tampa](tampa-bay.md) | 10 m | 4.9 m | Surveyed channel and downtown grid. Quays, covered walk, low bridges and stepped skyline. The pin is at grade in a street gap. |
| Naples Pier | 200 m | 0.4 m | Coast only. A future model needs the construction state in the current brief. |
| Seven Mile Bridge | 200 m | 0.0 m | Sea and island relief. Neither bridge is modeled. |
| Key West | 200 m | 0.5 m | Island outline and developed ground. No individual streets or waterfront buildings. |

## Ground at flight altitude

The state and regional grids use USGS Annual NLCD for the cover family. The [Florida manifest](../../theaters/florida/manifest.json) identifies the source dates, sample spacing and the districts with USDA aerial color. A [projected surface](../../src/world/cover.hpp) adds fine shade, growth and small developed surfaces to the mapped colors. The 2 m material samples describe texture only. Individual roof edges, plants and lanes in the texture have no surveyed locations or collision volumes.

The material uses projected metres throughout. A slow variation in local scale breaks up repeated blocks without moving the survey, coast or airfield. Color, normal and roughness maps are shared across the terrain and both downtown meshes. Developed detail fades to the waterline. The raster shader adds contrast on built land. Ray tracing keeps the underlying color and relief.

Check the [surface test](../../tests/world/cover.cpp) with `ctest --preset cpu -R cover -V`. It compares the surveyed color at a district edge, the phase after a rebase, and contrast on each side of a full texture wrap. In flight, cross the west edge of each downtown district from 850 m and review the Miami shore from 120 m. The 200 m grid smooths coves and roofs remain flat on the unmodeled coast. Keep the ground texture continuous until mapped cover changes. Check the horizon again with distant detail reduced.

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

### Commercial edges

The low outer blocks use the same public point clouds as the [Hillsborough skyline](tampa-bay.md#downtown) and the [Lake Eola approach](orlando.md#downtown-approach). Transform levels 3 to 7 from EPSG 3857 into 3086, measure east and south from the chart pin, then compare with the 10 m 3DEP, Annual NLCD and USDA NAIP samples for that city. The following thresholds are art direction choices for selecting anonymous masses and groups of trees. They give no information about a building’s use or occupants.

* Compare the outer rows of the original commercial grid to the 80th percentile of returns above local grade. Require at least 25 samples between 3 m and 90 m. Where the estimate is below 77 percent of the block’s intended height, step down toward the low tier under 16 m or the middle tier under 23 m. Keep the individual landmark towers intact.
* Seek level groups of returns 4–30 m above grade on a 4 m grid, with at least two returns per cell or one building-class return. Keep cells with variance at most 1.05 m². Check windows between 20 and 44 m wide. Require two thirds of the cells to qualify and a standard deviation below 1.25 m among their mean elevations. For Orange County also require 70 percent building-class support. Hillsborough lacks that class in the sample, so the flatness and land-cover checks carry more weight. Inset the mass by 1 m and subtract median ground level. Keep each footprint dry and clear of roads, large buildings and existing trees.
* Look for foliage in dry green cells with at least three unclassified returns 3–24 m above grade and a standard deviation of at least 1 m. Use groups of neighboring cells with rounded mean heights of 8–15 m. Reassign part of the existing tree budget to these groups. Individual tree shapes remain artistic.

The [Tampa](../../data/world/downtown.json) and [Orlando](../../data/world/lakefront.json) plans store the rounded offsets. Run `ctest --preset cpu -R 'tiles|geo|destinations'` to compare them with the tiles and the collision model. The two cities keep their original roads and high-rise footprints. The west side of the Tampa district and the south side of the Orlando district still have open gaps. Review the abrupt ends of the road strips on low approaches.

## Review priorities

Use the [approach comparisons and Blender workflow](approaches.md) for paired wide and close views.

1. On the Loofah to Skyway route, compare the two wetland margins, shoreline resolution and continuity of the channel against the [Tampa reference views](tampa-bay.md#reference-photos). Review the gateway from both directions. The two [fishing piers](tampa-bay.md#low-approaches) outside the main crossing mark the low approaches. Check where they meet the shore, particularly during a change in terrain detail.
2. At downtown Tampa, check how the towers meet the water from the south. Follow the [covered walk](tampa-bay.md#hillsborough-waterfront) past the round tower. The west shore has trees and paths. The farther blocks and the offshore lots still rely on color and grade.
3. Before calling another pin a finished theater, establish its dossier. Miami needs a measured skyline, and Seven Mile Bridge its characteristic two spans. None of the real facilities or crossings is a target.

Run `pnpm map` and `ctest --preset cpu -R destinations -V` after the CPU build with the Florida tiles fetched. A run that reports an LFS skip provides no terrain evidence. The separate [round-trip test](../../tests/world/route.cpp) checks coverage during movement. Neither CPU test measures presentation timing.
