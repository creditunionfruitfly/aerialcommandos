# The mid-campaign film: *Meanwhile, in the Florida Keys…*

Owner: Cinematics Director. Sound: Sound Director. The script and the picture are the game owner's ([canon](canon.md#2-meanwhile-in-the-florida-keys)) and stay as they are; shots, timing and sound below are the team's. The README's [content rules](../README.md#content-rules) apply to every frame.

**In one line:** Florida is under siege, and one capybara just wants something else to be on.

**Format:** 44 seconds, 24 frames a second, 1,056 frames, 16:9, 3840 × 2160 master, 1920 × 1080 delivery.

**Where it plays:** between mission 6, *Pier Pressure*, and mission 7, *Neon Peel*. Mission 6 ends on a sunset in Naples. The film opens on the same evening's sun in the Keys and ends in black, and mission 7 begins at night.

**What it plants:** with CapyX grounded, nobody is watching the Space Coast. That is how the armada's grapefruit rocket gets as far as it does in mission 10.

## Shots

| # | Time | Frames | Blender camera | Picture | Lens and move | Light |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0:00 to 0:05 | 1 to 120 | `K01_Keys` | Sunset over mangroves and a leaning dock. A rusty trailer on stilts, one window flickering blue. Title: *Meanwhile, in the Florida Keys…* | 35 mm, slow dolly in over the water | Sun at 2° |
| 2 | 0:05 to 0:12 | 121 to 288 | `K02_Screen` | An old television fills the frame: LIVE, a rocket falling back onto its pad, *CapyX LAUNCH FAILS*. The camera backs away past a stuffed alligator, a conch and a palm-tree snow globe | 50 mm, dolly out 1.2 m | The screen itself |
| 3 | 0:12 to 0:20 | 289 to 480 | `K03_Room` | The owner's picture. Television on the left, with the General, the launch picture beside him and *SIEGE OF FLORIDA* below; sunset through broken blinds; the viewer in his taped recliner, remote outstretched | 28 mm, locked | Low sun through the blinds against blue screen light |
| 4 | 0:20 to 0:28 | 481 to 672 | `K04_Carton` | His face and the carton at his mouth. The shadow of the ceiling fan passes. The carton slowly collapses. He does not blink | 85 mm, slow push | Screen flicker, warm rim from the window |
| 5 | 0:28 to 0:31 | 673 to 744 | `K05_Remote` | A claw finds the button | 100 mm macro, locked | Warm rim |
| 6 | 0:31 to 0:37 | 745 to 888 | `K06_Same` | Static. Another network in other colors, and the same General in the middle of a sentence | 50 mm, locked | The screen itself |
| 7 | 0:37 to 0:44 | 889 to 1056 | `K07_Sigh` | The room again. The remote sinks by the width of a paw. He sighs. Cut to black at 0:42, and the fan rattles on in the dark | 28 mm, locked | The sun a little lower |

## Script

| Time | Who | Line | Caption |
| --- | --- | --- | --- |
| 0:01 | — | *(title)* | MEANWHILE, IN THE FLORIDA KEYS… |
| 0:06 | News anchor | "Following this morning's catastrophic CapyX launch failure, we go live to Citrus Command." | The same words |
| 0:13 | General | "The siege of Florida continues. We are asking every able-bodied capybara to do his part." | The same words |
| 0:20 | — | *(the ceiling fan rattles)* | [ceiling fan rattles] |
| 0:22 | — | *(the carton collapses)* | [carton slowly collapses] |
| 0:29 | — | *(a button)* | [click] |
| 0:32 | General | "…on every major television network until further notice." | The same words |
| 0:39 | The viewer | *(a sigh)* | [sighs] |

## The room and who is in it

