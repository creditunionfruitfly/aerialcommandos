# Tampa Bay

Theater `tampa-bay` • Missions 3 and 4 • World Artist • 29 December 2026

The broad green gulf shelf gives way to a dark navigable channel, hard pale abutments and a fine gold fan of cables.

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
| Barrier keys and channels | Pale shell sand, low dark scrub, olive shallows aging to bottle green | Original design from space photograph and classified USGS land cover |
| Bridge | Warm gray concrete spans, cool shadows and yellow stays, highlights tighten on wet portions | Original |
| City | Soft pale stone, bluish glazing, roof mechanical equipment and setback silhouettes | Original |

## Light and weather

Mission 3 uses high midday light. Mission 4 uses golden-hour light from the west. A comparison with the pinned renderer's `placeSky` on 21 June 2026 gives 68.9° elevation at 97.1° bearing over Tampa at 16:00 UTC, and 11.2° at 290.8° over the main span at 23:30 UTC. These are art-direction tests. The mission sky table chooses final dates. Keep a light humid veil toward the coast without losing the cable shapes against the sky.

## Sound

Suggested bed for the Sound Director. Broad open wind above the bay, a low distant boat motor near the water, small waves around shallow flats. No dramatic cue at the bridge.

## Reference photos

| Page | Detail | Author and terms | Use |
| --- | --- | --- | --- |
| [The Bridges of Tampa Bay](https://esrs.jsc.nasa.gov/Collections/EarthObservatory/articles/TheBridgesofTampaBay.htm) | The modern crossing, dredged islands and a network of finer causeways around St. Petersburg | ISS Crew Earth Observations Facility, NASA Johnson Space Center, frame ISS064-E-26355 on 23 January 2021. NASA media guidance, viewed only | Channel contrast, span trajectory, shallow shelf color, beach width and the broad curve of urban streets |

No reference photograph is redistributed.

## Map data

Reproject into EPSG 3086. The pipeline records file identities, stations and checksums in the tile manifest. Elevation and depth sources require matching NAVD88 metadata before they can be joined.

| Dataset | Reference | Terms and datum |
| --- | --- | --- |
| [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) | National Map `USGS_13_n28w083` GeoTIFF and XML metadata | U.S. public data. Elevation metadata names North American Vertical Datum of 1988 |
| [NOAA CUDEM](https://www.ncei.noaa.gov/products/coastal-elevation-models) | NOAA NCEI coastal tiles, including `ncei19_n27X75_w082X75_2020v1.tif` | U.S. public data. TIFF ImageDescription names NAVD88 |
| [Annual NLCD](https://www.usgs.gov/centers/eros/science/annual-nlcd-data-access) | Conterminous U.S. land-cover classes | USGS, public domain. No elevations |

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
