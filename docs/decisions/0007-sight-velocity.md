# 0007 · Preserve camera history through high-speed turns

## Reproduction

In a fast bank, two consecutive frame durations can differ by several simulation steps. Inferring discontinuity from the previous displacement alone produced seven unrequested cuts on the Easy rehearsal. A camera on a steering projectile can suffer the same problem, including when the replay crosses a change of origin.

## Decision

Adopt [P6 on the project fork](https://github.com/creditunionfruitfly/raysynapse/commit/1678636745d482cae989a565bfcb6d241ae6f6cf) after [P5](0006-reflection-bindings.md). A caller may supply the world velocity of the point of interest. For two observations with finite velocities the director compares actual travel to the average of those velocities multiplied by elapsed seconds. Retain the existing jump tolerance, explicit cuts and the original estimate for callers without that information.

The game passes position and velocity at the same interpolated instant. It samples steering before each simulation step, so a paused flight keeps the previous velocity. The camera and its subject share the same coordinate system through an origin shift. The simulation remains independent of the camera.

## Verification and rollback

Run the renderer's camera, director, shots and origin tests. Require true discontinuities to keep cutting. Run the uneven-frame game replays for all three rigs and compare the projectile view at short and long frame intervals. Include the beginning and end of a ride and an explicit jump on the Florida chart.

Restore the previous pin and disable the optional velocity path together if the director misses genuine jumps. Keep explicit cuts at jumps and report the remaining guessed cuts on long frames.
