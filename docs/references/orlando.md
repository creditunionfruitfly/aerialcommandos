# Orlando and Lake Eola

The `orlando` theater holds [Swan Song, mission 2](../../data/campaign.json). World Artist review, 29 December 2026. Free Flight covers the lake, its park and a compact commercial skyline. A full city and the campaign mission remain separate work.

## From the air

At 500 m, look for an irregular dark oval opening toward the east. The north bank is straighter, the southern arc curves past a pocket of shade and a pale path follows the canopy. Leave space between trees to see the water from the low northbound approach. From 3,000 m, keep the dark water legible against the lighter developed ground. The tallest roofs group to the west and southwest. The statewide grid by itself misses this small raised lake.

## Measurements

| Feature | Measurement | Source |
| --- | ---: | --- |
| Chart pin | 656,521.7 m east, 506,942.6 m north | [Owner’s projected place](../../data/pois.json), EPSG 3086 |
| Listed area | 28 acres | [Orange County Water Atlas](https://orange.wateratlas.usf.edu/waterbodies/lakes/140183/lake-eola) |
| Mean surface for the game | 26.6 m NAVD88 | Median elevation inside 95 m of the pin, sampled from [USGS 3DEP](https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/1/TIFF/current/n29w082/USGS_1_n29w082.xml), 26.5786 m |
| Visible water | About 454 m east to west and 339 m north to south | Artist’s outline against USDA aerial photography |
| Highest roof above ground | 441 ft, 134.4 m | [Owner’s Orlando entry](../../data/pois.json) |
| Public loop | 0.9 miles | [City of Orlando park history](https://www.orlando.gov/Parks-the-Environment/Directory/Lake-Eola-Park/Lake-Eola-History) |

The 3DEP surface is a historical terrain reference for rendering. The Water Atlas lists no maximum or mean depth. Use a shallow illustrated bed with no claim to bathymetric accuracy. The outline follows visible water and measures about 27 acres. Canopy, shadow and simplified coves affect the comparison with the listed area.

## Ground, water and plants

| Part | Art direction | Material source |
| --- | --- | --- |
| Lake | Low-ripple inland water with quiet reflections, dark amber-green below the canopy | Original water shader and regional palette |
| Bank and promenade | Narrow damp margin, turf rising toward a pale continuous walk | Original stone and grain |
| Trees | Broadleaf shade, varied crowns, small gaps over the path | Original geometry and foliage cutouts |
| Buildings | Dark round glass tower, pale stepped masses, blue glazing and a mix of cornices | Original facades and planted commercial blocks |

## Light and sound

The [lakeside walk](approaches.md#western-landing) uses small warm lamps beside the paving. The mission brief calls for dusk. Check the warm bank against the cooler reflected sky, with silhouettes readable on both sides. The [campaign sky](coastal-light.md#campaign-departures) places the first pass at 20:03 EDT on 21 June, with thin haze along the western skyline. Free Flight uses the active flight lighting. A soft urban bed, water under a landing and rustling leaves are proposals for Sound. No location recordings are included.

## Reference photos and map data

| Source | What to look for | Terms and date |
| --- | --- | --- |
| [National Agriculture Imagery Program](https://www.usgs.gov/centers/eros/science/usgs-eros-archive-aerial-photography-national-agriculture-imagery-program-naip), [National Map lake window](https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage?bbox=-81.378,28.539,-81.368,28.549&bboxSR=4326&imageSR=4326&format=tiff&size=1200,1200&f=image) | Measured bank, tree line, western landing and shadows | USDA through USGS, U.S. public data. Service response retrieved 29 December 2026, no vertical datum |
| [Lake Eola at sunset](https://www.orlando.gov/Parks-the-Environment/Directory/Lake-Eola-Park) | Reflected blue glass, round tower at right, low trees against the walls | City of Orlando site. Reference only |
| [City of Orlando photo history](https://www.orlando.gov/Parks-the-Environment/Directory/Lake-Eola-Park/Lake-Eola-History) | Lakeside setting and features to omit | City and credited photographers. Reference only |
| [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) | USGS_1_n29w082, 1 arc second | U.S. public data. XML reports NAVD88 and publication 3 November 2022 |

The [lake measurements and design](../../data/world/eola.json) define 72 shore stations in projected metres from the original pin. The game uses the same curve for the bed, edge, walk and planting. The mirror and water material sit at the measured surface, including after a shift of the flight origin. For a fresh check, run `python tools/map/eola.py` with the [artist dependencies](../../tools/map/requirements.txt). The check uses the source checksums and independently resamples the trace and median. Keep the original aerial files and review images local. The game uses processed color and elevation samples.

## Downtown approach

The [commercial district](../../data/world/lakefront.json) uses a second USDA public window extending to the divided roads west and south. The classifier averages each 10 m square before assigning one of sixteen tints. It retains 32 KiB of classes in a [local map](../../data/world/orlando.tint). These are baked into the player independently of the streamed survey. The road lines are illustrative ground markings. Interchanges have no raised lanes or traffic.

For the skyline, inspect the [Florida Peninsular survey](https://www.fisheries.noaa.gov/inport/item/64526) and the [USGS Orange County point index](https://usgs-lidar-public.s3.amazonaws.com/FL_Peninsular_FDEM_Orange_2018/ept.json). The 2018 project is U.S. public data. The survey uses NAVD88. The point index gives horizontal Web Mercator coordinates. A local comparison of water returns near 26.7 m and the USGS lake surface at 26.6 m checked vertical scale. Project returns into EPSG 3086 before measuring the footprints.

The study used 26 EPT nodes at levels 3 through 7 and filtered to a window from 1,120 m west to 440 m east and 575 m north to 700 m south of the pin. The selection contained 511,140 returns. Nearby ground medians, upper roof percentiles and oriented extents informed 28 simplified high rises. The tallest takes the owner’s figure. The rest of the blocks are anonymous designs. The [roof and swept-volume checks](../../tests/world/geo.cpp) use the same stepped profiles as the renderer. Only the commercial silhouette visible from flight is modeled. The outer neighborhoods, roads and minor lakes use the terrain survey below.

## Free Flight survey

The [survey grid](../../data/world/stream.json) covers 16 km on a side. Its northwest corner is at 648,500 m east and 515,000 m north in EPSG 3086. The open-world approach starts south of the park on this same grid. No campaign encounter is part of this review.

| Survey | Reference | Treatment |
| --- | --- | --- |
| Height | [USGS 3DEP, one third arc second](https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/13/TIFF/current/n29w082/USGS_13_n29w082.xml) | Published 3 November 2022, NAVD88 metres. Retain lake elevations throughout the inland grid. |
| Aerial color | [USDA NAIP via The National Map](https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage?bbox=-81.460,28.458,-81.286,28.632&bboxSR=4326&imageSR=4326&format=tiff&size=1640,1640&f=image) | Reproject the delivered GeoTIFF into 10 m samples. Keep the dark lake colors above sea level. |
| Cover | [Annual NLCD 2024](https://www.usgs.gov/centers/eros/science/usgs-eros-archive-land-cover-annual-nlcd-conus-and-hawaii-impervious) | Nearest class at each sample. The distance field follows the mapped shore. |

These are U.S. public data. The [map manifest](../../theaters/florida/manifest.json) records the checksums and sources under `grids.lake-eola`. The surrounding lakes use their mapped surface elevations and aerial color. Only Lake Eola has a separately modeled bed and moving, reflective water. The coast does not supply a depth or a sea-level surface for those inland lakes.

[The tile test](../../tests/world/tiles.cpp) checks that this entire inland grid remains above sea level. [The flight test](../../tests/world/destinations.cpp) requests Orlando, jumps to the Bay while the first read is pending, then returns to inspect the park and measured waterline. Compare the oval from high above, the urban approach and the low bank in motion.

### Keeping the streets and plantings on the ground

The wider 10 m window confirms the earlier water level. Its median within 95 m of the pin is 26.6 m over 283 samples. These are ground and surface measurements. The game’s 4.6 m bed depth remains an artistic choice.

The street mesh and planting positions are set at startup. In a comparison against the original 200 m base, admission of the new survey moved the ground by more than 1 m at 12,756 of 55,782 sample positions inside the city mesh. It also moved the ground under 115 of 870 plantings by more than 1 m. The worst difference under a planting was 9.75 m.

A [permanent relief field](../../data/world/orlando.relief) keeps 280 by 280 samples of the same 10 m survey available before takeoff. Each 16-bit word holds a measured height in decimetres and one water flag from Annual NLCD. Street trees avoid mapped lakes. The central park still follows its finer measured outline. The [64 m outer blend](../../data/world/lakefront.json) lies beyond the modeled streets. This adds 156,800 bytes before compression.

The same comparisons now show zero change. The permanent regression checks 70,756 fixed interior positions and 870 planting positions before and after the Orlando arrival. A second check compares all 78,400 heights and water flags against the unpacked flight tile. Run `ctest --preset cpu -R 'destinations|tiles' -V` with the LFS payloads present.

## Southern approach

Fly north from the Kissimmee lakes. The low branch follows the open pools, while the higher eastern branch looks down over marsh. The [review stations](../../data/world/review.json) exercise both paths into the photographed city without depending on any mission triggers.

Eight 32 km regions carry 40 m relief from 640 to 704 km east and 416 to 544 km north in EPSG 3086. The two southern cells share the original USGS Annual NLCD 2024 request. Two independent downloads of the northern block on 30 December agreed byte for byte. The [manifest](../../theaters/florida/manifest.json) records these inputs under `regions-640000` and `kissimmee-north`, including 3DEP checksums and rejected depth sources. All eight tiles together add 4,107,245 bytes on demand. The closest six regions can stay resident. When arriving over an overlapping pair of grids, the first request goes to the 10 m theater.

Outside the photographed city, open water uses the regional mean plane at zero. There are no verified depth soundings on this inland extension. A shallow first wet sample against an elevated bank shrank the visible coves to square corners. The [offline bake](../../tools/map/tiles.py) uses neighboring open-water coverage to deepen only the illustrative bed by up to 2.7 m, within its existing 4.6 m depth. Dry grades, mapped wet cells, cover and signed shore distances stay fixed. Terrain and collision read the same relief.

Across the eight grids, 118,041 horizontal and vertical sample pairs cross a shore. For each pair compare the interpolated zero of signed distance with the interpolated zero of height. The mean absolute gap fell from 16.33 m to 13.89 m at the 40 m spacing. This measures agreement within the game map. Actual shoreline accuracy varies, and distant coarse terrain can still step across narrow inlets.

Run `pnpm map` for the byte and seam checks, `ctest --preset cpu -R 'destinations|tiles'` for the loaded approaches and `python tests/world/map_cache.py` in the artist environment for the bed limits. A fresh statewide bake uses `pnpm map --rebuild`.

### Marsh canopy and open reeds

At 1,160 m, look for alternating pockets of olive canopy and sunlit sedge on the inland side of the water. At 385 m, the first trees should resolve along the dark patches as the jet clears the water. Compare the [Lake Kissimmee assessment photos](https://www.sfwmd.gov/sites/default/files/documents/lass_portfolio_kissokee_kcol.pdf#page=42) and the [Hal Scott floodplain](https://www.sjrwmd.com/streamlines/explore-central-floridas-best-kept-secret-hal-scott-regional-preserve-and-park/). These are visual references only.

[Wetland colors](../../data/world/ground.json) and tree groups share projected ground coordinates. Annual NLCD 90 allows crowns on dry wooded margins. Class 95 leaves reeds open. The low pass reuses the textured trees, sectors and distance fade of the neighborhoods. The 3,000 m check keeps only the painted variation. These decorative trees have no effect on flight or targeting.

The [neighborhood test](../../tests/world/neighborhood.cpp) checks the first fade at boost speed, the mixed shore and the higher marsh approach. A local CPU replay over 48,225 updates retained the same 146,995 vertices, 8.97 MiB pool and 211.25 KiB maximum sector. The 95th percentile of sector update time was 0.133 ms. This excludes tile decoding, player rendering and GPU transfers.

## Exclusions

The city identifies the central fountain as a memorial. Omit it, other memorials, public artworks, real signs, insignia, schools, hospitals, places of worship and cemeteries. Leave real birds, visitors, boats and buildings out of all target selection. Stage no real incident. The campaign blockade uses fictional inflatables only.

## Dolly rail proposal

`rail.eola_cove` would open above the southern arc and rise toward the northeastern cove at a 45° field of view. Keep the canopy and water in frame together.

## Acceptance

- [ ] High and Cinematic captures compared with the aerial view
- [ ] Arrival and bank flyby checked in both players
