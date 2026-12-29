# 0003 · Share terrain boundaries across streaming slots

## Problem

The camera can cross several terrain cells while a read is in flight. A delayed tile must never replace a newer request for the same slot. At the junction between two cells, the two meshes have to use the same height samples even when the game changes its local origin.

## Decision

Adopt [P2 on the project fork](https://github.com/creditunionfruitfly/raysynapse/commit/716eb27432ab0443751b4514ec22f3067c16e522) after [the origin change](0002-continuous-origin.md). The generic `engine::world::TileSet` owns the slot budget, request tickets, eviction and shared edges. The game supplies its map coordinates, payloads and demand. A coarse grid stays available underneath the detail rings. The CPU simulation still uses the same sampled elevations without depending on the graphics device.

## Verification and rollback

Run the fork's tile, residency, terrain and stage tests, the game’s CPU world tests and `pnpm map`. Check cancellation, mismatched edges, long routes and fresh jumps into a cold cache. The visual gate is the return flight in `tests/flights/skyway.json`. A successful mesh test cannot establish frame time.

If regression requires removing P2, revert the consumer and restore the prior pin and dependent patches together. Keep the checksums and source elevations with the game. No geographic data belongs in the renderer.
