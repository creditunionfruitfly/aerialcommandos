<!-- raysynapse:managed:start -->
# Agent instructions

This is a **RaySynapse** C++23 real-time 3D game that builds for Windows Direct3D 12 and browser WebGPU from the same C++ code, glTF models and Slang shaders. Browser rendering is **WebGPU-only**. The renderer changes often, so trust `./dev docs` over what you remember.

## The loop

1. Before you design a scene read `docs/look.md` in the renderer. It is one page: one sentence first, one main light, shapes before effects.
2. Ask before you guess: `./dev docs recipes`, `./dev docs load-a-level`, `./dev docs Pipeline::draw`. It is short and works offline.
3. Edit code, assets, shaders or [game.json](game.json), then verify: `./dev check --json` (add `--web`, `--windows` or `--all`). It builds, imports, plays and takes a picture.
4. If `ok` is `false`, fix each item in `problems` by its `file`, `line` and `fix`. The full output is in `log`.
5. **Look at the picture** in `players.<target>.screenshot`. `light` has its brightness in numbers and `hints` what looks wrong. Name the worst thing, fix it and take the same picture again.
6. Play it without editing C++:
   `./dev shot --input '[{"shot":"start"},{"hold":"w","seconds":2},{"shot":"moved"},{"press":"space"},{"shot":"copied"}]' --json`
   Each capture has a PNG, a state file with the place of everything, and your own fields in `shots[*].game`.
7. `./dev compare a.png b.png --out diff.png --json` compares two pictures. `./dev measure --keep before`, a change, then `./dev measure --against before --json` compares speed.
8. `./dev package --json` writes what you can share.

`--json` prints one object on stdout, logs go to stderr, and the exit code is not 0 on failure. `./dev doctor --json` says which tools are missing. In PowerShell write `./dev.cmd`. `./dev --json` and `./dev serve --json` keep running: they print a line with `url`, `pid` and `stop`.

## Files

**Edit these:**
- [main.cpp](main.cpp): rules, camera, light, and `Game::state(host::StateWriter&)` for your own state. [actions.hpp](actions.hpp): what the player can do (`enum class Do`). Ask `player.pressed(Do::jump)` or `player.stick(Do::move)`. `host::settings()` keeps what the player chose, and `host::saveOptions()` starts a `save::Store`.
- [game.json](game.json): player model, actions, sky, sun, scenery, materials and HUD text. Unknown keys stop the build, so read [game.schema.json](game.schema.json) first.
- [moves.hpp](moves.hpp): the animation graph. [raster.hpp](raster.hpp): quality profiles, light, effects, sun shadows (`cascades`, `sunDistance`), `autoExposure`, `bounceLight`, `fogTile`, `reflections` and bloom.
- [skies.hpp](skies.hpp): seventeen skies with their weather, and a blend between any two. Nothing uses it until `main.cpp` includes it. See `docs/open-sky.md`.
- `models/`: `.glb`, `.gltf`, `.vrm`, `.fbx`, `.obj`, `.stl`, `.ply` or `.usdz`, named without the folder in `game.json`. `levels/`: `.glb` levels from Blender, picked by `"level"`. `shaders/`, `fonts/`, `sounds/`: `sounds.play("jump")` plays `sounds/jump.wav`.
- [CMakeLists.txt](CMakeLists.txt): `GAME_ACTIONS`, more C++ sources and `engine_stage_material(...)`.

**Leave alone:** `host/`, `.raysynapse/`, [game.schema.json](game.schema.json), `out/` and `dist/`.

## What you cannot guess

