# Tangent pilot controls

The nose points down the engine's −Z axis. +X is the pilot's right and +Y is up. [Fit measurements](../../data/art/fit.json) give the centres of the joints in aircraft space and the child offsets in bind space. Blender uses +Y forward and +Z up. The exporter maps a position to (x, z, −y).

## Cockpit

The opaque leather liner joins the raised visor to the crown above the eyes. The combed coat is baked into the continuous flight mesh. It shares the guard-hair colours and flow of the [film groom](../../tools/art/groom.py). The close cockpit camera showed black triangular edges on individual cards, so those thin polygons have been removed from the flight export. The brush field now contributes to both colour and surface relief, including in reduced-effects modes.

Four independent needles turn around the Z axis in their bezels. Their joints are `needle_speed`, `needle_height`, `needle_heading` and `needle_rpm`. The stick, throttle and pedals use their own pivots. Follow the right grip with `hand_R` and solve the right arm from the shoulder through the elbow. Retain the current throttle when the left paw leaves its grip.

The [flight finishes](../../tools/art/flight_finish.py) share texture data where paint or trim uses the same substrate. Powder coating in the cabin, brushed fittings, worn paint, polished visor and the instrument faces all have measured [map and transfer limits](../../data/art/finish.json). The lit atlas has six padded cells. The review script projects each cell back into the packed aircraft, compares dial centres with the four needle pivots and checks which side of each face points toward the cabin. The central scan screen carries a reticle only. It cannot invent a contact.

The pressure seal, copper demister sleeves and rail screws follow the canopy. The brake panel moves as one unit. The nozzle petals follow the throttle while the diffuser and actuation housings stay with the engine. The curved lemon-coloured rind and five orange segments in the wing insignia share edges on one conforming surface.

## Vitamin C

Use [the canon](../canon.md#1-commandos-vitamin-c-habit) for the action, the [timing sheet](../../data/gags.json) for the clock and [the expression map](../../art/characters/head/shape-notes.md) for face weights. The harness bottle uses three joints.

| Joint | Parent | What to drive |
| --- | --- | --- |
| bottle | spine | Move the centre from its pocket to the left paw. Rotate around local X to pour. The opening points up the bottle's local Y axis. |
| cap | bottle | Use the captive hinge in the ordinary gesture. The boss has the screw cap variant. |
| fill | bottle | The pivot sits on the floor of the bottle. Shrink the fill along local Y. Collapse all three axes when empty. |

Tilt `head` about positive X. Open `jaw` about negative X, supplementing its travel with `jawOpen` only as needed. Use the left side of the mouth for the inverted neck of the bottle so it clears the canopy. The linked fill represents the pellets inside. Draw the loose copies separately using the paths selected by load factor. Pulse `cheeks_full`, then run `gulp_01` through `gulp_04` down the dewlap. Reserve the full eye-wide pose for the boss sequence. Both ears sit under the headset in the flight mesh.

For the flip lid, keep its full scale. Rotate about positive local X through 170 degrees. Translate by `hinge − rotation × hinge` relative to the bind translation, with `hinge` equal to `(0, −0.008, 0.034)` in the cap’s frame. This keeps its pivot in the moulded amber tab throughout the turn. The [comparison poses](../../data/art/looks.json) hold a shot at 4.32 seconds and the peak pour at 4.92. The flight print uses the film’s orange lettering, narrowed for the tighter cylinder angle. The amber bottle keeps its own position in the left paw.

The lower gums, tongue and curved folds at the hinge follow `jaw`. Keep the head tilt and pour within the [briefing stress poses](../../data/art/briefing.json). Those poses include the extra eight degrees of opening in low gravity. `viseme_aa` already supplements the eight-degree speech movement. The flight skin also supports the full cheek and smile shapes during the reply.

## Rebuild and inspect

Run Blender 5.3.1 from the project root. The preview options are independent of publishing.

```sh
blender -b --factory-startup --python-exit-code 1 -P tools/art/build.py -- --publish --preview pilot seat visor
node tools/art/review.mjs
node tools/art/review.mjs --check
blender -b art/jets/tangent.blend --python-exit-code 1 -P tools/art/check_flight.py
blender -b art/jets/tangent.blend --python-exit-code 1 -P tools/art/check_jaw.py
blender -b art/jets/tangent.blend --python-exit-code 1 -P tools/art/check_views.py
blender -b --factory-startup --python-exit-code 1 -P tools/art/briefing_review.py -- pilot
blender -b --factory-startup --python-exit-code 1 -P tools/art/briefing_review.py -- officer
blender -b --factory-startup --python-exit-code 1 -P tools/art/lookbook.py --
blender -b art/jets/tangent.blend --python-exit-code 1 -P tools/art/lookbook.py -- --only shoulder pilot intercept pursuit below
```

The five briefing marks use the same camera tracks and measured voice envelopes as the silent game replay. The comparison renders hold the 16∶9 frame in morning sun, soft overcast and low raking light. The Blender audit projects each of the 27 orange strokes from both bottle marks and checks the tab at both lid positions.

The review inspects the actual packed positions, triangles, inverse bind transforms, all indexed weights and the sparse morph data. It rejects invalid indices, disconnected flight cards, reversed normals, duplicate faces, collapsed triangles and long slivers. For both actors the packed mesh check tests every weighted vertex. Only the Colonel’s uniform allows blended joints. His ruff must have colour and surface relief maps. Identical spans of sparse expression data share glTF buffer views after a byte-for-byte comparison. The Blender check casts rays from both sides of the hinge as the jaw opens, then checks each posed face for collapsed triangles. Both jaws consist of three rigid, closed surfaces. The chin, lower gums and tongue each have a distinct sealed surface. The [jaw test](../../tools/art/check_jaw.py) checks edge adjacency, Euler characteristic and signed volume per surface. It also looks for parallel intersections against the skull, palate and neighbouring folds, then searches within 0.25 mm of each triangle centre for layers that could compete for depth. It runs on both actors in neutral and speech poses and on the pilot through the full tilt, pour and reply. All 72 facial expressions start neutral. At runtime, compare the cockpit and pilot cameras through a full bank in both directions, during a blink and with the mouth open. Look along both sides of the helmet and the underside of the snout.

The [camera test](../../tools/art/check_views.py) clips every candidate triangle in camera space against six boundaries. The test covers the default shoulder and inset lenses, the widest cockpit field of view, breathing, a full roll in both directions and the three gesture marks. It includes the extremes of seat lean, pitch and glance. At 16∶9 the forward-facing shoulder lens has a clear 100 mm near plane and an additional 6 mm guard band in all 263 poses. The nearest eye position leaves 19.8 mm to the canopy. The inside of the single-sided glass is transparent in both the review and the game. Free look and camera blends still need a flight check. It uses aircraft-local metres so translation across the map cannot conceal a clearance failure. Engine captures remain essential for shadow and material review. All visible fur in the two flight actors uses opaque surfaces. Treating either the jaw or its closed fur as thin strands creates false highlights in raking light.
