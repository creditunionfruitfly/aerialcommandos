# Kickstart prompts: Day 1

Two prompts start the project. Paste the first into Codex with the contents of `aerialcommandos-docs.zip` in the workspace. Paste the second into a Codex task on the plan that has ChatGPT's sound generator, once the first has landed.

Both repositories exist: `creditunionfruitfly/aerialcommandos`, still empty, and the RaySynapse fork `creditunionfruitfly/raysynapse`. README's "Owner set-up" lists what else the owner prepares.

## Prompt 1: Master

```text
Role: Master
Task: S1-0, build the Day 1 baseline for Capy: Aerial Commandos

Context
- You are the Master for creditunionfruitfly/aerialcommandos, a comic air-combat game in C++23 on RaySynapse 0.1.0-alpha.13, for Windows (Direct3D 12) and the browser (WebGPU).
- docs/canon.md is what the owner has declared true and wins over every other file. The spec is README.md, roles and rules are AGENTS.md, the evidence is docs/research.md. Read AGENTS.md first, then docs/canon.md, then README sections "Flight model", "Rendering on RaySynapse", "Architecture", "Repository layout", "Getting started", "Playtest builds and CI/CD" and "Milestones".
- The game grows out of RaySynapse's starter project. Do not write a window, input, sound or packaging layer: the starter has them, and its ./dev commands build, play, measure and package both players.
- Your baseline is a walking skeleton: the smallest version of each Milestone 0 system that builds for both players, so tests, CI and Pages are proven end to end. The other roles replace its parts later today. Keep every part small and in the folder README gives it.
- This environment probably has no graphics card. There ./dev build, ./dev package, ./dev doctor and ./dev docs work, and ./dev check and ./dev shot stop with RS-RUN-SOFTWARE-ADAPTER. That is expected; say so in the report and do not work around it.

Steps
1. Fork branch. In creditunionfruitfly/raysynapse create the branch aerialcommandos at d7ee6189762ca53216cab1b38fe67cad9411c189, the commit of tag v0.1.0-alpha.13 in georgevibing/raysynapse, and push it. Verify the hash after fetching the tag. Change nothing else in the fork, and leave its holdmyhand branch alone.
2. Generate the project. From a checkout of that branch run ./dev new ../aerialcommandos-new. The command refuses a folder that is not empty, so generate beside the repository and copy the result in. Do not commit raysynapse.local.json. Set raysynapse.json: "title": "Capy Aerial Commandos", "id": "aerialcommandos", renderer.repository = https://github.com/creditunionfruitfly/raysynapse.git, renderer.revision = the full hash from step 1.
3. Documents and seeds. Add README.md, docs/ and data/ from the workspace. For AGENTS.md keep the generated managed block (raysynapse:managed:start to :end) at the top and put the supplied AGENTS.md under it, in place of the template's "Project notes" text. Keep CLAUDE.md and RAYSYNAPSE.md as generated. Replace the starter's own README.md with the supplied one.
4. Layout. Create the folders in README "Repository layout" that Day 1 needs. .gitattributes: keep the starter's lines and route .blend, .glb, .usd, .usdz, .png, .jpg, .exr, .wav, .ogg, .mp3, .mp4, .tile and .pack to Git LFS, except under docs/, so that the owner's pictures open in every clone. .gitignore: keep the starter's lines and add art/map/raw/, film frames and .env files.
5. Build. In CMakeLists.txt turn on ENGINE_BUILD_PHYSICS and ENGINE_BUILD_NAVIGATION beside the modules the starter enables, set GAME_UPSCALING and GAME_STREAM_MODELS to ON, and add the sources under src/. Add CMakePresets.json with one preset, cpu: it builds src/sim, src/net/protocol and tests/ with GLM only, with no engine device module, on Linux, macOS and Windows. Warnings are errors in src/ and tests/.
6. Walking skeleton.
   - src/sim: state and input structs, a step function at 60 ticks a second, and a stand-in flight rule (speed, heading, climb, bank) behind the interface that the real model will use. No engine headers.
   - main.cpp: read inputs in fixed steps (player.step), step the simulation, interpolate, draw. The starter's robot, yard and looks go; keep its fonts and HUD.
   - actions.hpp: every action in data/input.json with its keys and pads. Each one changes something visible on the HUD, even if only its name lights up.
   - A gray jet made of primitives with MeshBuilder, a flat sea at height 0, the open sky at Fort Loofah (26.95 N, 80.80 W) on a clear morning, and a chase camera offered to the camera director with the same elapsed time that moved the jet.
   - The HUD shows speed, height, heading, throttle and the build's commit.
7. Data. Keep the supplied input.json, pois.json, campaign.json, gags.json and flight/aero.json unchanged. Add small seeds for weapons, ai, cameras, presets, mix, strings, flags, hosting and blocked-words with values from README, each with a "_source".
8. Tests in tests/: the step function is deterministic for one recorded input list; every action in data/input.json exists in actions.hpp and the other way round; every mission's theater and points exist in data/pois.json; every mission named in campaign.json's interludes and in gags.json exists. Add tests/flights/loofah.json, a 20-second input script for ./dev shot; ./dev docs agent-json has the format.
9. Tools. package.json with "packageManager": "pnpm@12.29.0", Node 24 in "engines", and every script in README "Getting started". A script whose owner builds it later (art, map, sound:check, sound:audition, rooms, rooms:test, play) starts as a stub that prints "not implemented yet" and exits 0. pnpm check runs, for real: JSON validity and "_source" fields, provenance sidecars and the license list, the patch log against the fork's commits after d7ee618, relative links in Markdown, blocked words, and the pull request template generated from AGENTS.md's roles.
10. CI. ci.yml, pages.yml and release.yml exactly as README "Playtest builds and CI/CD" describes, every action pinned to a full commit hash. Install Emscripten 7.0.5 the way RaySynapse's .github/workflows/pages.yml does at the pinned commit, cache .raysynapse/ and the Basis Universal files, and fetch only the LFS paths the build imports. The web job serves dist/web from /aerialcommandos/ with Playwright's Chromium and passes when no request fails and the page shows either the game or the engine's explanation that WebGPU is missing.
11. Documents. docs/decisions/0001-raysynapse-fork.md (why a pinned fork, the patch rules, how to upgrade), docs/engine/patches.md with a header and no entries, docs/perf/machines.md as a form for the owner, CREDITS.md with its headings, and docs/sprints/S1.md with every role's Day 1 tasks from AGENTS.md "Bootstrap", each with files and an acceptance command.
12. Verify from a clean clone: pnpm install --frozen-lockfile; ctest --preset cpu; pnpm check; ./dev package --web --pinned. The Windows package is verified by CI if this environment is not Windows.
13. Ship. Push main. When ci.yml and pages.yml are green and the live page answers, ask the owner to open it and to run ./dev check --all --json on the Windows PC (pnpm play is still a stub). After both succeed, tag v0.0.0.

Rules
- Follow AGENTS.md. No guessed facts, no borrowed names or marks, content rules everywhere.
- Do not edit host/ or anything inside .raysynapse/.
- Create no account, deploy no service, turn on nothing that can cost money.
- One commit per step, Conventional Commit titles.
- If a repository is missing or you cannot push, finish step 12 and write aerialcommandos-d1.bundle with git bundle create aerialcommandos-d1.bundle --all.

Report
- The commits, the fork branch's hash, the live address, test and check results, what the environment could not run, and anything that differs from README with the reason.
```