- **Units.** Metres, seconds, radians, linear colours. `+X` right, `+Y` up, `+Z` towards the starting camera. `w` walks to `-Z`. `yaw` 0 faces `+Z`. Only `scene.objects[*].turn` in [game.json](game.json) is in **degrees**.
- **`position` is the foot point** `[x, y, z]` of a model.
- **Every action in `GAME_ACTIONS`** also needs an entry in `player.actions` of [game.json](game.json).
- **Paths** after `--input`, `--out` and `compare` start at the folder you are in.
- **One build at a time.** A second one fails with `RS-CLI-BUSY`.
- **HUD.** The starter draws a greeting at `y=22` that changes language every 2 s, its own lines down to `y=166`, errors at `y=500` and reload problems at `y=560`. Put yours at `y=195..460` for text up to 32 px, with `hud.text(...)`, `hud.rect(...)` or `hud.sprite(...)`. Do not call `pipeline->setHud(...)`.
- **`shot`** plays at a fixed `60` Hz and defaults to `--windows` on Windows, `--web` elsewhere. The starter has `walkSpeed` = `4` m/s and `arenaLimit` = `±14` m in `main.cpp`.
- **What draws can differ from what you asked for.** `rendering` in the state names the active technique and the reason.
- **Without a graphics card** `check`, `shot` and the player do not work yet (`RS-RUN-SOFTWARE-ADAPTER`). `build`, `doctor`, `docs` and the shader compiler do.

## Guides on disk

`checks.renderer.root` of `./dev doctor --json` is the folder of the renderer. Never edit it. In its `docs/`: `look.md` (a good picture), `agent-json.md` (every answer, input step and state field), `errors.md` (`RS-*` codes), `choose.md` (lines to change for each option), `features.md` (cost and limits), `stage.md`, `levels.md`, `input.md`, `sound.md`, `saving.md`, `animation-graph.md` and `shaders.md`. The same guides are at https://raysynapse.com/docs/.

<!-- raysynapse:digest:start -->
## API digest and recipes

**Check the digest before calling a function; if it is not there, it does not exist.**
Query the offline pinned digest and recipes in `.raysynapse/api/` and `.raysynapse/recipes/` without network access:
`./dev docs` (index), `./dev docs <module>`, `./dev docs <recipe>`, `./dev docs <symbol>` (add `--json` for JSON).

**API modules (`.raysynapse/api/`):**
- `host` — `Game`, `Input`, `World`, `Model`, `FreeFlight`, `OutputSwitch`, `Overlay`, `StateWriter`, `raster::*`, `Moves`
- `stage` — `Stage::load`, `spawn`, `move`, `tint`, `glow`, `opacity`, `retexture`, `play`, `update`, `sync`, `unload`, `Budget`
- `pipeline` — `Pipeline`, `Quality`, `Effects`, `Finish`, `setSunCascades`, `Exposure`, `Output`, `setOutput`, `setLights`, `setTargets`
- `upscaling` — `Upscale`, `UpscaleSupport`, `UpscaleState`, `Pipeline::setUpscale`, `upscaleState`
- `volumes` — `Volume`, `VolumeSource`, `VolumeSolid`, `VolumeMover`, `FlameLook`, `SmokeLook`, `VolumeSparks`, `VolumeState` for `setVolumes`
- `device` — `Device`, `Config`, `Lighting`, `TextureStats`, `prepareSceneTextures`, `Hud`, `RenderTarget`, `FrameStats`
- `render` — `Perspective`, `Ray`, `Scene`, `Material`, `ViewInput`, `Format`, `CompressionSupport`, `MeshBuilder`, `raycast`
- `cameras` — `camera::Director`, `Orbit`, `Subject`, `Fly`, `State`, `Lens`, `look()`, `from()`, `Film`, `Shot`, `Key`, `Rail` · `input` — `input::Actions`, `Action`, `State::pressed`, `stick`, `look`, `Devices`, `Settings`, `Key`, `Mouse`, `Pad`, `Touch`, `chord`, `prompt`, `rumble`
- `lights` — `lights::Light`, `shadows::Options`, `shadows::sunSplits`, `materials::Environment`, `bakeEnvironment`
- `animation` — `Rig`, `Player`, `Graph`, `Animator` (blend spaces, transitions, IK, look-at, root motion), `attachment()`
- `text` — `Fonts`, `Style`, `Layout`, `text::draw` · `sound` — `sound::Mixer`, `Voice`, `Group`, `Play` · `assets` — `loadScene`, `CancelScope`, background `Stream<T>`, `Source`, `sceneDecoder`
- `gameplay` — fixed-topology pooled `game::World`, `game::Style`, BVH `game::Picker` · `debug` — `render::Profiler`, `Zone`, `ProfilePanel`, `DebugDraw` · `save` — `save::Store`, `Parts`, `Facts`, `Settings`, `Fields`, `Value`, `changes` · `navigation` — `navigation::Map`, `Crowd`, `Path`, `LevelGround`, `meshOf`

