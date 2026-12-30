# 0009 · Clear renderer offsets explicitly

## Evidence

The [Windows package job](https://github.com/creditunionfruitfly/aerialcommandos/actions/runs/52654000181/job/162945885419) built the game with [P7](0008-continuous-probes.md). The device regression then failed at the condition that checks both re-keying and the cleared displacement. A separate native test using a GLM configuration with an empty vector constructor reproduced the same failure at the first 3 m step. The motion flags were correct. The new view's shift still held nonzero components. This reproduction isolates a portability risk. It does not identify the exact compiler behavior in the Windows run.

## Decision

Adopt [P8](https://github.com/creditunionfruitfly/raysynapse/commit/225760ce5f6b91369f7098560d29adcd42ef97e9) on the project fork after P7 at `2c1621c4eecc4f7f28db6061756b93da0330cdea`. Both descend from the verified upstream `v0.1.0-alpha.13` commit `d7ee6189762ca53216cab1b38fe67cad9411c189`. The [patch log](../engine/patches.md) accounts for the intervening commits. This update changes internal reset expressions and tests. It leaves public APIs, buffer layouts, shader inputs, the starter and the flight model unchanged.

The selected view consumes an origin shift exactly once. A secondary view must leave it pending. Use explicit numeric zero vectors for the consumed shift, the volume lattice and offset, and a lost volume's cell count. Split the old test so a future failure identifies which condition failed. Keep the grid boundary, overlap and settling criteria unchanged. The game's origin, Photo subject, grounded jet and water grid use explicit zeroes for the same reason.

The WebAssembly device test also exhausted its 64 KiB stack in nested calls. The same object code passed with the 1 MiB stack used by the sky tests. Apply that allowance to the Node device test alone. Both game players keep their existing stack budgets.

## Checks and rollback

Run the engine device and volume tests in WebAssembly and Windows. Cover a pending secondary view, the nearest representable point inside the grid boundary, an exact boundary cut, two shifts before submission, a paused volume and a lost frame. Run the [uneven camera suite](../../tests/camera/uneven.cc), [ground starts](../../tests/sim/handling.cpp) and the [Florida flight](../perf/M3-Florida.md) with the pinned players. Review hardware lighting separately on the Windows PC.

If the change regresses the game, restore the P7 pin with `./dev upgrade 2c1621c4eecc4f7f28db6061756b93da0330cdea --json` for diagnosis and retain the fork history. The last published game before this review is `b1129e98fd33831d372489830c8967d3779d4fee`. Keep that build available until the Windows regression passes.
