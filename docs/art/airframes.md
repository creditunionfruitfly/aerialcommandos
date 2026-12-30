# Fleet fit and livery

The three aircraft use the [same flight deck](tangent.md). Their wheels touch at Y = −1.8 m. The [Tangent](../../data/art/design.json) and [two other bodies](../../data/art/airframes.json) have the same seat, glass, camera mounts, hands, instruments and wheel pivots. Nose length, tail geometry and visible wing area do not change [the measured flight response](../../data/flight/jets.json).

| Body | Silhouette | Identification in chase |
| --- | --- | --- |
| Tangent | Short cranked delta and twin canted fins | 07 on pearl with a tangerine leading edge |
| Pulp Wagon | Broad straight wing with end fins, a ribbed cargo belly and two high fan pods | 24 on saffron with bottle-green panels and a red shoulder stripe |
| Zephyr Peel | Tapered foil, long pointed nose and one tall fin | 16 on iris blue with a mint and lime flash |

The shared rig and instrument mesh names remain `Tangent` and `Tangent.Airframe` in all three files. The Blender scene name and model path identify the body. Select one complete aircraft at a time. Each includes the same 72 pilot expressions and the same mapped visor, suit, cockpit and canopy.

## Rig

Use `nozzle` for a single engine or the port engine of the strike jet. Apply the same throttle scale to `nozzle_R` if present. Each iris contracts around its own centre. The two rudders on the Pulp Wagon follow the port and starboard tip fins. On the Zephyr Peel the lower and upper tabs on its single fin move together. All use the same `rudder_L` and `rudder_R` signals.

The loaded stations follow [the ammunition table](../../data/weapons.json). Numbered pairs start on the port side with an odd number. Load each type from the lowest station upward. Release from the highest occupied station of that type downward. A Tangent with a full load drops its first orange from `rack_08` and fires its first carrot from `rack_12`.

| Body | Oranges | Carrot missiles | Spare sockets |
| --- | --- | --- | --- |
| Tangent | 01–08 | 09–12 | 13–24 |
| Pulp Wagon | 01–24 | 25–28 | None |
| Zephyr Peel | 01–06 | 07–10 | 11–24 |

The [release table](../../data/art/stations.json) stores the centres of the visible loads in game coordinates. A rack pivot can instead sit on the mounting plate. The validation reads every loaded glTF joint, excludes the mounting hardware and measures the missile from the tip to the rear edge of the stabilizers. For an orange it measures the sphere without the stem. The result must match the release position and size before the camera can take over.

The two alternate bodies keep pylon shoes on the fixed structure after the ammunition releases. The [shape data](../../data/art/airframes.json) gives complete station coordinates in Blender metres. Convert (x, y, z) to (x, z, −y) for the game. The fourth engine field scales the throat and its mounts.

## Rebuild and verify

Use a fresh Blender process per body. Omit `--publish` and add `--study` for a local working copy in `out/art`.

```sh
blender -b --factory-startup -t 1 --python-exit-code 1 -P tools/art/airframes.py -- pulp_wagon --publish
blender -b --factory-startup -t 1 --python-exit-code 1 -P tools/art/airframes.py -- zephyr_peel --publish
pnpm art
pnpm art --check
```

The post-export check reads the actual packed vertices and materials. It compares the joint pivots against the authored stations, checks aircraft dimensions and wheel contact, and verifies every loaded socket carries the correct kind of store. The same cockpit, triangle, texture and instrument tests cover all three models.

Run the rig checks on each new body. The example below uses the strike jet.

```sh
blender -b art/jets/pulp_wagon.blend -t 1 --python-exit-code 1 -P tools/art/check_airframes.py
blender -b art/jets/pulp_wagon.blend -t 1 --python-exit-code 1 -P tools/art/check_flight.py
blender -b art/jets/pulp_wagon.blend -t 1 --python-exit-code 1 -P tools/art/check_views.py
```

The [actuator check](../../tools/art/check_airframes.py) exercises neutral plus the eight combinations of maximum pitch, roll and yaw demand. It pairs half the cases with full flap and brake, and includes both ends of nozzle travel. It checks for intersections between moving surfaces, nozzles and stores. The fixed hinge lips and lugs belong to the stationary shell and are excluded from these pairwise tests.
