# 0004 · Place glass and effects on the correct side of low clouds

## Problem

A cockpit window, tracer or translucent plume could remain visible in front of a cloud even when its world position was behind it. The main camera and a small pilot view also need separate visibility results.

## Decision

Adopt [P3 on the project fork](https://github.com/creditunionfruitfly/raysynapse/commit/d6946e6d68f89065cb0e72ce9b08883bc7f85da0) after [P2](0003-shared-height-tiles.md). A view with low clouds can use the extra cloud-front pass before compositing transparent surfaces, particles and volumes. Cloud lighting remains shared. The clear-sky route keeps its existing draw path. Mirrors, very narrow pictures and a full fog buffer retain the documented engine fallback.

## Verification and rollback

Compare the same scene with glass in front of and behind the cloud layer on both players. Test ordinary and reversed depth, single sampling and four samples. Include an inset, a change of view and a scene with no sky. Track the time and retained textures separately. A browser pass does not verify Direct3D 12.

If the pass cannot be used, roll back the dependent pin as one change. Keep the same game materials and weather descriptions.
