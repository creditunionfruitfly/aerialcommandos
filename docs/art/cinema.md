# Opening and first briefing

Steam in the moonlight gives way to three brilliant exhausts in the morning sun. The [opening sheet](../opening-film.md) fixes the cut. [Canon](../canon.md) places the naming scene after this film, so the wet cadet wears a plain blue shirt. The briefing starts on the port boarding stairs.

## Camera and model contracts

The source scenes use Blender metres, with +Y ahead and Z up. The runtime files already use X right, Y up and −Z ahead. Preserve the raw model origins and dimensions. Baking another axis conversion, fitting the bounding box or moving the base of the bath to ground level would break the camera marks.

- [Opening tracks](../../data/art/opening-tracks.json) contains ten camera moves and five sets, covering frames 1 through 2160 at 24 fps. Keys carry eye, target, up and focus distance. Each target sits one metre from the eye. A 36 mm horizontal sensor determines the field of view. The two insert cuts stay inside F04.
- [Previsualization](../../data/art/previs.json) gives one static gray set and a linear background for every camera. A mover track has a model name, inclusive first and last frames, and keys in frame, X, Y, Z, yaw order. Yaw is in degrees about world +Y. Sample the current interval and interpolate the root only. Hide an inactive model. Bathing Yuzu, uniformed Yuzu, Marmalade, the balancing orange, the convoy and the two hangar doors move independently. The fallback uses held body poses, including the background students, without production groom or atmosphere.
- The same file holds a `briefing` object. It places the standing Colonel and the rolling stairs relative to a stationary jet. His foot point matches the deck. B02 locks to the cockpit for the full bottle gesture. Hide the flight suit name tape until the Colonel assigns the call sign. The linked Blender layout uses the ordinary aircraft, so the tape cover and speech are runtime work.
- [Colonel Marmalade](../../models/marmalade.glb) carries the neutral face, the same facial target vocabulary as Tangent’s pilot, and the original idle, walk and salute clips. His front faces −Z in bind space. [Stairs](../../models/stairs.glb) places its origin directly under the upper platform.

## Rebuild and inspect

Run from the repository root with Blender 5.3.1 on PATH. The briefing source links the [cast](../../art/characters/cast.blend) and [airframe](../../art/jets/tangent.blend) using relative paths. Keep those files together in the checkout. The opening scene packs its art.

```sh
blender -b --factory-startup -t 1 --python-exit-code 1 -P tools/art/officer.py -- --publish
blender -b --factory-startup -t 1 --python-exit-code 1 -P tools/art/cinema/briefing.py -- --publish --width 1920 --samples 6
blender -b --factory-startup -t 1 --python-exit-code 1 -P tools/art/cinema/produce.py -- --stage all --publish --width 1920 --samples 6
blender -b film/bath-times-over.blend -t 1 --python-exit-code 1 -P tools/art/cinema/previs.py -- --set all --publish
node tools/art/review.mjs
python3 tools/art/cinema/check.py
blender -b film/bath-times-over.blend -t 1 --python-exit-code 1 -P tools/art/cinema/check_boarding.py
blender -b film/bath-times-over.blend -t 1 --python-exit-code 1 -P tools/art/cinema/check_bottle.py -- 1
blender -b --factory-startup -t 1 --python-exit-code 1 -P tools/art/cinema/review_clay.py --
```

The geometry checks measure fingertip contact, fruit embed depth and garment clearance at the folded bus door. The lettering check projects each orange stroke and tests its camera ray against Yuzu’s other meshes. Inspect the gray re-imports in `out/art/staged` to find blocked sight lines and incorrect origin offsets.

## Render batches

The preliminary release uses 1920 × 1080 plates to fit the local render and storage budget. [The delivery plan](../../data/art/opening.json) retains the 3840 × 2160 target. Rendering at 3840 downsamples the graded delivery PNG to 1920 while retaining the larger EXR. Start a fresh batch when changing resolution or camera marks.

```sh
blender -b film/bath-times-over.blend -t 4 --python-exit-code 1 -P tools/art/cinema/produce.py -- --load --device metal --span 1 2160 --step 10 --proof --width 576 --samples 4
```

Review every tenth frame in `film/frames/proof` before the full run. The Metal device is used on the Mac. The CPU path also works. For a memory-limited workstation render one set at a time by replacing the loaded scene with `--factory-startup` and replacing `--load` with the appropriate `--stage` name. The frame bounds come from the tracks file. Both paths rebuild the same scene-linear compositor and grade.

```sh
blender -b film/bath-times-over.blend -t 4 --python-exit-code 1 -P tools/art/cinema/produce.py -- --load --device metal --span 1 2160 --width 1920 --samples 6
python3 tools/art/cinema/manifest.py --write
```

The frame writer checks for `film/frames/pause` between frames. Remove that file and rerun the same command to resume. A pair is complete only after the multilayer EXR and graded PNG both land. The EXRs carry scene-linear beauty and albedo in half precision, normal and motion at full precision. The PNGs include the AgX grade and glow. The final title, captions and audio belong to finishing. The manifest verifies all 2160 pairs and records both SHA-256 checksums per frame. The frame directory stays out of Git.
