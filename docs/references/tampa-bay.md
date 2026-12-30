# Tampa Bay

Theater `tampa-bay` • Missions 3 and 4 • World Artist • 29 December 2026

The turquoise Gulf shelf gives way to a dark channel, pale abutments and a fine gold fan of cables.

## From the air

The gateway from the Gulf has bends at each end and a long, fine raised section between them. At 500 m the channel pylons, the twin roadway edges and ochre stays distinguish the Sunshine Skyway. At 3,000 m look for barrier keys separated by pale cuts, broad sand shelves and the urban peninsula. Farther inland, downtown Tampa rises in a cluster southeast of a river bend, beside the built-up edge of the upper bay.

## Measurements

| Item | Dimension | Source |
| --- | --- | --- |
| Theater | 64 km around 27.78° N, 82.56° W | [Design bounds and locations](../../data/pois.json) |
| Sunshine Skyway | 131 m tower height, 366 m main span, 55 m vertical clearance | [Owner's corrected place table](../../data/pois.json), [bridge dimensions](https://en.wikipedia.org/wiki/Sunshine_Skyway_Bridge) |
| Tampa skyline | Highest reference roof 579 ft (176.48 m) | [Owner's place table](../../data/pois.json). Buildings are simplified, original stand-ins. |

## Ground, water and plants

| Surface | Dry and wet | Material source |
| --- | --- | --- |
| Barrier keys and channels | Pale shell sand, low dark scrub, bright turquoise shallows shading to deep blue | Original design from space photograph and classified USGS land cover |
| Bridge | Warm gray concrete spans, cool shadows and yellow stays, highlights tighten on wet portions | Original |
| City | Soft pale stone, bluish glazing, roof mechanical equipment and setback silhouettes | Original |

## Light and weather

Mission 3 uses high midday light. Mission 4 uses golden-hour light from the west. A comparison with the pinned renderer's `placeSky` on 21 June 2026 gives 68.9° elevation at 97.1° bearing over Tampa at 16:00 UTC, and 11.2° at 290.8° over the main span at 23:30 UTC. These are art-direction tests. The [campaign departures](coastal-light.md#campaign-departures) put the sun higher over the channel and closer to the horizon at the main span. Keep a light humid veil toward the coast without losing the cable shapes against the sky.

## Sound

Suggested bed for the Sound Director. Broad open wind above the bay, a low distant boat motor near the water, small waves around shallow flats. No dramatic cue at the bridge.

## Reference photos

| Page | Detail | Author and terms | Use |
| --- | --- | --- | --- |
| [The Bridges of Tampa Bay](https://esrs.jsc.nasa.gov/Collections/EarthObservatory/articles/TheBridgesofTampaBay.htm) | The modern crossing, dredged islands and a network of finer causeways around St. Petersburg | ISS Crew Earth Observations Facility, NASA Johnson Space Center, frame ISS064-E-26355 on 23 January 2021. NASA media guidance, viewed only | Channel contrast, span trajectory, shallow shelf color, beach width and the broad curve of urban streets |
| [National Map NAIP imagery](https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer) | NW–SE deck trajectory over a dark channel, curved low approaches and the offset ends of two fishing piers. Reference extent 82.70° to 82.62° W, 27.598333° to 27.651667° N | USDA through USGS. U.S. public data | Check the alignment and palette of the current crossing |
| [FDOT monitoring summary](https://www.fdot.gov/docs/default-source/structures/structuresresearchcenter/Project-Summaries/2016/FDOT-BDV31-977-43-sum.pdf) | A side view with slender tapered pylons, yellow stays in the deck center and flared concrete piers | Florida Department of Transportation. Viewed only | Check the silhouette, cable color and pier shadows |
| [Downtown from Bayshore](https://commons.wikimedia.org/wiki/File:Skyline_of_Tampa,_Florida_from_Bayshore_Blvd.jpg) | The peaked copper roof between a ribbed glass slab and a terracotta-colored stepped tower | Tampa Gator, March 2006. Public domain, viewed only | Vertical accents, warm stone and the height of the riverfront canopy |
| [River channel at dusk](https://commons.wikimedia.org/wiki/File:Downtown_Tampa_Skyline.jpg) | Slender capped cylinders and volumes with offset rooflines picking up a low warm sun | Mark Szelistowski, December 2013. CC BY-SA 3.0, viewed only | Compare silhouette, wall rhythm and sunset color only |

No reference photograph is redistributed. The theater separately resamples the public NAIP RGB bands into a low-resolution ground tint.

## Crossing geometry

The [bridge model](../../src/world/bridge.cpp) follows a smooth curve through [measured and adjusted offsets](../../data/world/skyway.json). The artist sampled transects every 10 m in the National Map NAIP mosaic and softened the low approaches. Alignment through the central opening remains locked to the owner’s projected point. The road continues onto both causeways. Its earthwork profiles, lane paint and fixtures are original interpretations. No real signs or logos appear.

The [FDOT field report](https://fdotwww.blob.core.windows.net/sitefinity/docs/default-source/content/structures/structuresresearchcenter/final-reports/field-instrumentation-to-study-the-time-dependent-behavior-in-the-sunshine-skyway-bridge.pdf#page=5) provides pier and span spacing, deck width and depth. The [1986 engineering proceedings](https://fib-ch.epfl.ch/pubs/FIP/FIP_NewDehli1986.pdf#page=34) describe the narrower lower box and the intermediate support rhythm. The [cable maintenance paper](https://skywaybridge.com/files/081203.pdf#page=1) distinguishes 21 stays on each side of each pylon. The monitoring summary gives 181 feet of headroom, consistent with the owner’s 55 m at game precision.

For the underside, study the [segment drawing and construction description](https://fdotwww.blob.core.windows.net/sitefinity/docs/default-source/content/structures/structuresresearchcenter/final-reports/field-instrumentation-to-study-the-time-dependent-behavior-in-the-sunshine-skyway-bridge.pdf#page=7) on sheets 6 and 7 of the PDF. The curved transition from deck to web sits inside a wide, thin overhang. The game repeats the cast seam every 3.6576 m, following the drawing's approximate twelve-foot segment. The [FDOT crossing photograph](https://fdotwww.blob.core.windows.net/sitefinity/docs/default-source/maintenance/str/bi/outstanding_bridges_of_florida_2020.pdf#page=4) shows the central plane of stays and describes the oval pier sections. Both sources are for viewing only.

An initial low pass in a [CPU projection](approaches.md#the-main-span) made the underside read as one flat plate. The [new section](../../src/world/box_section.hpp) carries a single flat bottom beneath the main span and opens into twin boxes above the paired rows of low piers. The game uses [design values](../../data/world/skyway.json) for the intervening curves, rain shadows, cast surfaces, light brackets and stays. The collision envelope and quiet zone remain unchanged.

The deck, towers, pier columns and 84 stays share their structure with the CPU sweep test. A 10 km quiet radius covers every station. The open space beneath the center span remains navigable.

### Low approaches

Look west of the roadway. From the north one pale fishing deck runs almost parallel to the low viaduct, then ends in a broad rectangle. Across the channel a longer deck curves west from the south causeway. Both sit below the roadway. Check from 650 m for the unequal curves, then from 110 m for the railings, widening overlooks and the pairs of pilings. The two paths and all their supports stay inside the quiet area. They have no characters, traffic, signage or game markers.

I measured the primary paths on orthophotos from the USDA National Agriculture Imagery Program through the National Map. All five exports are 1,640 pixels square, in longitude and latitude. Reproject to EPSG:3086, sample perpendicular to the main span every 100 m, and follow the continuous bright deck on the Gulf side. The [pier data](../../data/world/skyway.json) preserves the offsets relative to the crossing. Shoreward knots ease toward the game's causeways, and deck level, support spacing and rail details are design choices.

| Reference | Extent west, south, east, north | SHA-256 of GeoTIFF |
| --- | --- | --- |
| North pier | −82.67716, 27.62276, −82.65195, 27.64881 | `24c981f86eea47912c112b3a1a42d65197e13b7d1e868c2ad3df3f1e3b0ee715` |
| South pier | −82.65301, 27.58579, −82.62781, 27.61184 | `a4e0296f5f3460fc898fa4c56448b324bc483535d3c6ae568ce2ca1142cb004f` |
| North causeway | −82.68418, 27.63632, −82.65896, 27.66236 | `0aafa35360cc1ea33ae2b97e8b745fbbef18f9786d42e50cb0b8085952ea5cb7` |
| North outer shore | −82.69073, 27.65441, −82.66551, 27.68045 | `35f5b97e310505bb87f33914b1c3aca1d7d412eb6cc10fc0fe62a0b412154987` |
| South causeway | −82.63314, 27.57227, −82.60794, 27.59831 | `40966953ef44501aeb8afe100631779a552e6f6f0d3fed5a1bc71b9b699f0d91` |

[FDOT's project description](https://www.fdottampabay.com/project/1224/456297-2-52-01-456297-1-52-01-and-412596-1-72-04) distinguishes rehabilitation on the north side from replacement on the south side. This scene reflects the photographed primary paths. It omits secondary strips, construction and proposed additions. The approach geometry cannot establish access conditions on the real piers.

The [causeways](../../src/world/approach.hpp) use measured cross sections for the two low islands and the strips beyond their tidal cuts. In the first views from 110 m the regional tiles left the north pier in open water. At station −2,850 m the regional dry strip was about 89 to 159 m east of the reference axis, while the photographed strip spanned roughly −24 to +70 m. Within these approaches the player lowers the underlying terrain and uses one continuous surveyed outline for the visible shore and flight surface. This local adjustment leaves the main navigation channel and original elevation files unchanged.

The gravel shoulders, short access lanes and planted groups follow the large shapes visible on the north island. The individual trees, abutment profiles and reach of the shore slopes are interpretations. The 10 m ground and coarser regional rings still supply the outer shoals. At distance those shoals, small breakwaters and side islands can blend together or disappear.

## Downtown

From the bay, look north along the channel. A blue-green ridge roof should stand to the right of two narrow slabs and a round tower. From overhead, the river should wrap the western edge of the cluster and the low roofs should step away to the northeast.

The [city plan](../../data/world/downtown.json) is an original interpretation. To set the scale, sample levels 3 through 7 of the [USGS 3DEP Hillsborough 2007 point cloud](https://usgs-lidar-public.s3.amazonaws.com/FL_HillsboroughCo_2007/ept.json) around the owner’s downtown point. [USGS describes this public dataset](https://www.usgs.gov/news/technical-announcement/usgs-3dep-lidar-point-cloud-now-available-amazon-public-dataset). Transform the horizontal centers from EPSG 3857 to 3086, subtract the downtown origin and reverse the north axis. Cluster the high returns in a two-metre plan view, compare the longest edges of the resulting groups, and round the offsets. The prominent street axis is about 22° north of east. These older returns serve as scale references, never as a replacement for ground elevation. A limited class 6 cross-check used [the National Map survey tile 471202 W](https://rockyweb.usgs.gov/vdelivery/Datasets/Staged/Elevation/LPC/Projects/FL_HillsboroughPinellas_B24/FL_HillsboroughPinellas_1_B24/LAZ/USGS_LPC_FL_HillsboroughPinellas_B24_LID2025_471202_W.laz). Its horizontal CRS is EPSG 6443 and the height field uses NAVD88 US survey feet.

The [silhouette and collision sections](../../src/world/skyline.hpp) share the occupied volumes of the buildings, including the pitched roof, cylinder, cut corners and steps. The highest tower takes its height above ground directly from the place table. Smaller commercial blocks are fictional and omit real signage and sensitive sites. The [facades](../../src/world/downtown.cpp) use original generated albedo, normal, occlusion, roughness and metallic maps. Window recesses vary by bay. Roof fans and narrow trim are decorative details that drop out at distance. No lidar point records, real-world marks or reference photos ship as model geometry.

### Hillsborough waterfront

Look south as well as north. Where the bay enters the southern edge of the downtown model, clear water reveals both overlapping surfaces. The [submerged overlap](../../src/world/harbor.hpp) eases from the streamed bay to the local channel depth. The [river](../../data/world/riverfront.json) and [cover](../../data/world/ground.json) settings blend the mineral bed and local silt colors through the same margin. The profile leaves dry banks, the coastline and the flight collision surface unchanged. Check for a straight band across the inlet with `ctest --preset cpu -R geo` and the south approach in Photo mode.

From the downtown arrival at 780 m, look north along the widening channel. A thin road crosses the river before its lower fork. The paired expressway decks run east to west, across the river and between the low south blocks and the taller skyline. For the closer view, descend to 110 m and follow the eastern bank. Look for white curved shade structures against the masonry, continuous low quays and the change of direction at the first high towers.

| Reference | Observation | Rights and use |
| --- | --- | --- |
| [USGS 3DEP, n28w083](https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/13/TIFF/current/n28w083/USGS_13_n28w083.xml) | The river turns southeast, runs past the tall round tower, then opens at a three-way fork. The downtown pin samples 4.9 m above NAVD88. | U.S. public data. Use the one-third arc-second elevation model to preserve the connected tidal channel through the urban area. |
| [National Map NAIP](https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer) | Visible decks at cross streets, a paired roadbed with curving ramps and narrow strips of light paving along the eastern bank | USDA through USGS. U.S. public data. Use for alignment and dry-ground color classes. |
| [The Tampa Riverwalk, slides 8, 14, 16 and 18](https://www.flprite.org/uploads/4/8/0/1/48016965/tampa_riverwalk_-.pdf#page=14) | Low pale railings, brick and paving at the bridge. Repeated overhead arches on the promenade. Split concrete piers beneath parallel decks. | City of Tampa and William G. Carson, M.D. as credited in the presentation. Viewed for proportions, materials and scale only. No photographs, sign designs or artwork included. |
| [City bridge operations](https://www.tampa.gov/mobility/transportation/bridge-operations) | River road crossings form a sequence of low spans. | Reference only. Deck profiles, mechanisms, materials and supports are original interpretations. |

The [riverfront bake](../../tools/map/harbor.py) projects the two public grids into EPSG:3086 and stores 256 by 256 samples on a 10 m lattice. The connected low channel covers 7,805 samples. A dry sample carries a decimetre height, one of sixteen color classes and its approximate distance to the shore. The [input record](../../data/world/riverfront.json) includes the export bounds and digests. Run `python tools/map/harbor.py --rebuild` in the map environment to reproduce [the packed field](../../data/world/tampa.tint). This adds 128 KiB before compression, without another flight-time request.

The elevated geometry includes nine crossings, two with paired decks. The main low spans have small machinery houses. A continuous chain of quay sections runs along each bank with four covered stretches on the east. Street paths, lots and plantings share a clearance test. The original visual interpretation stops at 24 tower forms, anonymous low blocks and planted public space. The [survey tests](../../tests/world/geo.cpp) compare dry and wet samples to the pilot’s ground query, check for a clear opening under every span and sweep the elevated decks, canopies and plantings.

For a repeatable scale check, use the downtown pin as the origin and metres east, up and south. At (45, 122, 683), look towards (−80, 48, 0) across the expressway. Then at (−187, 105, 280), look northwest towards (−420, 12, −65). The first sightline should separate the low deck from the stepped skyline. The second should follow the bend and show the pale curved roofs between the trees. Both are daylight reviews. Check the real render for flicker along the edges, broken road alignment and a change in water color when crossing a tile boundary.

The water classification, above-water edge and bridge clearances are for play. Narrow quays, slipways and the undersides of bridges require interpretation at this resolution. The west and south banks have no modeled campuses or medical buildings. There is no branded signage, artwork, traffic or target on a real structure.

## Map data

Reproject into EPSG 3086. The pipeline records file identities, stations and checksums in the tile manifest. Elevation and depth sources require matching NAVD88 metadata before they can be joined.

| Dataset | Reference | Terms and datum |
| --- | --- | --- |
| [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) | National Map `USGS_13_n28w083` GeoTIFF and XML metadata | U.S. public data. Elevation metadata names North American Vertical Datum of 1988 |
| [NOAA CUDEM](https://www.ncei.noaa.gov/products/coastal-elevation-models) | NOAA NCEI coastal tiles, including `ncei19_n27X75_w082X75_2020v1.tif` | U.S. public data. TIFF ImageDescription names NAVD88 |
| [Annual NLCD](https://www.usgs.gov/centers/eros/science/annual-nlcd-data-access) | Conterminous U.S. land-cover classes | USGS, public domain. No elevations |

### Map build and review

[The tile manifest](../../theaters/florida/manifest.json) records the precise input URLs, requested byte ranges, checksums and exclusions. For the first playable map the 200 m statewide base stays resident. The 40 m coverage follows the training route and [outlying coastal starts](free-flight.md#outlying-coastal-approaches). The 10 m grids join the Skyway and downtown across the Bay. Farther away the next coarser level remains visible. The land classification follows USGS Annual NLCD. NOAA soundings below the mean surface continue under roads on bridge decks. Unmeasured areas use the shallow-water profile in [the streaming settings](../../data/world/stream.json). This is a game landscape and unsuitable for navigation.

Run `pnpm map` to verify files or Git LFS pointer identities. To rebake from the public sources, use Python 3.12 with [the artist dependencies](../../tools/map/requirements.txt) and run `pnpm map --rebuild --chart`. The sources and a review sheet stay under `art/map/raw/`. Adjacent tiles share the exact edge samples including RGB565 color. The CPU tests unpack every available file and compare those samples. File-level SHA-256 and edge hashes live in the manifest.

The stored grids are little-endian signed decimetres. Each file starts with a 32-byte `FLA1` header, followed by length-prefixed independent [zlib streams](https://www.rfc-editor.org/rfc/rfc1950.html) using [DEFLATE](https://www.rfc-editor.org/rfc/rfc1951.html). Strips reset the height predictor at each row. This permits a bounded amount of decompression per frame.

### Western approach from Clearwater

The noon flight first looks southeast toward the barrier islands. Fly parallel to the long pale shore before turning into the Gulf. On the return use the changing outline of open shelf, keys, urban peninsula and protected bay as orientation. The land crossing is quiet. The orange drops belong to fictional barges on open water.

The [regional surveys](../../data/world/stream.json) add three 32 km squares in a strip west of the original corridor and one over the coast north of it. The western strip is entirely wet. All four share the existing 40 m format and the six-region flight cache. Their combined transfer is 879,690 bytes on demand. The skyway and city keep their 10 m surveys.

Under `clearwater-west` the [manifest](../../theaters/florida/manifest.json) records the Annual NLCD 2024 request, two USGS 3DEP inputs and nine NOAA CUDEM overviews with NAVD88 confirmed in their headers. Two independent requests for the new land-cover window on 30 December gave identical checksums. The [CPU flight](../../tests/world/destinations.cpp) follows both the wide and tight offshore turns. It checks flight coverage and a wet surface under both sweeps. Run `pnpm map` to verify the western joins and `ctest --preset cpu -R 'destinations|tiles'` with the payloads present.

### Direct flight up the Bay

The five 16 km grids line up on a common 10 m lattice in EPSG 3086. Each cell below gives the key and the northing and easting of the upper left corner. The empty corner in the northwest uses the coarser regional coverage.

| Northing in metres | 524,400 m east | 540,400 m east |
| ---: | --- | --- |
| 442,400 | Regional | `tampa` |
| 426,400 | `gulfport` | `channel` |
| 410,400 | `skyway` | `lower-bay` |

The previous northern window left a gap of 16.6 km between the lower Bay and Tampa. Its new position is 3 km farther west and 600 m farther south. The southern pair retains the same heights and color samples. Compare the irregular western urban shore with the opposite low wetlands using the [aerial references](#reference-photos) and review the [projected windows](../../data/world/stream.json). The middle and northern windows use four pieces each from USDA NAIP, warped into one survey. Separate buildings, bridges and trees remain limited to the areas described above.

The direct flight passes through `skyway`, `gulfport`, `channel` and `tampa`. [The arrival test](../../tests/world/destinations.cpp) waits for nearby deliveries at each of 4,118 sample positions along this line. [The tile test](../../tests/world/tiles.cpp) compares the actual heights, cover, shore distances and aerial colors along all five shared borders. During a moving approach, inspect the west shore and downtown twice, first while higher detail loads and then with the fine tiles resident.

At the junction of the four southern grids, begin a read for downtown and jump back before the transfer completes. The original eviction choice removed a tile under the aircraft. The [streamer](../../src/world/stream.cpp) now checks the destination again before admission. The same test kept all four meeting grids resident and registered no false arrival.

### Focus on Tampa Bay

`pnpm map --theater tampa-bay` checks the five Bay tiles, their shared 10 m borders, the survey records and the 65,536 riverfront cells. It reads the working tree without downloading source material. A Git LFS pointer verifies the expected identity and size only. The report counts pointers so a reviewer knows whether local terrain was inspected. Plain `pnpm map` includes these checks and the statewide grids, chart, coastal mask, sea tables and Orlando classes.

Run `pnpm map --theater tampa-bay --rebuild` in the Python map environment to reproduce those five tiles and the downtown field from the local cache. The rebuild needs the matching `.source` records and the cached files in `art/map/raw/`. The [manifest](../../theaters/florida/manifest.json) lists the inputs under `grids.skyway`, `grids.lower-bay`, `grids.gulfport`, `grids.channel` and `grids.tampa`. Keep the corresponding `cudem/headers/` files and the river’s `naip/river.tif` from the [downtown survey](../../data/world/riverfront.json) as well. A missing or changed input stops the rebuild without a network request. The pipeline stages the assets, compares every tile record and the city digest to the approved data, then replaces only missing or different files. The manifest, chart and the rest of Florida stay untouched.

Use `node --test tests/world/map.test.mjs` for the isolated command, malformed pointer, coastal border and damaged grid cases. Run `python -B tests/world/map_cache.py` in the map environment to confirm that an absent or damaged input never opens a network session.

### Surface detail

[Annual NLCD classes](../../data/world/map.json) select four surface families. Shell sand and sediment, grass and scrub, wetlands, and built ground have separate tint and texture variation in [the material data](../../data/world/ground.json). The player blends these weights across grid cells and tile margins. Where a fine edge meets a coarse edge the material follows the same straight segment as the geometry. All four finishes share one grain and normal map. Tampa retains the USDA aerial color underneath.

The finest terrain source here uses 10 m samples. At low altitude the ground near the camera can use that full spacing. Spacing doubles with distance and increasing height. A narrow spit viewed a kilometer away can appear stepped or disappear between samples. The island outline, Skyway structure and downtown silhouettes have their own geometry.

### Water review

The [coastal and solar reference checks](coastal-light.md) cover both coasts, inland water, the training morning and two later lighting studies.

The owner’s [coastal direction](../canon.md#addendum-b-florida-coastal-water) sets the [sea palette](../../data/sea/tampa-bay.json). At 780 m, look for a blue channel beneath the Skyway, turquoise shoals and darker strips beside the low islands. The response to depth should still be visible when turning across the sun. Photographed water already contains reflected light, so [submerged ground](../../data/world/ground.json) uses less NAIP tint than dry land. Ground elevation and channel soundings are unchanged.

The [surface shader](../../shaders/sea.slang) uses the same transmission length for light leaving the bottom and light scattered by the water. At medium quality and above it traces a near refracted ray. At longer distances, or when that ray is smaller than a pixel, it uses the visible depth and a locally flat bottom. Offscreen objects and steep ledges can therefore differ from a path-traced view. Three rotated, periodic wind fields vary the highlights. Only the finite-depth waves move floating objects. The [CPU tests](../../tests/world/swell.cpp) check dispersion, displacement, shoreline colors, geographic transitions and wakes separately from the frame-time review.

## Exclusions

- Nothing falls or ejects from or near the Skyway. No accident, joke, distressed craft or damage is staged there. The bridge is permanent scenery.
- Keep real buildings, ships, roadways and landmarks out of targeting and destruction. No unit markings, logos or readable real-world signage.
- Omit schools, hospitals, places of worship, cemeteries and memorials completely.

## Dolly rails proposed for Cinematics

| Name | Route | Lens | Picture |
| --- | --- | --- | --- |
| `rail.skyway_fan` | Parallel to the road outside the stays, above deck level | 42° | Cables crossing the open water background |
| `rail.tampa_bend` | Along the channel, ending toward the skyline | 50° | City scale against broad water |

## Acceptance

- [ ] High and Cinematic frames reviewed beside the references
- [ ] Loofah to Skyway return flight and seam checks passed on the reference machines
