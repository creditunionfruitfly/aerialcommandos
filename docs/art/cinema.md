# Opening and first briefing

Steam in the moonlight gives way to three brilliant exhausts in the morning sun. The [opening sheet](../opening-film.md) fixes the cut. [Canon](../canon.md) places the naming scene after this film, so the wet cadet wears a plain blue shirt. The briefing starts on the port boarding stairs.

## Camera and model contracts

The source scenes use Blender metres, with +Y ahead and Z up. The runtime files already use X right, Y up and −Z ahead. Preserve the raw model origins and dimensions. Baking another axis conversion, fitting the bounding box or moving the base of the bath to ground level would break the camera marks.

- [Opening tracks](../../data/art/opening-tracks.json) contains ten camera moves and five sets, covering frames 1 through 2160 at 24 fps. Keys carry eye, target, up and focus distance. Each target sits one metre from the eye. A 36 mm horizontal sensor determines the field of view. The two insert cuts stay inside F04.
- [Previsualization](../../data/art/previs.json) gives one static gray set and a linear background for every camera. A mover track has a model name, inclusive first and last frames, and keys in frame, X, Y, Z, yaw order. Yaw is in degrees about world +Y. Sample the current interval and interpolate the root only. Hide an inactive model. Bathing Yuzu, uniformed Yuzu, Marmalade, the balancing orange, the convoy and the two hangar doors move independently. Developer tests use the held body poses in these gray sets. Keep this recording private. Campaign playback waits for the animated, fully shaded and graded Cycles cut.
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

Review every tenth frame in `film/frames/proof` before the full run. The Metal device is used on the Mac. The CPU path also works. For a memory-limited workstation pass `--isolate --stage grove` alongside `--load` and use that set’s frame interval from the tracks file. Isolation keeps the material assignments, animation and cameras of the packed production scene. Standalone script builds with `--factory-startup --stage grove` are useful during layout. They can differ in shared materials when the other sets are absent.

```sh
blender -b film/bath-times-over.blend -t 4 --python-exit-code 1 -P tools/art/cinema/produce.py -- --load --device metal --span 1 2160 --width 1920 --samples 6
```

The frame writer checks for `film/frames/pause` between frames. For a background proof pass alone use `film/frames/pause-proof` to leave full-resolution work running. Remove that file and rerun the same command to resume. A pair is complete only after the multilayer EXR and graded PNG both land. The EXRs carry scene-linear beauty and albedo in half precision, normal and motion at full precision. The PNGs include the AgX grade and glow. The final title, captions and audio belong to finishing. The manifest verifies all 2160 pairs and records both SHA-256 checksums per frame. The frame directory stays out of Git. When using separate saved scenes, pass the same `--staged` directory to `manifest.py --write` so the manifest records their checksums too.

The first command checks the plate reader against small in-memory samples. The batch command isolates the five packed sets in sequence, each in a fresh Blender process. Run it after reviewing every tenth frame. The dry run verifies each proof’s camera log, dimensions and PNG checksums. It accepts `--device cpu` on a machine without Metal. It skips completed pairs, honors the same pause file and prints the remaining interval in the dry run. A workstation with previously inspected, isolated stage scenes can supply `--staged out/art/isolated` to open those files by name.

```sh
python3 tools/art/cinema/manifest_test.py
python3 tools/art/cinema/render.py --dry-run
python3 tools/art/cinema/render.py
```

## Focus and approve the gallery

