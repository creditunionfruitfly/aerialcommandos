# Fort Loofah

Theater `fort-loofah` • Mission 1, Wet Feet • World Artist • 29 December 2026

A warm morning on a fictional training island, where sun catches the worn concrete before it reaches the reeds.

## From the air

At 500 m the strongest marks are white runway blocks, dark wheel wear, orange hangar doors, the glazed lookout and the apron's looping taxi stripe. From 3,000 m the island reads as a pale crescent rim round a very straight north–south runway. Against the subdued lake the player's aircraft keeps the strongest moving highlight. No real facility is depicted.

## Measurements

| Item | Design | Source |
| --- | --- | --- |
| Origin | 26.95° N, 80.80° W. EPSG 3086 at 717079.3 E, 331313.7 N | [Owner's location table](../../data/pois.json) |
| Runway | 2,400 × 64 m. Center 5 m above sea level. Heading 000° on the grid | `data/flight/runway.json`, fictional design agreed with Flight |
| Approach | 4,100 m south of center, altitude 165 m | Same runway data |
| Island | About 1.8 × 3.6 km. Shoreline varies around an ellipse | `data/world/airfield.json`, design values |
| Lake datum | Calm water at 0 m in the game | [Florida](../../README.md#florida). The training lake is deliberately simplified for continuity with the sea plane. |

## Ground, water and plants

| Material | Visual target | Origin |
| --- | --- | --- |
| Asphalt and concrete | Blue-gray aggregate, patched seams, rubber streaks, dirt along edges. Wet areas darker with tighter highlights | Original procedural textures |
| Hangars | Faded sage corrugated metal, cream fascias, galvanized trusses, weathered citrus orange accents | Original |
| Low ground | Silty sand sloping into olive teal, marsh grass clumps, scattered palms and broad crowns | Original, reference palette below |
| Water | Dark in depth and warm in shallow sun near the shore | Original |

## Light and weather

The training sky uses [21 June 2026 at 13:30 UTC](../../data/loofah.json). At 09:30 local daylight time the sun is 37.2° high at bearing 80.0° according to the pinned renderer's `placeSky`. Clear air, a little humidity near the horizon and cool shadows under the roofs.

## Sound

Proposed for sound review. A bed of wind on grass and water, the high buzz of insects near the reeds and a single canvas flap from the windsock. Keep the engine and spoken orders clear.

## Reference photos

| Page | Detail | Author and terms | Use |
| --- | --- | --- | --- |
| [Aerial view of Lake Okeechobee](https://www.usgs.gov/media/images/aerial-view-lake-okeechobee) | The bank forms a strip of tan and pale vegetation against deep olive open water | Nicholas Aumen, USGS, federal photograph. Reference only | Marsh and water palette. Omit the photographed bloom. |
| [Lake Okeechobee from above](https://www.usgs.gov/media/images/lake-okeechobee-fl-algal-bloom-july-2016) | Color transitions along the shore | USGS, public domain | Compare light and dark values only |
| [Hardwood hammock](https://www.nps.gov/ever/learn/nature/hardwoodhammock.htm) | Deep shade under overlapping leaves | National Park Service photo, viewed only | Check the contrast from the base of the trees to the top |
| [Mahogany Hammock boardwalk](https://www.nps.gov/places/mahogany-hammock.htm) | Layers of leaves and a pale boardwalk meeting a dense green stand | National Park Service photo, viewed only | Compare the varied silhouette of the canopy and legibility of the walkway |

The [field apron](../../src/world/apron.hpp) shows poured concrete bays, numbered stands, a round landing pad and weathered tow lines. The roof and shutter [material](../../src/world/sheet.hpp) shades the folded metal, fasteners and overlaps separately. No logos or real unit identifiers are used.

The [foliage plan](../../data/world/foliage.json) concentrates broadleaf trees in damper soil. An [original leaf atlas](../../src/world/leaf.hpp) supplies the branches, palm leaflets, cropped grass and reed silhouettes. The [sweep grid](../../src/world/grove.hpp) uses the same plan for stems and crowns. A portable test sweeps from the southern approach through the entire runway to the northern approach, including margins beyond the wings.

## Map data

The island, runway and training apron use the project's original analytic terrain. The surrounding lake and shore use the state map's land cover. Real elevation samples at the training island yield to the runway profile so the airplane and picture share a contact surface.

### Shoreline

The M1 departure view showed one pale ring around the island. Its [profile](../../src/world/bank.hpp) now uses the wind-facing edge, headlands and shelter to vary the breadth of shell banks, darker peat and reed cover. The grass and the lake bed read the same profile. Outside this narrow margin the regional tile supplies the depth again. The [route test](../../tests/world/route.cpp) samples each degree around the island, compares rendered and queried floor heights and checks for variation at the shore and 50 m into the lake.

The shape and sediments here are [original design values](../../data/world/littoral.json). The USGS photographs guide the contrast. The lake has no simulated tides, sediment transport or seasonal plant changes. For review, approach from the south at 165 m, then depart at 320 m and look across both banks. Compare the broken wet margin with the tan vegetation in the first reference.

### Sheltered spring

A timber walk leads across the inlet to a second bath, 632 m west and 1,380 m south of runway center. The opening film takes place before the bus trip. This separate [Fort set](../../data/world/bath.json) echoes its dark basalt, wet gray stone, broad leaves, paper lanterns and warm cedar gallery. The basin is 0.56 m deep. Its surface belongs to the main water grid. The reflection plane follows the same [spring position](../../data/sea/geography.json) during origin shifts.

Look from 4.85 m south of the pool, 1.63 m above the water, toward the middle lantern. Check the shadow on the wet coping, the lanterns in the water and slow steam above it. The jet and trees use solid sweeps. The shelter and boardwalk use simplified solid bounds. Individual plants, lanterns and stones are decorative. Steam is a small group of translucent wisps tied to the match clock. It pauses in Photo mode.

## Exclusions

- No signs of real units, insignia, recognizable facilities or real-world incidents.
- Keep schools, places of worship, hospitals, cemeteries and memorials out of the set.
- The only targets float offshore. Keep the road and barracks clear of the practice area.

## Dolly rails proposed for Cinematics

| Name | Local start and end in metres | Lens | Picture |
| --- | --- | --- | --- |
| `rail.loofah_roll` | (54, 8, 980) to (54, 12, 400) | 45° | Wheel contact into rotation |
| `rail.loofah_final` | (−52, 18, 1420) to (−52, 12, 970) | 52° | Threshold lights and touchdown |

## Apron walk

Look west from the service lane toward the near shed. The cream sweep and its fine ochre line continue across the corrugated shutters with a narrow break at each vertical rail. A low row of windows sits under rain hoods. The smaller buildings have louvered gables and service doors. Compare their scale with wheel guards, lamps and grilles on the citrus tugs. Inspect the lookout from both sides of the circular walk and check the open mouth and tail of the woven windsock against the sky.

The [yard details](../../data/world/loofah-yard.json) are fictional. The [approach review](approaches.md#training-island) covers their distance changes.

## Acceptance

- [ ] High and Cinematic frames reviewed beside the photographs
- [ ] Scripted takeoff and approach recorded on both players