## Prompt 2: Sound Director

```text
Role: Sound Director
Task: S1-9, prove the sound pipeline for Capy: Aerial Commandos

Context
- You own every sound in the game. Read AGENTS.md, then docs/canon.md, then docs/sound-bible.md in full, then README "Sound".
- Sounds are made with ChatGPT's sound generator inside this task. If it is not available here, stop and tell the owner which plan and app it needs. Do not substitute another tool, a sample library or ChatGPT's voice mode.

Steps
1. Generate three takes each of: fx_vitamins_rattle_full_01 and fx_vitamins_rattle_empty_01 (the game's signature, so they come first), loop_tangent_idle, loop_tangent_flight, fx_orange_burst_01, one spoken scene for Commando with the lines m01.brief.03, m01.first_hit.01 and call.juiced, and Satsuma's call.vitamins.01, using the prompts and voice cards in docs/sound-bible.md.
2. Note what the generator really delivers: file type, sample rate, channels, length, and whether loops repeat without a click. Write it into docs/sound-bible.md under "The tool".
3. Judge the takes by ear. If you cannot hear them, measure length, loudness, clipping and loop ends, drop what fails, and build tools/audio/audition.mjs (pnpm sound:audition): a local page that plays the rest side by side, for the owner to choose from. Keep the best or none, and say in audio/log.md who chose and why.
4. Convert to the formats in the bible, name the files, write their .prov.yaml, and keep the untouched takes in audio/takes/.
5. Build tools/audio/check.mjs behind pnpm sound:check: names, formats, sample rate, loop ends, loudness, sidecars, and a caption for every spoken file.
6. Play the idle and flight loops from src/sound/ so that pitch and volume follow throttle and speed, with Doppler, and duck music under the spoken line. Play the rattle in its fixed rhythm over the flight loop and check that it cuts through.
7. Open a pull request with the takes list, the log and a 30-second recording from the game, or say that no graphics card was available to record it.

Report
- What the generator delivered, which takes were kept, usage limits you met, and one plain paragraph on whether Commando sounds like the same person in all three lines, or a note that the owner must judge it.
```
