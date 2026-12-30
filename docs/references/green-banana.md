# Green Banana Hole

Theater `green-banana` · Mission 5, *Going Bananas* · World Artist · 30 December 2026

A shaft of afternoon light crosses an empty turquoise Gulf, leaving space in the darker water for the first glimmer of *Big Peel*.

## From the air

At 3,000 m, show the wind crossing broad fields of open water. Break up the blue horizon with groups of cumulus at different depths. From 500 m, let brighter ribbons of short waves run through the long swells. The only sharp silhouette at first is an approaching escort. Near the surface the shorter waves should still travel through its wake.

The rim is submerged. Leave the surface unmarked in Free Flight. The green ring in [the mission](../../README.md#florida) belongs to the fictional submarine and travels with it. Keep the natural feature out of target selection.

## Measurements

| Feature | Value | Basis |
| --- | ---: | --- |
| Flight pin | 26.801192° N, 83.081980° W | [Corrected position](../../data/pois.json), projected as EPSG 3086 |
| Distance west of Sarasota | About 80 km | [USGS shelf study](https://www.usgs.gov/data/radioanalytical-measurements-samples-submarine-karstic-carbonate-features-along-west-florida) |
| Water above the rim | 47 m | [NOAA expedition brief](https://oceanexplorer.noaa.gov/expedition/20blue-holes/) |
| Water above the bottom | About 130 m | Same expedition brief. The depth is measured from the surface. |

The supplied pin calls the last quantity `depth_below_rim_m`. Do not add it to the rim depth. Neither number controls surface color, collisions or vehicle motion.

## Water and map data

The [permanent 200 m grid](../../theaters/florida/manifest.json) carries the flight across this region. [Annual NLCD 2024](https://www.usgs.gov/centers/eros/science/annual-nlcd-data-access) is public USGS land cover, with no height datum. The [offshore fallback](../../data/world/stream.json) under unmeasured cells is illustrative. The game floor at the pin is [17.9 m below the surface](free-flight.md#what-the-player-reaches). The grid cannot resolve the sinkhole. No plants, dry terrain or artificial reefs belong here.

Keep the [original moving Gulf surface](coastal-light.md) clear and blue-green. Read clouds and warm reflected sky in the troughs. Preserve detail in the broken highlights when banking west and leave a darker stretch of water behind the spray when looking north.

## Light and weather

Design departure on 21 June 2026 at 16:06 EDT, 20:06 UTC. At the pin, RaySynapse puts the sun 55.62° above the horizon at bearing 272.91° clockwise from scene north. The side light separates the backlit spray from the hull on a northbound pass. Use a humid horizon and broken cloud groups with enough clear sky to hold that contrast.

## Sound and camera

Follow the [open-sea direction](../sound-bible.md) with long swells and wind. Keep the approach quiet enough to hear the change to the submerged mix. In the live reveal, let the ring appear first, then bring the hull up across the reflection. Review the northbound pass at the player's existing chase lens.

## Reference photos

| Source | Credit and use | Study |
| --- | --- | --- |
| [The 2020 expedition](https://www.sarasotamagazine.com/travel-and-outdoors/2020/10/mote-green-banana-blue-hole) | Kristin Paterakis. Copyright retained, link only. | Surface alongside the boat and low visibility of the rim from above |
| [NOAA expedition brief](https://oceanexplorer.noaa.gov/expedition/20blue-holes/) | See individual image credits, link only. | Distinguish the expedition’s two underwater sites. Use the Green Banana measurements only. |

Exclude vessels from the real expedition, accidents, wrecks, monuments, signs, insignia and the unrelated aerial view of a blue hole in Belize.

## Acceptance

- [ ] At High and Cinematic, compare water before, during and after the reveal.
- [ ] Cross the pin in the [low pass](../../tools/qa/sea.mjs) and in the campaign. Check the horizon through origin shifts, the wake through a turn and the cost of a surface pass.