**Compiled recipes (`.raysynapse/recipes/` — fetch any with `./dev docs <name>`):**
- Scene & animation: `place-a-model`, `pickup`, `move-each-frame`, `play-and-blend-clips`, `animation-graph`, `attach-to-hand`, `living-face`, `talk-to-the-player`, `swing-a-ponytail`, `load-unload-level`, `load-a-level`, `drop-and-hear`, `walk-the-level`, `fall-and-rise`, `drive-a-car`, `break-a-wall`, `guards-and-chase`, `people-with-errands`, `lift-between-floors`, `world-in-parts`, `birds-over-a-town`, `float-and-swim`, `rewind-time`
- Lighting & materials: `add-and-move-light`, `campfire`, `day-and-night`, `custom-surface-shader`, `clear-water`, `leave-marks`, `change-material-runtime`, `car-paint`, `skin`, `eyes`, `hair`, `sun-shadow-cascades`, `automatic-exposure`, `hdr-display`, `upscaling`, `compressed-textures`
- HUD, input, cameras & sound: `text-and-counter`, `write-in-any-script`, `picture-on-screen`, `input-key-pad-touch`, `choose-controls`, `settings-that-stay`, `save-and-continue`, `pick-under-pointer`, `second-camera-monitor`, `follow-camera`, `keep-everyone-in-view`, `cutscene`, `film-from-blender`, `change-quality-slow-device`, `loading-state`, `find-slow-frames`, `tune-while-playing`, `report-error-to-player`, `save-screenshot`, `play-a-sound`, `place-a-sound`, `duck-the-music`, `many-shots`, `echo-and-walls`, `music-with-danger`, `steps-and-engine`, `show-the-sounds`
<!-- raysynapse:digest:end -->
<!-- raysynapse:managed:end -->

# AGENTS.md: Capy: Aerial Commandos

`docs/canon.md` is what the owner has declared true and wins over everything; README.md is the spec; `docs/research.md` is the evidence behind it. The engine is RaySynapse 0.1.0-alpha.13 through the fork `creditunionfruitfly/raysynapse`, branch `aerialcommandos`, pinned in `raysynapse.json`. RaySynapse's own agent notes stand above this section and teach the `./dev` loop; where they and this file differ, this file wins.

## Start here

1. **Role:** take it from the task's `Role:` line. None given means **Master**.
2. **Read only** this file, the README sections the task names and the files it lists. Ask `./dev docs <topic>` before calling the engine; the installed guides beat memory.
3. **Build and look.** After a change run the CPU tests, `pnpm check` and, where a graphics card exists, `./dev check --json`; then open the picture it took and fix the worst thing in it.
4. **Ship** on a branch with the pull request template. The Master merges; nobody merges their own work.

## Golden rules

1. **Accuracy first.** Every constant lives in `data/` with a `_source`: a page, a measurement, or "design value". No guessed facts in code.
2. **Two players, one codebase.** Every change builds for Windows and the browser. No WebGL. An effect that needs one player ships with its fallback.
3. **The engine boundary.** RaySynapse changes only on the fork's branch, by the Engine Engineer, as generic patches with tests on both players and an entry in `docs/engine/patches.md`. Leave the starter's `host/` unedited. Never put game content in the fork, and never upgrade the pin without an ADR.
4. **The simulation stands alone.** `src/sim/` includes no engine, network or clock header, runs 60 fixed ticks a second, and never hears back from graphics, sound or camera.
5. **The host decides.** Clients send inputs, never results. Validate every message; follow `docs/MULTIPLAYER-NETWORKING.md`.
6. **Canon and content rules.** Build on `docs/canon.md`; only the owner changes the owner's words in it. README's "Content rules" bind every asset, line and prompt: comedy without harm, landmarks never targets, respect at the Sunshine Skyway, nothing that recalls a real event.
7. **Original only.** No real jet, brand, insignia, film, song or game; "After Burner" never appears in product text.
8. **Rights.** Every asset has a `.prov.yaml`. Allowed: original work, CC0, U.S. public data, generated images and sound, and NVIDIA SimReady (CC BY 4.0, with its line in `CREDITS.md`). Nothing share-alike. Nothing recorded from ChatGPT's voice mode.
9. **Quality is judged by eye, ear and frame time,** never by a content count. Name the reference, compare, measure.
10. **Comfort.** Every camera effect has a slider to zero, nothing flashes more than three times a second, captions stay complete, and color is never the only signal.
11. **Main is always live.** Small pull requests, one role each, tests with code; unfinished work behind `data/flags.json`. A red `main` blocks everything but its fix.
12. **Ask the owner** before anything that costs money, creates an account, deploys the room directory, turns on TURN, or changes who can see something. Secrets stay in CI and provider storage.

