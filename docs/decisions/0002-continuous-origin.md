# 0002 · Preserve motion through a change of origin

Accepted for the Florida flight preview on 29 December 2026.

## Why

The airframe travels hundreds of kilometres while a whisker or a gauge moves a few millimetres. On the original pin the game had to cut the camera when changing coordinates. That discards the previous frame, changes shadow coverage and gives the director a discontinuity on an otherwise uninterrupted flight.

## Decision

Use [34572303ff97e0daf1b44fc0119551b0271b3d63](https://github.com/creditunionfruitfly/raysynapse/commit/34572303ff97e0daf1b44fc0119551b0271b3d63), a single generic change on the [verified alpha.13 base](0001-raysynapse-fork.md). The caller applies the same additive translation to the current and previous simulation, stage, camera director, light and rendering history between frames. Velocities, elapsed time, saved absolute coordinates and the geographic sea remain unchanged. The renderer clips perspective geometry relative to the eye for subpixel continuity. There is no change to the starter, content format or network protocol.

## Checks and recovery

Test the collision, terrain, stage, shadow, camera, history and frame suites. Compare shifted and unshifted renders, including the cockpit, and fly the Skyway route across successive origin changes. Check both players for shader compilation and test on their physical adapters. See the [patch log](../engine/patches.md) for results and outstanding hardware checks.

The risks are a duplicate translation of a shared object, a missed history owner and precision loss on skin or shadow coordinates. Roll back the game pin to `d7ee6189762ca53216cab1b38fe67cad9411c189` as in decision 0001 if a regression reaches the live build. The conditional camera cut remains available on that pin. Preserve the log and fork branch.
