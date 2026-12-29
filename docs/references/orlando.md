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

The mission brief calls for dusk. Check the warm bank against the cooler reflected sky, with silhouettes readable on both sides. No date, local hour or cloud cover is fixed for this pass. Free Flight uses the active flight lighting. A soft urban bed, water under a landing and rustling leaves are proposals for Sound. No location recordings are included.

## Reference photos and map data

| Source | What to look for | Terms and date |
| --- | --- | --- |
| [National Agriculture Imagery Program](https://www.usgs.gov/centers/eros/science/usgs-eros-archive-aerial-photography-national-agriculture-imagery-program-naip), [National Map lake window](https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage?bbox=-81.378,28.539,-81.368,28.549&bboxSR=4326&imageSR=4326&format=tiff&size=1200,1200&f=image) | Measured bank, tree line, western landing and shadows | USDA through USGS, U.S. public data. Service response retrieved 29 December 2026, no vertical datum |
| [Lake Eola at sunset](https://www.orlando.gov/Parks-the-Environment/Directory/Lake-Eola-Park) | Reflected blue glass, round tower at right, low trees against the walls | City of Orlando site. Reference only |
| [City of Orlando photo history](https://www.orlando.gov/Parks-the-Environment/Directory/Lake-Eola-Park/Lake-Eola-History) | Lakeside setting and features to omit | City and credited photographers. Reference only |
| [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) | USGS_1_n29w082, 1 arc second | U.S. public data. XML reports NAVD88 and publication 3 November 2022 |

The [lake measurements and design](../../data/world/eola.json) define 72 shore stations in projected metres from the original pin. The game uses the same curve for the bed, edge, walk and planting. The mirror and water material sit at the measured surface, including after a shift of the flight origin. For a fresh check, run `python tools/map/eola.py` with the [artist dependencies](../../tools/map/requirements.txt). The check uses the source checksums and independently resamples the trace and median. Keep aerial files and review images local. No photos enter the game or the repository.

## Downtown approach

The [commercial district](../../data/world/lakefront.json) uses a second USDA public window extending to the divided roads west and south. The classifier averages each 10 m square before assigning one of sixteen tints. It retains 32 KiB of classes in a [local map](../../data/world/orlando.tint). These are baked into the player. No new imagery is fetched in flight. The road lines are illustrative ground markings. Interchanges have no raised lanes or traffic.

For the skyline, inspect the [Florida Peninsular survey](https://www.fisheries.noaa.gov/inport/item/64526) and the [USGS Orange County point index](https://usgs-lidar-public.s3.amazonaws.com/FL_Peninsular_FDEM_Orange_2018/ept.json). The 2018 project is U.S. public data. The survey uses NAVD88. The point index gives horizontal Web Mercator coordinates. A local comparison of water returns near 26.7 m and the USGS lake surface at 26.6 m checked vertical scale. Project returns into EPSG 3086 before measuring the footprints.

The study used 26 EPT nodes at levels 3 through 7 and filtered to a window from 1,120 m west to 440 m east and 575 m north to 700 m south of the pin. The selection contained 511,140 returns. Nearby ground medians, upper roof percentiles and oriented extents informed 28 simplified high rises. The tallest takes the owner’s figure. The rest of the blocks are anonymous designs. The [roof and swept-volume checks](../../tests/world/geo.cpp) use the same stepped profiles as the renderer. Only the commercial silhouette visible from flight is modeled. The outer neighborhoods, roads and minor lakes are represented by ground tint.

## Exclusions

The city identifies the central fountain as a memorial. Omit it, other memorials, public artworks, real signs, insignia, schools, hospitals, places of worship and cemeteries. Leave real birds, visitors, boats and buildings out of all target selection. Stage no real incident. The campaign blockade uses fictional inflatables only.

## Dolly rail proposal

`rail.eola_cove` would open above the southern arc and rise toward the northeastern cove at a 45° field of view. Keep the canopy and water in frame together.

## Acceptance

- [ ] High and Cinematic captures compared with the aerial view
- [ ] Arrival and bank flyby checked in both players