## Roles

```yaml
# Path ownership drives the sign-off checklist. The most specific path wins, so the Master has whatever nobody else names.
# "/*" is root files.
roles:
  master: { owns: ["/*", ".github/**", "data/*.json", "docs/**", "tools/**", "tests/**"] }
  engine: { owns: ["src/platform/**", "src/film/**", "docs/engine/**", "tools/engine/**", "host/**"] }
  rendering: { owns: ["raster.hpp", "looks.hpp", "skies.hpp", "src/render/**", "shaders/**", "data/skies/**", "data/presets.json"] }
  gameplay: { owns: ["main.cpp", "actions.hpp", "src/sim/**", "src/game/**", "src/ui/**", "data/flight/**", "data/missions/**", "data/input.json", "data/weapons.json", "data/ai.json", "data/gags.json", "tests/sim/**", "tests/replay/**"] }
  network: { owns: ["src/net/**", "services/**", "tests/net/**"] }
  character: { owns: ["art/**", "tools/art/**", "src/art/**", "models/**", "moves.hpp"] }
  world: { owns: ["art/theaters/**", "art/map/**", "theaters/**", "levels/**", "src/world/**", "data/pois.json", "data/sea/**", "tools/map/**", "tools/sea/**", "docs/references/**", "tests/world/**", "tests/flights/**"] }
  cinematics: { owns: ["film/**", "views.hpp", "src/camera/**", "data/cameras.json", "docs/opening-film.md", "docs/meanwhile-in-the-keys.md"] }
  sound: { owns: ["audio/**", "sounds/**", "theaters/*/sounds/**", "src/sound/**", "data/mix.json", "tools/audio/**", "docs/sound-bible.md"] }
shared:
  - { path: "raysynapse.json", approvers: [master, engine] }
  - { path: "CMakeLists.txt", approvers: [master, engine] }
  - { path: ".github/workflows/**", approvers: [master, engine] }
  - { path: "data/strings.json", approvers: [gameplay, sound, master] }
  - { path: "data/missions/**", approvers: [gameplay, world, cinematics] }
  - { path: "data/gags.json", approvers: [gameplay, character, sound] }
  - { path: "src/net/authority/**", approvers: [network, gameplay] }
  - { path: "src/world/sea*", approvers: [world, rendering, gameplay] }
  - { path: "docs/MULTIPLAYER-NETWORKING.md", approvers: [master, network] }
```

**Master.** Plans sprints and tasks, reviews, merges, releases, guards scope and the content rules; owns CI, provenance and data that no one else owns. Runs the evening check on both players. Its own pull requests are merged by the Engine Engineer.

**Engine Engineer.** The fork, the pin and README's four patches; keyboard capture, Sticky Keys, downloads and the film player. Done when the patch's tests and RaySynapse's own pass, both players build, and the patch log is current.

**Rendering Engineer.** Presets, MSAA, sun and sky, water, effects, photo mode, and the look of the path tracer. Done when both players draw the change, `./dev measure` shows its cost, and pictures of every preset are in the pull request.

**Flight and Gameplay Engineer.** Flight model, Sim and Easy, weapons, vessels, pilots, missions, HUD, input, saves, and the moments when Commando takes his vitamins. Done when `tests/sim` and the replays pass and the change was flown in both modes.

**Network Engineer.** Protocol, transports, host authority, prediction, lobby, the room directory. Works on local emulation until the owner approves a deployment. Done when bad-network tests pass and measurements are in `docs/perf/`.

