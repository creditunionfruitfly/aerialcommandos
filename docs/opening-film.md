# The opening film: *Bath Time's Over*

Owner: Cinematics Director. Sound: Sound Director. This file is the shot list, the script and the delivery sheet. The README's [content rules](../README.md#content-rules) apply to every frame.

**In one line:** a capybara with exactly one ambition, to stay in the bath, is drafted.

**Format:** 90 seconds, 24 frames a second, 2,160 frames, 16:9, 3840 × 2160 master, 1920 × 1080 delivery.

**Why it opens in a hot spring:** Japan's Izu Shaboten Zoo has run hot-spring baths for its capybaras [since 1982](https://en.wikipedia.org/wiki/Yuzu_bath), with yuzu, a citrus fruit, floating beside them. The hero's first name comes from it. He becomes Commando only in his first briefing ([canon](canon.md#1-commandos-vitamin-c-habit)). The spring in the film is invented and belongs to no real place.

## Shots

| # | Time | Frames | Blender camera | Picture | Lens and move | Light |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0:00 to 0:12 | 1 to 288 | `F01_Steam` | Steam over dark water. An orange glides into view: it is balanced on a capybara's head. He breathes. It does not move | 85 mm, f/2.8, dolly in at water level, 1.5 m in 12 s | Moon behind the steam, one paper lantern |
| 2 | 0:12 to 0:20 | 289 to 480 | `F02_Eye` | His eye, half closed. Beads of steam on the whiskers | 100 mm macro, f/2.8, focus from whisker to eye | Lantern catchlight |
| 3 | 0:20 to 0:30 | 481 to 720 | `F03_Boots` | Boots stop at the pool's edge. Up past wet stone, camouflage and ribbons to Colonel Marmalade, standing upright | 35 mm, f/4, tilt up from the ground | Flashlight beam through steam |
| 4 | 0:30 to 0:42 | 721 to 1008 | `F04_Two` | Colonel and cadet in profile. The line. The pause. The orange rolls off | 50 mm, f/4, slow push; a 2 s insert of the orange sinking | Lantern and moon |
| 5 | 0:42 to 0:58 | 1009 to 1392 | `F05_Grove`, `F05_Bus` | Night rain in a citrus grove. Recruits shuffle onto old buses, each with a towel and one orange. Yuzu also hugs a small amber bottle, which rattles once | Crane down 6 m on 28 mm, then a sideways dolly along the bus on 40 mm | Headlights, wet leaves |
| 6 | 0:58 to 1:10 | 1393 to 1680 | `F06_Causeway` | The convoy crosses a causeway at sunrise. Sleepy faces at the windows, one orange per dashboard | 200 mm, a fly-by that overtakes the last bus | Sun at 3° over flat water |
| 7 | 1:10 to 1:20 | 1681 to 1920 | `F07_Barracks` | Fort Loofah: bunks with folded towels, a whistle, a very uneven line | 24 mm, a rail down the aisle | Morning through high windows |
| 8 | 1:20 to 1:30 | 1921 to 2160 | `F08_Hangar`, `F08_Title` | Hangar doors part on jets loaded with carrots. Afterburner. Title | 20 mm low dolly, then locked | Doors open on full daylight |

## Script

| Time | Who | Line | Caption |
| --- | --- | --- | --- |
| 0:04 | Yuzu | *(a long, contented purr)* | [purring] |
| 0:21 | — | *(boots on wet stone; the music stops)* | [footsteps] |
| 0:31 | Marmalade | "Cadet Yuzu." | Cadet Yuzu. |
| 0:34 | Marmalade | "Bath time's over." | Bath time's over. |
| 0:37 | Yuzu | "...Five more minutes." | ...Five more minutes. |
| 0:40 | — | *(plop)* | [plop] |
| 1:12 | Honeybell, over the loudspeaker | "Towels on the left. Oranges on the right. Dignity, at the door." | Towels on the left. Oranges on the right. Dignity, at the door. |
| 1:27 | — | *(title chord)* | CAPY: AERIAL COMMANDOS |

## Tone

- **Played straight.** The film is lit, framed and scored like a war epic. Nobody in it knows it is funny.
- **The bus ride is the first day of summer camp.** Recruits are grumpy, damp and there by choice. No guards, fences, weapons, crying or fear, and no crowd shot that could be mistaken for a real event.
- **No real marks.** Buses, uniforms, ribbons and signs are invented.

## Sound

| Shot | Foley and ambience | Music |
| --- | --- | --- |
| 1 to 2 | Drips, a low wind, water against stone, breath, the purr | One soft bass note, then the four-note bath motif on a muted marimba |
| 3 | Boots, leather, a flashlight click | Stops dead on the first boot |
| 4 | The orange rolling on wet fur, the plop, an echo three sizes too large | None |
| 5 | Rain on leaves and a tin roof, diesel idle, air brakes, wet feet on steps, and once, clearly, the bottle's rattle: short, short, long. Nobody explains it | A snare enters alone, then low brass |
| 6 | Tires on expansion joints, gulls | The motif as a march, strings and surf guitar |
| 7 | Whistle, bunk springs, forty paws failing to stop together, then the rattle, alone | March with a drill cadence |
| 8 | Door motors, turbines rising, afterburner | Full theme, one chord on the title, one marimba drop after it |

Cue names, prompts and file names are in [the sound bible](sound-bible.md).

## How it is made

1. **Previsualize (Milestone 1).** Build all eight shots in `film/bath-times-over.blend` with gray models. Bind each camera to a timeline marker and export the level; RaySynapse reads the cameras as [film shots](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/film-shots.md). One Blender camera makes one shot, so shots 5 and 8 have two. Record with `./dev shot --input film/record.json`.
2. **Lock the cut (Milestone 2).** The Sound Director scores the recording. After the Master approves it, no shot changes length.
3. **Dress and light (Milestones 3 to 5).** Swap in the final characters and sets. Fur becomes strands with the [Principled Hair shader](https://docs.blender.org/manual/en/3.4/render/shader_nodes/shader/hair_principled.html); its melanin inputs set the reddish brown, checked against the dossier's photographs. Steam is a volume lit from behind. Water in shot 1 is a simulated surface with real thickness.
4. **Render (Milestone 5).** Cycles, on a machine the owner names. Render every tenth frame first and approve those stills. Write 16-bit half-float OpenEXR with albedo, normal and motion passes, so denoising and grading never need a second render. Frames stay outside Git; `film/manifest.json` records their checksums and place.
5. **Finish (Milestone 6).** Grade to match the engine's Cinematic preset, so shot 8 can hand over to the hangar menu without a jump. Lay in the final mix.
6. **Deliver.** From the finished master:

```bash
ffmpeg -framerate 24 -i master/%05d.png -i mix/bath-times-over.wav \
  -vf scale=1920:1080:flags=lanczos -c:v libx264 -profile:v high -level 4.1 \
  -pix_fmt yuv420p -color_primaries bt709 -color_trc bt709 -colorspace bt709 \
  -crf 17 -preset slow -c:a aac -b:a 256k -ar 48000 -movflags +faststart \
  film/out/bath-times-over.mp4
```

## Screening the playtest cut

The [playtest screening report](perf/M3-screening.md) links the 1080p film, ten camera stills and the three complete post-production scans. The owner moved the full animated opening into the first Florida playtest. The [production guide](art/cinema.md) records the Blender sets, paired camera plates and optical passes. Grade the final daylight shot against the first live briefing in both Cinematic and Auto. Keep the locked 24 fps camera timeline and the 48 kHz stereo mix.

After approving the complete 90-second movie and updating the [release record](../data/film-release.json), run `python3 tools/film/screening.py` for a local QuickTime copy in `builds/film/`. It keeps the game's picture and sound intact and adds an English caption track. It checks the compressed streams, duration and all caption times and text before saving the file.

The game uses the MP4 and separate WebVTT captions below. `node tools/qa/opening.mjs` screens a packaged browser build all the way to the runway. Pass the name of the Mac build as the argument to test the app. The campaign test separately checks hold-to-skip. Listen to the full mix as well as checking the counters.

## Files

| File | Holds |
| --- | --- |
| `film/bath-times-over.blend` | Cameras, sets, timing |
| `film/record.json` | The input script that records the previsualization |
| `film/storyboard/` | One frame per shot, with notes |
| `film/out/bath-times-over.mp4` | The delivery, in Git LFS |
| `film/out/bath-times-over.en.vtt` | Captions, timed to the script above |
| `film/manifest.json` | Checksums of masters, render settings, Blender version |

## Done when

- [ ] The film plays from a cold start in both builds, with captions, sound and a skip after one held second
- [ ] If decoding fails, New Campaign goes to the live briefing and a screening returns to Extras. Only developer recordings show the gray cut.
- [ ] No frame breaks a content rule, checked by two roles other than the Cinematics Director
- [ ] The first game frame after the film matches its last frame in color and brightness
- [x] The [finished-file check](perf/M3-screening.md#screening) found no flashes above the area and frequency thresholds in either decode.
