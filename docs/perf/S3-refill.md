# Juice Box approach review

Aim for the ring on the left of the blimp. Hold the approach heading and
height for the three-second refill. The tanker square stays at the ship
on radar. The white diamond marks the passing lane. Turning back when the
diamond passes behind the jet would interrupt service, so the flight view
drops the steering arrow during the countdown.

The [lane](../../data/weapons.json) is 180 m to the pilot's left on the
approach heading. The ship and the service sphere still share one center.
At the same height, a chord through the 370 m sphere gives 646.5 m of
travel. At the 205 m/s approach warning threshold this allows 3.15 s.
Height error shortens that window. The simulation requires 180 consecutive
ticks within range, with at most 135 m of vertical separation.

## Reproduce the checks

With the flight models and Florida tiles available in Git LFS, run

```sh
pnpm art --check
cmake --preset cpu
cmake --build --preset cpu
ctest --preset cpu -V -R '^(refill|swan_route|tide_route|gulf_route)$'
```

The three full-route tests each fly four standard profiles. Easy flies
the Tangent on both routes with 300 and 600 ms responses respectively.
Sim flies the Pulp Wagon and Zephyr Peel on opposite routes. These 12
flights cover Swan Song, High Tide and Going Bananas. The tests also fly
deliberate misses. The [refill test](../../tests/replay/refill.cpp)
starts at the four mandatory refill checkpoints in both modes with
all three jets and both delays. The [Gulf test](../../tests/replay/gulf_route.cpp)
adds 24 direct and missed approaches to the final rendezvous. In Sim the
test pilot holds the stick continuously and delays the button commands.

## Measurements

For the original track at `5070ace`, I sampled the chase eye at 60 Hz
and tested it against the two pressure bags in the Juice Box GLB. A ray
from inside either closed bag crosses its triangles an odd number of
times. The Easy Swan Song refill on the high route spent 68 ticks inside
the bags. These are simulation samples, independent of display frame rate.

| CPU runs | Original eye samples inside | Revised eye samples inside | Smallest revised eye clearance |
| --- | ---: | ---: | ---: |
| 12 standard route flights | 1,042 | 0 | 23.7 m |
| 48 checkpoint and 24 Gulf approaches | 3,191 | 0 | 32.6 m |

The [regression check](../../tests/replay/outbound.hpp) uses a more
conservative bound. The entire sightline from the chase eye to an 11 m
sphere around the jet must clear the [box](../../data/art/fit.json)
enclosing the airship, fins, propeller and hose. The art check compares
those bounds against the exported mesh positions. Camera dimensions come
from [the flight settings](../../data/play.json). The CPU suite checks
the guided flights and the two High Tide restores at tanker markers.
The player retains manual control throughout.