**Character and Vehicle Artist.** Capybaras, jets, vessels and weapons in Blender: models, groom, rigs, face shapes, animation, and Commando's bottle and gulp as the canon times them. Done when the importer is clean, controls carry the README's names, and five look-dev pictures stand beside the references.

**World Artist.** The map pipeline, theaters, sea floor, props, dossiers. No theater starts without its dossier. From M6 onward, give trees, buildings and other scenery detailed meshes and texture maps. Follow [Addendum C](docs/canon.md#addendum-c-scenery-at-flight-altitude) and the [approach review](docs/references/approaches.md#detail-in-motion) on climbs and descents at high altitude, middle distance and near the ground. Review cloud and mist effects with the Rendering Engineer. Study the skydive and space station drop only through the owner’s [HoldMyHand Git repository](https://github.com/creditunionfruitfly/holdmyhand). Done when `pnpm check` passes, borders match and a scripted flight shows no hole.

**Cinematics Director.** Both films (*Bath Time's Over* and *Meanwhile, in the Florida Keys…*), mission scenes, dolly rails, flight cameras, the pilot picture, captions' timing. Done when scenes skip cleanly, no rig causes a guessed cut, and the two film sheets are current.

**Sound Director.** Every sound in the game: foley, ambience, the nine voices, the score, the mix and the rattle of Commando's bottle, the game's signature, made with ChatGPT's sound generator inside Codex and directed from `docs/sound-bible.md`. Generates at least three takes a cue, keeps one or none, logs the prompt. If it cannot hear, it measures, and the owner picks on the audition page (`pnpm sound:audition`). Has the last word on what the player hears, and on silence. Done when `pnpm sound:check` passes, every spoken line has a caption, and a recording of the sound in play is in the pull request.

## Daily sprint flow

- **Morning:** the Master writes `docs/sprints/S<n>.md`: each role's tasks with files and an acceptance command.
- **Day:** merge small, behind flags; the live build shows the sprint in progress.
- **Evening:** the Master plays both builds, records the review, and moves unfinished tasks by name.
- **Gate:** a milestone closes when its exit check in README passes, then `v0.<n>.0` freezes `/m<n>/`.

## Bootstrap (Day 1, Milestone 0)

- [ ] **Owner:** README's "Owner set-up".
- [ ] **Master (lands first):** the fork's branch at `d7ee618`, the project from `./dev new`, layout, data seeds, checks, CI, Pages, ADR 0001, `S1.md`.
- [ ] **Engine:** keyboard capture and Sticky Keys behind `src/platform/`, the capability overlay, the patch log.
- [ ] **Gameplay:** `src/sim/` with frames, atmosphere, the NASA model and its trim test; Easy mode on a gray jet; every key wired to a visible effect.
- [ ] **Rendering:** the five presets as rows, open sky over a flat sea, the MSAA switch.
- [ ] **Network:** message formats and their tests; the room directory on local emulation.
- [ ] **Character:** export conventions, a gray Tangent with every named control moving.
- [ ] **World:** `src/world/geo.cpp` with its test, the Tampa Bay dossier, a gray Fort Loofah.
- [ ] **Cinematics:** the chase and cockpit rigs with the uneven-frame test; the film's eight cameras in gray.
- [ ] **Sound:** proof that the generator works in this Codex plan, the bottle's rattle, the Tangent's idle and flight loops, `pnpm sound:check`.
- [ ] **Master:** tag `v0.0.0` when README's M0 exit check passes.

## Commands

README's "Getting started" lists them all. Daily: `./dev`, `./dev --web`, `./dev check --all --json`, `./dev shot`, `./dev measure`, `ctest --preset cpu`, `pnpm check`, `pnpm sound:check`, `pnpm rooms`, `pnpm play`.

## Definition of done

- [ ] The acceptance command passes; CI is green; owners of every touched path signed off
- [ ] Played on both players, or the pull request says which one and why
- [ ] Pictures or a recording attached for anything seen or heard; frame time for anything drawn
- [ ] New constants have a source, new assets a `.prov.yaml`, new lines a caption
- [ ] Content rules and comfort settings still hold
