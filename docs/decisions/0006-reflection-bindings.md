# 0006 · Retire reflection bindings with their view

## Reproduction

On Apple M5 in the M2 app at `b6fcbb939ceb`, start at Auto with the High tier. In Options → Graphics move Preset to Performance. The old renderer can submit a destroyed texture named `Reflection result`. The sea material uses the color behind the surface. Its cached bind group still holds a view of the former reflection image after the active profile changes.

## Decision

Adopt [P5 on the project fork](https://github.com/creditunionfruitfly/raysynapse/commit/b88c4f2935fcb034a4eac9185f0b2d9ab73b8054) after [P4](0005-progressive-stills.md). Give reflection-dependent bindings the lifetime of the reflection images that own their resources. Keep the unreflected scene copy separate so turning an effect off and back on does not reuse bindings from the wrong pass. Keep this rule independent of any material, game or operating system.

The M2 compatibility change in `6818a28` rebuilds the web pipeline on a tier change. The corrected renderer can retire only the resources it replaces. A sample-count change still needs the normal renderer restart.

## Verification and rollback

Run the generic pool and transparent-sheet regression with the open-sky tests. Keep the output size constant through High, Low, Medium and High. Include automatic lowering, reflection strength changing within one profile, single sampling and four samples. Repeat in the packaged game with `node tools/qa/presets.mjs` and `node tools/mac/rig.mjs M3 cinematic`.

If the driver reports an invalid binding again, restore the prior pin together with the M2 compatibility change. Leave the live build at the last verified commit until both players package and the Mac graphics menu passes.