- **The viewer** is very large and very bored: half-closed eyes, a torn undershirt, gray shorts. The joke is his boredom, never his size.
- **The General** speaks for Citrus Command on every channel. Peaked cap with a gold citrus wreath, ribbons for unspecified events, three microphones. All his insignia are invented.
- **The news anchor** is a voice.
- **CapyX** is an invented company with its own wordmark and rocket, neither modeled on a real one. The rocket carries no crew, and the small print on the screen says so. It falls back onto its pad and never breaks up in the sky, and no frame copies footage of a real accident.
- **The trailer** follows the picture: wood panels, rust, blinds with missing slats, a framed print of palms, a fishing net, tape on the recliner, a palm mug, a crushed soda can, a plate that has been there a while.
- **Two fans.** The script has a ceiling fan and the picture a box fan. The ceiling fan turns, rattles and throws the shadow. The box fan has given up.

## Owner decisions

On 30 December 2026 the owner kept the lit cigarettes from the reference and chose **Citrus Command** for the fictional broadcast. Keep the cigarettes in the ashtray. Their smoke catches the sunset through the broken blinds. The anchor, captions and broadcast graphics must agree on the new name.

## Sound

| Shot | Foley and ambience | Music |
| --- | --- | --- |
| 1 | Frogs, water under the dock, a distant outboard, a television through a thin wall | None |
| 2 | Tube hum, a tired speaker | A four-second news fanfare, invented, from the television |
| 3 | The General through the same speaker, the ceiling fan | None |
| 4 | Suction, cardboard folding in three stages, a last gurgle | None |
| 5 | One click | None |
| 6 | Static, then the General, not even a breath later | None |
| 7 | Recliner springs, one long sigh through the nose, then two seconds of fan in the dark | None |

**The fan must not be mistaken for the vitamin bottle.** It is slow, loose sheet metal with one knock a turn, and it never falls into the bottle's short, short, long.

## How it is made

The steps are those of [the opening film](opening-film.md#how-it-is-made), with four differences.

1. **The television is a film inside the film.** Both newscasts are finished first, in 4:3, and then shown on curved glass with scan lines and glow. In the engine's previsualization the set shows [a second camera](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/display.md).
2. **The carton** is a cloth simulation with falling inner pressure and three key folds.
3. **The smoke** is a thin volume in the light of the blinds.
4. **The schedule.** M6 includes direction, animation, Cycles rendering, post-production, dialogue, score and foley. Keep the completed film available for review, with its story premiere between missions 6 and 7.

The delivery command is the opening film's with the other names. In the browser the file loads during mission 6 and never joins the first download.

### Rehearse the cut

After the CPU and web builds, run the clip through RaySynapse's two camera directors. The test reads the seven exported lenses at the centre of every film frame and checks the edit against the shot sheet. The television has its own 4:3 camera. CI runs this without video or a graphics device.

```sh
cmake -S tests/camera -B out/camera -DCMAKE_BUILD_TYPE=Release
cmake --build out/camera --config Release
ctest --test-dir out/camera -C Release -R keys_directors
```

For picture review, use the LFS source scenes and Blender. The optional step exports only evaluated grey geometry at the nine review poses. RaySynapse picks both views into a contact sequence, including the news camera seen through curved glass. The grey pass omits station graphics, textures, fur and lens effects. Compare the room at frame 385 to the reference above before committing to the long render.

```sh
blender -b --factory-startup --python-exit-code 1 -P tests/camera/keys.py -- "$PWD" builds/film/grey
out/camera/keys-previs builds/film/grey
```

## Files

| File | Holds |
| --- | --- |
| `film/meanwhile-in-the-keys.blend` | Cameras, set, timing and character animation |
| `film/tv/` | The two newscasts |
| `film/out/meanwhile-in-the-keys.mp4` | The delivery, in Git LFS |
| `film/out/meanwhile-in-the-keys.en.vtt` | Captions, timed to the script above |

## Done when

- [ ] Every spoken word matches the owner's script
- [ ] The frame at 0:16 stands beside the owner's picture with television, window, recliner and remote in the same places
- [ ] It plays once between missions 6 and 7, skips after one held second, and stays available under Extras
- [ ] A flash check finds no more than three flashes in any second, static and channel change included
- [x] The owner confirmed both production choices
