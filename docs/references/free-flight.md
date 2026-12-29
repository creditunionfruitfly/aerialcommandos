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

## Review priorities

Use the [approach comparisons and Blender workflow](approaches.md) for paired wide and close views.

1. On the Loofah to Skyway route, compare the two wetland margins, shoreline resolution and continuity of the channel against the [Tampa reference views](tampa-bay.md#reference-photos). Review the gateway from both directions. The two [fishing piers](tampa-bay.md#low-approaches) outside the main crossing mark the low approaches. Check where they meet the shore, particularly during a change in terrain detail.
2. At downtown Tampa, check how the towers meet the water from the south. Follow the [covered walk](tampa-bay.md#hillsborough-waterfront) past the round tower. The west shore has trees and paths. The farther blocks and the offshore lots still rely on color and grade.
3. Before calling another pin a finished theater, establish its dossier. Miami needs a measured skyline, and Seven Mile Bridge its characteristic two spans. None of the real facilities or crossings is a target.

Run `pnpm map` and `ctest --preset cpu -R destinations -V` after the CPU build with the Florida tiles fetched. A run that reports an LFS skip provides no terrain evidence. The separate [round-trip test](../../tests/world/route.cpp) checks coverage during movement. Neither CPU test measures presentation timing.
