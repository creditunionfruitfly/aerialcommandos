# Orlando and Lake Eola

The `orlando` theater holds [Swan Song, mission 2](../../data/campaign.json). World Artist review, 29 December 2026. The first pass covers the lake in Free Flight. The wider city and campaign are separate work.

## From the air

At 500 m, look for an irregular dark oval opening toward the east. The north bank is straighter, the southern arc curves past a pocket of shade and a pale path follows the canopy. Leave space between trees to see the water from the low northbound approach. From 3,000 m, keep the dark water legible against the lighter developed ground. The statewide grid by itself misses this small raised lake.

## Measurements

| Feature | Measurement | Source |
| --- | ---: | --- |
| Chart pin | 656,521.7 m east, 506,942.6 m north | [Owner’s projected place](../../data/pois.json), EPSG 3086 |
| Listed area | 28 acres | [Orange County Water Atlas](https://orange.wateratlas.usf.edu/waterbodies/lakes/140183/lake-eola) |
| Mean surface for the game | 26.6 m NAVD88 | Median elevation inside 95 m of the pin, sampled from [USGS 3DEP](https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/1/TIFF/current/n29w082/USGS_1_n29w082.xml), 26.5786 m |
| Visible water | About 454 m east to west and 339 m north to south | Artist’s outline against USDA aerial photography |
| Public loop | 0.9 miles | [City of Orlando park history](https://www.orlando.gov/Parks-the-Environment/Directory/Lake-Eola-Park/Lake-Eola-History) |

The 3DEP surface is a terrain reference for rendering, not an observation of today’s water level. The Water Atlas lists no maximum or mean depth. Use a shallow illustrated bed with no claim to bathymetric accuracy. The outline follows visible water and measures about 27 acres. Canopy, shadow and simplified coves affect the comparison with the listed area.

## Ground, water and plants

| Part | Art direction | Material source |
| --- | --- | --- |
| Lake | Low-ripple inland water with quiet reflections, dark amber-green below the canopy | Original water shader and regional palette |
| Bank and promenade | Narrow damp margin, turf rising toward a pale continuous walk | Original stone and grain |
| Trees | Broadleaf shade, varied crowns, small gaps over the path | Original geometry and foliage cutouts |

## Light and sound

The mission brief calls for dusk. Check the warm bank against the cooler reflected sky, with silhouettes readable on both sides. No date, local hour or cloud cover is fixed for this pass. Free Flight uses the active flight lighting. A soft urban bed, water under a landing and rustling leaves are proposals for Sound. No location recordings are included.

## Reference photos and map data

| Source | What to look for | Terms and date |
| --- | --- | --- |
| [National Agriculture Imagery Program](https://www.usgs.gov/centers/eros/science/usgs-eros-archive-aerial-photography-national-agriculture-imagery-program-naip), [National Map lake window](https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage?bbox=-81.378,28.539,-81.368,28.549&bboxSR=4326&imageSR=4326&format=tiff&size=1200,1200&f=image) | Measured bank, tree line, western landing and shadows | USDA through USGS, U.S. public data. Service response retrieved 29 December 2026, no vertical datum |
| [City of Orlando photo history](https://www.orlando.gov/Parks-the-Environment/Directory/Lake-Eola-Park/Lake-Eola-History) | Lakeside setting and features to omit | City and credited photographers. Reference only |
| [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) | USGS_1_n29w082, 1 arc second | U.S. public data. XML reports NAVD88 and publication 3 November 2022 |

The [lake measurements and design](../../data/world/eola.json) define 72 shore stations in projected metres from the original pin. The game uses the same curve for the bed, edge, walk and planting. The mirror and water material sit at the measured surface, including after a shift of the flight origin. For a fresh check, run `python tools/map/eola.py` with the [artist dependencies](../../tools/map/requirements.txt). The check uses the source checksums and independently resamples the trace and median. Keep aerial files and review images local. No photos enter the game or the repository.

## Exclusions

The city identifies the central fountain as a memorial. Omit it, other memorials, public artworks, real signs, insignia, schools, hospitals, places of worship and cemeteries. Leave real birds, visitors, boats and buildings out of all target selection. Stage no real incident. The campaign blockade uses fictional inflatables only.

## Dolly rail proposal

`rail.eola_cove` would open above the southern arc and rise toward the northeastern cove at a 45° field of view. Keep the canopy and water in frame together.

## Acceptance

- [ ] High and Cinematic captures compared with the aerial view
- [ ] Arrival and bank flyby checked in both players