The camera moves from the warm lantern reflection in Yuzu’s eye to a low tracking shot of the boots. It passes a bright lattice, then tilts up to the torch and collar. The [gallery settings](../../data/art/opening.json) describe the optical finish on the two sides of this cut. Load the exact spring scene used in production. For the smaller scene, use the commands under [Inspect a production unit](#inspect-a-production-unit) to save it from the packed source.

```sh
blender -b out/art/isolated/opening-spring.blend -t 1 --python-exit-code 1 -P tools/art/cinema/finish.py -- --eye
blender -b out/art/isolated/opening-spring.blend -t 1 --python-exit-code 1 -P tools/art/cinema/finish.py -- --width 576 --step 10
blender -b out/art/isolated/opening-spring.blend -t 1 --python-exit-code 1 -P tools/art/cinema/finish.py --
python3 tools/art/cinema/gallery.py
node tools/art/cinema/scan.mjs --from 437 --through 720 --sequence film/frames/finish/1920/%05d.png
```

The [compositor](../../tools/art/cinema/finish.py) copies the original compressed Beauty pass to a temporary plate without re-encoding. The blink option eases down saturation on the amber catchlight as the eyelid closes. For the tracking shot, a second camera pass creates a holdout for hair, clothing, lanterns, floor and hands. It contributes no light or colour. The compositor divides filtered set light by filtered coverage so the face cannot bleed into the wall. The exposure change feathers in on the background side. A second channel isolates the small silk bars at the chest and rolls off their highlights. The shutter follows the projected motion of the tilt and settles as the lens levels. Both plates then use the same glow and AgX grade as the other cameras. The numbered outputs remain in `film/frames/finish/<width>`. Inspect the torch hand, lantern edge, lattice and whiskers. Use `--from`, `--through` and `--replace` for retakes.

After approval, run the following commands. The first keeps a copy of the original PNGs under `film/frames/before-gallery` and promotes only the verified 1920 plates. The next command carries the contrast history across both cuts. Run the last one once all five sets are complete. It rejects a changed source plate, grading recipe or delivery file.

```sh
python3 tools/art/cinema/gallery.py --apply
node tools/art/cinema/scan.mjs --from 413 --through 744
python3 tools/art/cinema/manifest.py --through 744
```

## Focus the moving cameras

The [lens sheet](../../data/art/lenses.json) follows the splash at the pool, the leaves beside the crane camera, the passing lights above the bus and the causeway rails. At the middle of the overtake the lens tracks the windows to recover the passengers’ faces. The grove uses an animated matte rendered from the four branches in the original shot. At the hangar, a separate matte follows both moving doors and softens the slats without softening the runway beyond them. In the barracks the Cycles motion pass drives a vector blur on the linear Beauty pass before glow and the AgX transform. The lens follows the faces at the centre of the aisle. On the final frame the shutter closes. The outgoing motion vectors reach into the hangar cut and produced a near-black frame in the first composite. The manifest now verifies that the shutter output on frame 1920 is the unaltered camera print before the lens grade. The contact print uses the full movement of the film. Do not grade across a cut.

In the bus close-up the light along the windows moves as Yuzu shakes his bottle. The retake keeps the two short movements small and lets the sleeve follow the last, longer one. The window reflections soften first. On the label, compress only the brightest parts of each individual camera frame. Blending the neighbouring exposures left a second set of letters during the shake. Check frames 1277 and 1293 at full size for a single, legible label.

```sh
blender -b out/art/isolated/opening-grove.blend -t 2 --python-exit-code 1 -P tools/art/cinema/matte.py -- --cut F05_Grove
blender -b out/art/isolated/opening-hangar.blend -t 2 --python-exit-code 1 -P tools/art/cinema/matte.py -- --cut F08_Hangar
blender -b out/art/isolated/opening-barracks.blend -t 2 --python-exit-code 1 -P tools/art/cinema/shutter.py -- --cut F07_Barracks
node tools/art/cinema/lens.mjs
node tools/art/cinema/lens.mjs --cut F05_Grove --write
node tools/art/cinema/scan.mjs --sequence film/frames/finish/1920/%05d.png --from 1025 --through 1152
python3 tools/art/cinema/gallery.py --lens F05_Grove
```

Review the contact print and the full-resolution pictures at speed. Check the lettering, shoulders of the recruits and the glints between leaves. Use `python3 tools/art/cinema/gallery.py --lens F05_Grove --apply` after approval. Repeat the write, review and approval for each camera named in the lens sheet, using the outermost frame numbers of its light cues. Each image record binds the original, adjacent prints within that camera, the grade, the EXR, any mask or motion exposure and the output. For the barracks, review the entire shutter pass, including the final frames after the lens adjustment fades. The shutter process checks existing results on restart. Use `--replace` to regenerate that pass after a change to its source or settings. A stale record prevents promotion of the entire cut.

Keep the unmodified prints in `film/frames/before-lens`. Move the relevant originals back into `film/frames/delivery` before regrading. Scan all 2,160 deliveries in context before publishing the manifest and repeat the scan on the encoded movie.

## Inspect a production unit

Run the first command once to check the packed scene. The other two save a compact copy of one set in `out/art/isolated` and compare its authoring data with the packed scene. Repeat for `spring`, `grove`, `causeway`, `barracks` and `hangar` when rendering from these smaller files.

```sh
blender -b film/bath-times-over.blend -t 1 --python-exit-code 1 -P tools/art/cinema/survey.py
blender -b film/bath-times-over.blend -t 1 --python-exit-code 1 -P tools/art/cinema/isolate.py -- --set hangar
blender -b out/art/isolated/opening-hangar.blend -t 1 --python-exit-code 1 -P tools/art/cinema/survey.py -- --name hangar --compare author
```

The survey follows live shader links and checks packed textures, physical lights, body motion, expressions, props, camera marks and the delivery compositor. It fingerprints the mesh positions, UVs, material assignments, linked graphs and animation curves for each set. Counts refer to the set during the camera’s interval, including actors outside the immediate frame. Motion checks exclude the keys that show and hide each set at a cut. In the locked final shot, the light output of the engine volumes keeps changing beneath the title. Inspect the pictures too. The report cannot verify acting, framing or color continuity by itself.

## Record approved replacements

Keep a read-only copy of every original stage. An isolated Blender batch records its input filename and SHA-256 once, before it writes any paired images. If the source changes, put the new version in another folder under the same filename. Use `--replace` only on the approved span, then regenerate any affected grade and its neighboring frames inside the cut. Series from the first production run without per-frame source receipts use the verified first-pass directory.

```sh
python3 tools/art/cinema/manifest.py --write --staged builds/first-pass --retakes builds/staged
```

The manifest stores contiguous intervals and the actual unit checksum used for each one. A replacement supplied under a different name or changed since the render fails the review. Keep the original and revised scenes with the local plate archive.

## Screen the rendered cut

The screening tool reads every frame, including transitions between shots. Use Node 24 with FFmpeg on PATH, or set the FFMPEG_PATH environment variable to the binary. A partial PNG scan accepts inclusive first and last frame numbers. Supply `--sequence` with a numbered PNG path for a short test render. Include one second of lead-in to carry contrast history over a cut. The full video scan requires exactly 2,160 decoded frames.

```sh
node tools/art/cinema/scan.test.mjs
node tools/art/cinema/scan.mjs --through 288
node tools/art/cinema/scan.mjs --from 1609 --through 1680
node tools/art/cinema/scan.mjs
node tools/art/cinema/scan.mjs --video film/out/bath-times-over.mp4 --bt709
node tools/art/cinema/scan.mjs --video film/out/bath-times-over.mp4
```

Use `--bt709` for the release encode, after checking that FFprobe reports BT.709 for the matrix, primaries and transfer, with limited TV range. This option uses FFmpeg’s zscale filter to restore full-range display sRGB before averaging. The plain decoder provides a second comparison for playback that handles only the matrix. PNG scans always use the original Blender display colours.

The [screening settings](../../data/art/screening.json) define the production thresholds. The scanner works on a 320 × 180 area average. It tracks luminance and red contrast at each sample for every rolling second. The red measure uses the positive portion of linear red minus green and blue. Any saturated red sample qualifies the whole second at that position. The qualification is separate from the signal so that a small hue change at the color boundary cannot create a contrast step. Four alternating pairs at a sample count toward both its local zone and the whole frame. The report retains the union of those samples over each flagged second in `windows`. It also measures the area actually changing in the current or immediately preceding exposure. This catches adjacent changes, including opposite phases in different parts of the picture. Either simultaneous area threshold trips the check. Inspect every window in context. Moving past a sequence of highlights can trigger separate samples at different moments. Check held frames and unplanned jumps in the per-shot report. `peaks` lists the largest frame fractions at or above the linear highlight and near-white levels, together with the greatest rise and fall in highlight coverage between adjacent frames. Use those marks to inspect the torch switch, bright water behind the convoy and the engine light. This is an editorial check on the cut. It cannot guarantee safety for individual viewers.

## Match the closing frame

Compare the final plates at the end of the title with separate captures from the first live briefing shot. Crop away only application chrome. Keep the game image, framing and saved colour settings unchanged. The [comparison](../../tools/art/cinema/handoff.mjs) uses the same display primaries and sample grid as the flash screen. Supply several `--film` and `--game` paths to report the median over each group. The normalized regions sit beside and below the title. The central reading uses the actual [title reserve](../../data/art/routes.json).

```sh
node tools/art/cinema/handoff.mjs --film film/frames/delivery/02160.png --game builds/M2/campaign/steps.png
```

The stop changes are signed from the film toward the game. A negative reading means the live scene is darker. Check the upper light, red cast and colour of shadow detail by eye in the encoded version too. The title changes the centre reading.

On the original apron, the near-white left sky and sunlit concrete filled most of the image. The median of the last three frame means was 0.417 in linear light. The first three live captures at 1280 × 720 in Cinematic gave 0.176 by the same measure, a drop of 1.25 stops. From frame 2115, the grade eases the daylight down under the logo, protecting the upper-right blue sky. Each channel uses an exposure curve in linear light. The median of the three graded frame means was 0.174. The change to the steps is now 0.012 stops before encoding. The optical correction leaves the original image detail, title timing and dialogue marks in place.

After validating the complete frame manifest, use `python3 tools/art/cinema/stills.py` to copy one unmodified PNG per camera with its provenance record. On a checkout without the local EXR or PNG cache, `python3 tools/art/cinema/stills.py --check` compares the ten board images and Blender scene against the published manifest.
