# Capy: Aerial Commandos — Technical Research and Flight Plan

> Mirrored on 29 December 2026 from the live research document, [Capy: Aerial Commandos — Technical Research and Flight Plan](https://claude.ai/artifact/PPqKvcybrNRBpyxhDESq3u). The live document is the source of truth; this copy lets agents read it inside the repository.

## At a glance

Capy: Aerial Commandos can be built on RaySynapse 0.1.0-alpha.13 with four engine patches. The largest is full path tracing: the release has no path tracer, so this project adds one to its fork, on Windows.

Capybara pilots fly original jets over a true-scale Florida. They fire carrots and drop oranges on the inflatable warships of the Pith Armada, which has corked the state's hot springs. Nobody dies; everybody gets juiced.

| Decision | Choice | Why |
| --- | --- | --- |
| Engine | A fork of RaySynapse, pinned at `v0.1.0-alpha.13` | An alpha changes weekly; a pin keeps it still under the game |
| Builds | Direct3D 12 on Windows and WebGPU in the browser, from one C++ codebase | RaySynapse's two players |
| Path tracing | Photo mode first, then play, on Windows cards with DXR 1.1 | Browsers have no ray queries yet |
| 4x MSAA | A switch on every raster preset | The engine draws with one or four samples |
| Map | All of Florida in one coordinate system, detailed around the 14 points of interest | Key West to Britton Hill is 840 km, about an hour at 250 m/s |
| Flight | NASA's published aerodynamic model under a fly-by-wire layer; Easy mode adds assists to the same jet | One jet to tune, two ways to fly it |
| Multiplayer | The owner's networking spec, plus a Windows host for full 16-player rooms | A browser host with 15 guests is unproven |
| Sound | Generated in Codex with ChatGPT's sound generator, directed by one role | It has no API, but it runs where the agents run |

Three answers are needed from the owner before the first build:

- [x] Approve public-domain map data (USGS, NOAA, USDA) beside the CC0 assets in the brief
- [x] Confirm that the capybara in the opening shot balances an orange on his head (the brief says "an arm")
- [ ] Confirm the repository names `aerialcommandos` and `raysynapse` under `creditunionfruitfly`

Both repositories now exist on GitHub, and the game's is still empty. Two more answers are needed before the mid-campaign film is rendered. Tick what stays, or leave a comment to swap it:

- [ ] Keep the lit cigarettes in the Keys trailer (PEGI rates games that show tobacco use [16 or 18](https://www.pegi.info/what-do-the-labels-mean); a smoldering mosquito coil gives the same haze)
- [ ] Keep the name "Central Command" in the newscast (a real U.S. command has it, [with its headquarters in Tampa](https://www.centcom.mil/ABOUTUS/COMPONENT-COMMANDS); "Citrus Command" has the same rhythm)

## What the brief asks for, checked claim by claim

Six requests stand as written, seven are refined, two change and one needs proof on real networks.

| Request | Verdict | What the check found |
| --- | --- | --- |
| Fork RaySynapse at 0.1.0-alpha.13 | Stands | Tagged on 29 December 2026 at commit `d7ee618`, MIT license |
| New camera and dolly features | Stands | A camera director, film shots and a rail that works as a dolly track; Blender cameras import as shots |
| Full path tracing | Changed | Not in the release: its DXR mode stops after one bounce and refuses the open sky and live volumes. The fork adds a path tracer for Windows |
| Lighter render modes and 4x MSAA | Stands | Three tiers ship, and scenes draw with one or four samples. Upscaling needs one sample |
| Water with full reflections and transparency | Refined | Refraction, depth tint and screen reflections ship, plus one mirrored plane per view. Only the path tracer reflects everything |
| Volumetric smoke and explosions | Refined | Up to 16 live volumes on both players. Fire, glass and particles draw in front of clouds until a fork patch fixes it |
| Campaign across an entire Florida map | Refined | True scale works. Terrain must stream in tiles, because one terrain object holds all its heights in memory |
| 16-player co-op and 8v8 | Needs proof | The owner's spec is sound. A browser hosting 15 guests is untested, so rooms ship at the size that passes |
| Realistic controls from the diagram | Refined | Ctrl + W closes a browser tab, and Ctrl is throttle down. Fullscreen key capture and a second key fix it |
| Easy mode for arcade play | Stands | The same jet with assists; nothing in the engine stands in the way |
| Photo-real capybaras and jets from Blender | Stands | Fur, skin, eyes, 52 face shapes and speech-driven mouths ship in the engine |
| Pre-rendered opening film | Refined | RaySynapse plays no video, so each player's host code shows an MP4 |
| Sound from ChatGPT's generator | Refined | Real since 23 December 2026: effects, instrumental music and speech. It has no API and clones no voices |
| NVIDIA's asset collection | Refined | 3,285 USD props under CC BY 4.0, so every one used needs a credit line |
| Points-of-interest bundle | Changed | Coordinates are good, with one 31 km error. None of the 14 image links works |
| Comedic, no real-world events | Stands | Written into the rules: enemies are inflatables, landmarks are never targets |

## RaySynapse 0.1.0-alpha.13 audit

Alpha.13 is close to a full game engine, and most of what this game needs now ships with it. The repository's first commit is from 17 December 2026, so everything here is young. The project's own [release guide](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/releases.md) warns that the API, file formats and defaults can change in any alpha.

| System | What alpha.13 gives | What this game adds |
| --- | --- | --- |
| Project tools | [`./dev new`, `check`, `shot`, `measure` and `package`](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/examples/starter/README.md) for both players, with a renderer pin that can name a fork | Asset steps, continuous integration, the room service |
| Cameras | [Director](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/game-cameras.md), blends, comfort settings, [film shots and rails](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/film-shots.md) | Chase, cockpit and weapon cameras |
| Physics | [Bodies, joints and queries](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/physics.md) with the same result on Windows and in the browser, [floating](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/floating.md) and breaking things | The flight model and weapons |
| Terrain | [Chunked heightfield](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/terrain.md) with four blended layers, height and ray queries | Tiles streamed from disk (fork patch) |
| Sky and weather | [Sun, moon, clouds, storms and lightning](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/open-sky.md) by place, date and hour, from the ground to above the clouds | Mission skies; effects hidden by clouds (fork patch) |
| Fire and smoke | [Up to 16 live volumes](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/volumes.md), [GPU particles](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/gpu-particles.md), [trails](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/trails.md) | Juice bursts, carrot tracers, contrails |
| Water | A [see-through water recipe](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/recipes/clear-water.md), [screen reflections and one mirrored plane](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/reflections.md) | An ocean, foam, wakes and splashes |
| Characters | [Fur shading](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/hair.md) on cards and shells, [skin](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/skin.md), [eyes](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/eyes.md), [faces](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/faces.md), [mouths that follow speech](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/speech.md) | The capybaras |
| Input | [Keys, gamepads, flight sticks, rebinding](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/input.md) read in fixed steps | The keymap, keyboard capture in the browser |
| Sound | [Voices, groups, space, Doppler](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/sound.md), [music that changes on the bar](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/music.md); WAV, Ogg Vorbis and MP3 files | Every sound |
| Upscaling | [FSR 3.1.6](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/upscaling.md) on both players, marked experimental | A menu entry |
| Networking, video playback, path tracing | Nothing | All three |

### Four fork patches

Each patch takes caller data, carries no game content, has tests on both players and is offered upstream.

| Patch | Why the game needs it |
| --- | --- |
| Origin shift that keeps the picture | Positions lose precision far from zero, so the world must move back to the jet. The [physics guide](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/physics.md) says to draw that frame as a cut, which resets the picture's history. At 250 m/s and a shift every 4 km, that is a visible reset every 16 seconds |
| Terrain tiles from disk | One terrain object holds all its heights. A tile set must share one pool of chunks, match its seams and load in the background |
| Effects behind clouds | Glass, fire and particles [draw in front of clouds](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/open-sky.md), so a burning blimp would shine through a thunderhead |
| Path tracer | The next section |

**Tested hardware is narrow.** The engine has run on [one Windows PC and one MacBook Air M5](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/devices.md), where its starter holds 60 frames a second at Medium. Phones, Linux and other laptop graphics are unverified.

## Render modes: path tracing, lighter presets and 4x MSAA

Five presets cover both players: the four from Hold My Hand, mapped onto alpha.13's tiers, and a new Path Traced preset for Windows cards with DXR 1.1.

| Preset | Runs on | Light and shadow | Water | Scene samples |
| --- | --- | --- | --- | --- |
| Performance | Both | Low tier: one 512² sun map, no bounce light | Sky reflection, foam | 1 or 4 |
| Balanced | Both | Medium tier: three 1024² sun cascades, bounce probes, automatic exposure | Screen reflections | 1 or 4 |
| High | Both | High tier: four 1024² cascades, bounce probes; ray-traced sun shadows on cards that can | Screen reflections, one mirrored plane on calm water | 1 or 4 |
| Cinematic | Both | High, always at full resolution | As High | 4 |
| Path Traced | Windows, DXR 1.1 | Sun, sky and several bounces traced, then denoised | Traced reflection and refraction | 1, then accumulated |

**4x MSAA** is its own switch on the three lighter presets. Two limits come from the engine: a renderer prepared for upscaling keeps to [one sample](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/game-api.md), and a mirrored plane at four samples can show [hard edges](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/reflections.md) without temporal reconstruction. The menu therefore offers MSAA or upscaling, never both.

**Sun shadows scale with height.** The stock tiers draw sharp shadows to 40 or 80 m and coarse ones to 320 m, which suits a street. The game widens the cascades and their far maps as the jet climbs, so towers still throw shadows when seen from 1,000 m.

### How the path tracer works

The engine already keeps ray-tracing trees for its [ray-traced shadows](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/ray-traced-shadows.md) while it draws in raster, so the patch starts there. A separate DXR mode already ships, but it stops after [one bounce](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/engine/device/README.md) and [refuses](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/game-api.md#raster-option-reference) the open sky, weather, live volumes, glass and fur. The game leaves it off, and the patch borrows only its ray queries.

1. The raster pass writes depth, normals, materials and motion, exactly as in High.
2. Terrain tiles and water join the trees beside the models; animated bodies already have trees of their own.
3. Inline ray queries trace each path through its bounces, with direct sampling of the sun, the sky, lamps and explosions.
4. A denoiser cleans the picture from its own history and hands it to the engine's exposure and tone curve.
5. Clouds, smoke and particles stay raster and are laid over the traced picture by depth.

Photo mode comes first, because a still camera can gather samples until the noise is gone. Play follows only when the reference machine holds its frame time.

| Denoiser | Status on 29 December 2026 | Role |
| --- | --- | --- |
| The fork's own spatial and temporal filter | To be written | Default on every card |
| DLSS Ray Reconstruction | [Experimental adapter](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/engine/device/d3d12/upscale/README.md) in RaySynapse, NVIDIA RTX only | Option |
| FSR Ray Regeneration 1.2.1 | In AMD's [MIT-licensed SDK](https://gpuopen.com/manuals/fsr_sdk/getting-started/) for Direct3D 12 | Option on Radeon cards |
| Intel Open Image Denoise 3 | [Alpha](https://wccftech.com/intel-open-image-denoise-3-0-alpha-brings-ai-powered-ray-reconstruction-with-amd-and-nvidia-gpu-support-coming-soon/), Apache 2.0, Intel XMX cards only; other vendors targeted for 31 March 2027 | Watch |

**The browser waits.** WebGPU has no ray tracing. Proposals for acceleration structures and ray queries opened on 13 October 2026 and are [still under discussion](https://www.w3.org/groups/wg/gpu/activity/2026/). Until they ship, Cinematic is the browser's best picture.

## Florida: map data, streaming and points of interest

The whole state fits one true-scale coordinate system, [Florida GDL Albers](https://epsg.io/3086), in meters. It spans about 776 by 739 km, and all 14 points of interest land in it.

![Twelve missions cross all of Florida on one true-scale map](images/campaign-map.svg)

Numbers give mission order. Small dots are the sites inside missions 10 and 11. North is up.\
Fort Loofah\
Orlando\
Tampa\
Sunshine Skyway\
Green Banana Hole\
Naples\
Miami\
Seven Mile Bridge\
Key West\
Space Coast\
Jacksonville\
Britton Hill\
100 km

Fort Loofah, the training base, stands on an invented island in Lake Okeechobee, so lessons happen far from any real landmark. The coastline is the [Census Bureau's 2017 boundary](https://www.npmjs.com/package/us-atlas), simplified.

### Corrections to the points-of-interest bundle

- **Images.** None of the 14 Wikimedia links is real. Commons builds each path from a hash of the file name, and all 14 fail that test; the two opened returned "not found". Reference photos must be collected again, one page and license at a time.
- **Green Banana Hole.** The bundle's position is 31 km too far north. The [published one](https://en.wikipedia.org/wiki/Green_Banana_Hole) is 26.801192, −83.081980. Its rim lies 47 m under water, so nothing shows from the air and the mission must bring its own spectacle.
- **Naples Pier.** The old pier is gone. [Rebuilding began in January 2026](https://www.fox4now.com/naples/naples-pier-rebuild-officially-begins-more-than-three-years-after-hurricane-ian) and could finish as early as July 2027, so the mission guards a pier under construction.
- **Miami.** The skyline has grown to the bundle's figure: the [Waldorf Astoria](https://www.dezeen.com/2026/12/17/waldorf-astoria-miami-supertall-tops-out) topped out this month at 1,049 ft (320 m), the tallest building in Florida.

### Data that is free to use

| Need | Source | Detail | Terms |
| --- | --- | --- | --- |
| Ground height | [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) | 1/3 arc-second (about 10 m) statewide; 1 m where flown | Free, "without use restrictions" |
| Sea floor and shoreline | [NOAA CUDEM](https://catalog.data.gov/dataset/continuously-updated-digital-elevation-model-cudem-1-9-arc-second-resolution-bathymetric-topogr4) | 1/9 arc-second (about 3 m) along the coast | U.S. Government work |
| Land cover | [Annual NLCD](https://www.usgs.gov/centers/eros/science/usgs-eros-archive-land-cover-annual-nlcd-conus-and-hawaii-impervious) | 30 m, 1985 to 2025 | Public domain |
| Ground color | [USDA NAIP](https://developers.google.com/earth-engine/datasets/catalog/USDA_NAIP_DOQQ?authuser=2) | 1 m or finer aerial photos | Public domain, credit requested |
| Miami buildings | [2018 Miami-Dade lidar](https://www.fisheries.noaa.gov/inport/item/64464) | 15 or more points per square meter, buildings classed | No access limits; no license named |

These are not on the brief's list of permitted assets, so they need the owner's yes. OpenStreetMap and Microsoft's building footprints stay out: their share-alike license would reach the game's map files.

### Streaming

Flight needs two things at once: detail below the jet and the far horizon. From 1,000 m the horizon is 113 km away; from 5,000 m it is 252 km, a third of the state.

| Ring | Tile | Height sample every | Loaded |
| --- | --- | --- | --- |
| Base | Whole state | 200 m | Always |
| Region | 32 km | 40 m | Around the jet, everywhere |
| Theater | 16 km | 10 m | Around the points of interest |

A theater tile holds 1,601 by 1,601 heights, 5.1 MB before compression, and a jet at 250 m/s crosses it in 64 seconds. That leaves ample time to load the next one.

## Flight model and controls

Both modes fly the same six-degree-of-freedom jet, seeded from wind-tunnel data that NASA published. Its [generic aerodynamic model](https://ntrs.nasa.gov/api/citations/20140011902/downloads/20140011902.pdf) describes eight aircraft with the same 45 terms, and the F-16C column starts the game's jets. The airframes themselves are original.

Lift, with angles in radians and q̃ the pitch rate times chord over twice the airspeed:

```latex
C_L = 0.074 + 4.458\,\alpha + 29.90\,\tilde q + 0.412\,\delta_e - 5.538\,\alpha\tilde q - 2.477\,\alpha^2 - 1.101\,\alpha^3 + 1.906\,\alpha^4
```

The coefficients were checked in a small simulation written for this document:

- **Level flight** at sea level needs 6.8° of angle of attack at 100 m/s, 1.0° at 200 m/s and 0.4° at 250 m/s.
- **A 7 g turn** at 200 m/s covers 19.5° a second on a 589 m radius. Holding speed in it takes thrust slightly above the jet's weight, so hard turns bleed speed, as they should.
- **Step size.** Two physics steps per 60 Hz tick are enough: a 7 g pull ends within 1% of the speed that eight steps give.

The data covers angles of attack from −4° to 30° and sideslip to 20°, at low speed. The game adds what lies outside: drag that rises near the speed of sound, a gentle stall beyond 30°, and thrust that falls with height.

### The keymap

Every key in the diagram is kept. Three additions fill its gaps, marked with a star.

| Key | Action | Key | Action |
| --- | --- | --- | --- |
| W / S | Pitch down / up | T | Target lock |
| A / D | Roll left / right | C | Free look |
| Q / E | Yaw left / right | Z | Camera |
| Shift / Ctrl | Throttle up / down | R | Reset |
| X \* | Throttle down, second key | L | Gear |
| Space, held | Carrot guns | B | Brakes |
| V | CARROT-MSL | 1 / 2 | Flaps up / down |
| G | Drop orange | 3 / 4 | Trim down / up |
| F | Flares | Esc \* / Tab \* | Pause / squad board, held |

Caps Lock stays unused, because it is a toggle that systems report differently.

### Three keyboard traps

- **Ctrl + W closes a browser tab,** and here it means "throttle down, nose down". In fullscreen the page can claim those keys: Chrome and Edge through [`navigator.keyboard.lock()`](https://developer.chrome.com/docs/capabilities/web-apis/keyboard-lock), Firefox 151 and Safari 26.4 or later through [`requestFullscreen({ keyboardLock: "browser" })`](https://developer.mozilla.org/en-US/docs/Web/API/Element/requestFullscreen). Outside fullscreen, X replaces Ctrl.
- **Ctrl + Space switches the input language on a Mac** when [several are set up](https://developer.apple.com/forums/thread/841799), which is "throttle down while firing". X avoids it.
- **Five taps of Shift open Sticky Keys on Windows.** Microsoft documents how a full-screen game may [switch that shortcut off](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/disabling-shortcut-keys-in-games) and must restore it. The Windows build does; the browser build shows a tip.

### Sim and Easy

|  | Sim | Easy |
| --- | --- | --- |
| Stick keys ask for | Pitch and roll rate, through fly-by-wire | A heading and a climb; the jet banks itself |
| Throttle | Set by hand | Cruises alone; Shift boosts, Ctrl slows |
| Stall and load limit | Warned, then real; 7 g | Prevented |
| Gear, flaps, trim | By hand | Automatic |
| Guns | Lead marker | Lead marker and gentle aim help |
| Oranges | Impact marker | Impact marker and a wider splash |
| Hitting the ground | Bail out on a pool float | A rubbery bounce |

A versus room picks one mode for everyone, so assists never meet raw flying.

## Capybaras, jets, carrots and oranges

The comedy works because everything else looks real, so the models start from [measurements of the animal](https://en.wikipedia.org/wiki/Capybara).

| Feature | Real capybara | In the model |
| --- | --- | --- |
| Size | 106 to 134 cm long, 50 to 62 cm at the withers, 35 to 66 kg | Natural scale; cockpits, helmets and bunks are built around it |
| Fur | Coarse, 30 to 120 mm long, no underfur; reddish brown above, yellowish below | Fur shells with cards at cheeks, neck and rump; real strands in the opening film |
| Head | Blunt muzzle, with nostrils, eyes and ears set high | Feeling shows in brows, ears, nostrils and cheeks, because the eyes face sideways |
| Feet | Four toes in front, three behind, slightly webbed | Stick and throttle grips shaped for four toes |
| Tail | Barely visible | None to animate |
| Voice | Barks, chirps, whistles, huffs and purrs | Layered under every spoken line |

**One head, two bodies.** A four-legged rig serves the bath and the wildlife. An upright rig serves the uniformed cast. Both wear the same head, with the 52 face shapes and 15 mouth shapes that RaySynapse's [speech-driven mouths](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/speech.md) expect.

### Three original jets

| Jet | Role | Flies like |
| --- | --- | --- |
| Tangent | Light fighter, the default | Quick to roll, tight in turns |
| Pulp Wagon | Strike | Steady and slow, carries the most oranges |
| Zephyr Peel | Interceptor | The fastest, and the first to run out of speed in a turn |

No jet copies a real type. Each rig moves its control surfaces, flaps, air brake, landing gear and doors, canopy, nozzle petals, orange racks and carrot belt from the flight state. The pilot's paws follow the stick and throttle.

### Weapons that make a mess

| Weapon | What it does | What you see |
| --- | --- | --- |
| Carrot guns | Rounds fly and drop; every fifth one glows | Carrots stick in the target, which starts to hiss |
| CARROT-MSL | Chases a locked target with a limited turn; flares distract it | A leafy-finned carrot on a smoke trail |
| Oranges | Fall with real air drag | A juice burst, sticky pulp and a popped panel |
| Flares | Break a lock | A shower of burning peel |

**Oranges are jumbo for a reason.** A real 7.5 cm orange dropped at 200 m/s from 1,000 m lands only about 410 m ahead, almost straight down. A 60 cm one carries 1.6 km, which players can see and aim. Both figures come from a drag calculation for this document.

**Nobody gets hurt.** Enemy vessels are inflatables with capybara crews. They leak, sag and pop, and the crews float down under beach umbrellas, complaining. A jet that takes too many hits is "juiced", and its pilot leaves on a pool float. There is no blood, no dying, and no people in the line of fire.

## Water, clouds, smoke and explosions

Every effect starts from a part that RaySynapse ships, and the Path Traced preset replaces only light, never the simulation.

| Effect | How it is built | Limit to plan around |
| --- | --- | --- |
| Open sea | A wave function shared by the drawn surface and by the engine's [floating bodies](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/floating.md), so barges ride the waves you see | Spray, foam and wakes are game work |
| Clear shallows | The engine's [see-through water](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/recipes/clear-water.md): the sea floor bends with the ripples and fades by depth, red light first, so pale sand turns turquoise | It needs a real floor under it, which is what NOAA's coastal data supplies |
| Reflections | The sky, a screen trace, and one mirrored plane for calm water such as the hot spring or a wet hangar floor | The plane costs one more scene draw, and smoke and fire are missing from it. Planes are listed when the renderer starts, so the origin-shift patch moves them too |
| Clouds | The [open sky](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/open-sky.md) set to each theater's place, date and hour | Smoke, fire and glass need the fork patch to vanish into a cloud |
| Lightning | The same sky's storms | At most 30 flashes a minute, and a switch for none |
| Explosions | A live volume of steam and pulp, GPU particles, a ring of spray on water, and juice marks that stay | 16 volumes at once, in boxes that keep the world's axes |
| Moving smoke | Trails and particles behind jets and missiles; the open sky adds up to four old contrails that widen and fade far above | Live volumes suit wrecks that stay put |

### One sea for everyone

The surface is a sum of Gerstner waves. Each wave's speed follows from its length and the water's depth, as [Tessendorf's course notes](https://jtessen.people.clemson.edu/reports/papers_files/coursenotes2004.pdf) set out:

```latex
y = \sum_i A_i \cos(\mathbf{k}_i \cdot \mathbf{x}_0 - \omega_i t + \varphi_i), \qquad \omega_i^2 = g\,k_i \tanh(k_i D)
```

Time comes from the match clock, so every player in a room sees the same wave under the same barge, and nothing about the sea crosses the network. Ripples too small to rock a boat live only in the shader.

### What a hit looks like

An orange that strikes an inflatable plays the same beats on every preset: a wet burst, a ring of pulp, a rip that lets steam out, a sagging panel, then the pop. Lighter presets use fewer particles and a smaller volume, never a different event, so the read stays the same.

## Cameras and dollies

Alpha.13's camera director fits this game well: every camera is an offer with a priority, the best offer takes the picture, and blends or cuts between them are one number each.

| Camera | When it plays | Built with |
| --- | --- | --- |
| Chase | Default in flight | The game's own rig: behind the flight path, late on the roll, wider with speed |
| Cockpit | Z | [`within(jet, view)`](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/film-shots.md) keeps the eye inside a moving canopy |
| Free look | C, held | An angle added to either view, eased back on release |
| Target | T, held | Keeps the jet and its locked target in one frame |
| Carrot | Z, held after a launch | Rides behind the missile until it hits |
| Dolly | Take-off, landing, bridge and tower passes | `Rail`: the camera slides along a track to the point nearest the jet |
| Photo | Pause menu | A free camera with lens, focus and shutter |
| Film | Briefings, mission openings and endings | `Film` shots, exported from Blender cameras bound to timeline markers |

**Dollies are the signature shot.** Each theater carries hand-placed rails: along the Skyway's roadway, up a Brickell facade, down the crawlerway to the Vehicle Assembly Building. When a jet passes in a replay or a mission ending, the nearest rail takes the picture and tracks it with a long lens and a 180° shutter.

**Speed needs care.** At 250 m/s the camera moves 4.2 m between frames at 60 frames a second. The director reads a jump that the last frames do not explain, beyond 0.25 m, as a cut. The chase camera must therefore use exactly the elapsed time that moved the jet, and the origin shift must tell the director what it did. The first fork patch covers the second half.

**Comfort.** Shake, motion blur and focus blur each have a slider down to zero, which the director supports. Field of view is adjustable, and both first- and third-person views are always on offer, as [Xbox Accessibility Guideline 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117) recommends. Nothing on screen flashes [more than three times in any second](https://www.w3.org/WAI/WCAG21/Understanding/three-flashes-or-below-threshold).

## Campaign, co-op and versus

Twelve missions in three acts use all 14 points of interest. Admiral Rind and his Pith Armada have corked Florida's hot springs to corner the bath-orange market. Commando, a cadet pulled out of his own bath, flies until every spring runs again.

| # | Mission | Place | What happens | Shows off |
| --- | --- | --- | --- | --- |
| 1 | Wet Feet | Fort Loofah | First take-off, landing and carrots, at giant rubber ducks | Both flight modes |
| 2 | Swan Song | Orlando, Lake Eola | Inflatable swans blockade the lake at dusk | Target lock, city reflections |
| 3 | High Tide | Tampa | A barge flotilla fills the ship channels | Oranges on moving ships |
| 4 | Thread the Needle | Sunshine Skyway | A chase under the main span, 55 m above the water | Precision, dolly passes |
| 5 | Going Bananas | Green Banana Hole | The submarine Big Peel surfaces 80 km offshore | Open sea and spray |
| 6 | Pier Pressure | Naples | Guard the pier builders at sunset | Defense, low sun on water |
| 7 | Neon Peel | Miami, Brickell | A blimp hides among the towers at night | City light, glass, path tracing |
| 8 | Seven Mile Dash | Seven Mile Bridge | Escort an orange convoy through a squall line | Clear shallows, storm |
| 9 | Sunset Squeeze | Key West | The fleet battle; Rind slips away | Every weapon at once |
| 10 | T-Minus Juice | Kennedy, Cape Canaveral, Patrick | A grapefruit rocket inflates on a barge offshore | A climb above the clouds |
| 11 | Anchors A-Peel | Mayport, NAS Jacksonville | The armada corks the St. Johns River mouth | Ships in sea fog |
| 12 | Storm the Summit | Britton Hill | Rind's inflatable citadel stands on Florida's highest point | The finale, at a mighty 345 ft |

**The last joke is true.** [Britton Hill](https://en.wikipedia.org/wiki/Britton_Hill) is the lowest high point of any U.S. state, 103 ft below the next one.

### Commando's vitamin C habit

The hero carries an amber bottle of round, brown vitamin C pellets and takes them with his head thrown back, cheeks bulging, in one tremendous gulp. The owner made this the running gag of the campaign on 29 December 2026.

| Beat | When | How it is built |
| --- | --- | --- |
| Preflight | Every briefing | A casual mouthful inside the live scene |
| Dogfight | At most twice a mission, in a quiet moment | One paw flies, one shakes the bottle. A small live picture of the pilot opens for 2.6 seconds |
| Boss | The reveal of each boss | The entire bottle, in a live scene of five seconds |
| Idle | Hangar or ramp, after 20 seconds without input | He shakes an empty bottle, visibly distressed |

Nothing about it changes how he flies or fights. It is also sound medicine: capybaras [cannot make their own vitamin C](https://en.wikipedia.org/wiki/Capybara), and in a [study published in 2000](https://bibliotecadigital.exactas.uba.ar/collection/paper/document/paper_00903558_v36_n1_p97_Cueto) young ones fed without it got scurvy and broke their front teeth.

### Meanwhile, in the Florida Keys…

Between missions 6 and 7 a second rendered film leaves the war for 44 seconds. In a rusty trailer a very bored capybara drinks orange juice from the carton, while a general explains the siege of Florida on every channel. The script is the owner's, word for word.

The film opens on the sunset that ends mission 6 and cuts to black before Miami at night. It also prepares mission 10: with the CapyX rocket company grounded, nobody is watching the Space Coast.

### Modes

| Mode | Players | Rules |
| --- | --- | --- |
| Campaign | 1 | Twelve missions, replayable in Sim or Easy |
| Squadron Ops, co-op | 2 to 16 | Four flights of four: Guns, Strike, Escort and Rescue. The armada grows with the squad |
| Hot Tub Control, versus | Up to 8v8 | Hold three floating tubs; held tubs fill the score |
| Crate Rush, versus | Up to 8v8 | Steal the other team's orange crate and land it |
| Dogfight, versus | Up to 8v8 | First team to the juice limit |
| Free Flight | 1 to 16 | All of Florida, no enemies |

### Real places, handled with care

- **Landmarks and bases are scenery, never targets.** Enemies float offshore or above them, and no carrot or orange can damage a real building.
- **The Sunshine Skyway carries real grief.** Its predecessor's collapse killed 35 people in 1980, and [hundreds have died by suicide there](https://en.wikipedia.org/wiki/Sunshine_Skyway_Bridge). The bridge cannot be damaged, nobody falls from it, and no line jokes about it.
- **One launch failure, on television, with nobody aboard.** CapyX's rocket falls back onto its pad in the mid-campaign news, as the owner wrote it, and never breaks up in the sky. The grapefruit rocket never leaves its barge; it deflates.
- **No memorials, schools, hospitals or places of worship** appear in any mission area.

## Multiplayer networking

The owner's spec is sound and enters the repository unchanged, as `docs/MULTIPLAYER-NETWORKING.md`. Its arithmetic holds: 512-byte snapshots, 30 a second to 15 guests, are 1.84 Mbps and 0.83 GB an hour.

```mermaid
flowchart TB
  DIR["Room directory on Cloudflare<br/>codes, slots, roster, connection offers<br/>never sees gameplay"]
  HOST["Host: the match authority<br/>runs the simulation at 60 ticks a second<br/>checks every input, decides every hit"]
  G1["Guest 1"]
  G2["Guests 2 to 14"]
  G3["Guest 15"]
  TURN["TURN relay<br/>if a direct link fails"]
  DIR -. "offers and answers" .- HOST
  DIR -. "every guest joins by code" .- G1
  HOST == "inputs up, snapshots down" === G1
  HOST === G2
  HOST === TURN
  TURN === G3
```

Room directory on Cloudflare · codes, slots, roster, connection offers · never sees gameplay\
Host: the match authority · runs the simulation at 60 ticks a second · checks every input, decides every hit · Windows build, or a browser tab in front\
TURN relay · if a direct link fails\
Guest 1\
Guest 2\
Guests 3 to 14\
Guest 15\
every guest joins by code\
offers and answers\
inputs up, snapshots down\
20 to 30 times a second\
Dashed: setting up the room. Solid: the match, one encrypted link per guest.

One claim stays open until it is measured: a browser holding 15 links. [PeerJS's FAQ](https://peerjs.com/client/faq) suggests about five to ten. Rooms therefore open at 4 players, then 8, then 16, each step after a full measured match.

### What this project adds to the spec

| Addition | Why |
| --- | --- |
| A Windows host | The Windows build joins the same rooms through [libdatachannel](https://libdatachannel.org), a C++17 library under MPL 2.0 that talks to Chromium, Firefox and Safari. It is the recommended host for 16 players |
| A hidden-tab rule | Chrome checks a hidden page's timers [once a second](https://developer.chrome.com/blog/timer-throttling-in-chrome-88), even with a data channel open, so a hidden host cannot simulate. The match pauses for everyone and ends if the host stays away |
| A packed snapshot | An aircraft takes 28 bytes. Sixteen and a 16-byte header are 464 bytes, inside the spec's 512 |
| Room for co-op enemies | Snapshots may grow to 1,200 bytes, nearest and most dangerous vessels first. At that cap a full room costs the host 4.32 Mbps of upload |
| Shots as events | A carrot burst or an orange is one message with its time, place and direction. Every machine flies it; only the host decides what it hit |
| Positions per theater | Coordinates travel relative to the theater's center in steps of 1/128 m, which spans 131 km in 24 bits |

### Accounts and cost

The room directory fits Cloudflare's free plan, which allows [100,000 requests a day](https://developers.cloudflare.com/durable-objects/platform/pricing/) and then returns errors rather than a bill. The relay has [1,000 GB a month free](https://developers.cloudflare.com/realtime/turn/faq/), then $0.05 per GB with no hard stop, so it stays off until the owner approves it. Players who cannot connect directly see a clear message in the meantime.

## The opening film

The film runs 90 seconds in eight shots, 2,160 frames at 24 a second, rendered in Blender Cycles with the game's own characters. The bath it opens on is real: Japan's Izu Shaboten Zoo has [warmed its capybaras in hot-spring baths since 1982](https://en.wikipedia.org/wiki/Yuzu_bath), with citrus floating beside them. The hero is still Cadet Yuzu here and becomes Commando in his first briefing, when he answers with both cheeks full of vitamin C.

| Shot | Seconds | Picture | Camera | Sound |
| --- | --- | --- | --- | --- |
| 1 | 0 to 12 | Steam over dark water. An orange glides into view, balanced on a capybara's head. He breathes; it does not move | Slow dolly in at water level, 85 mm | Drips, a low wind, one long purr |
| 2 | 12 to 20 | His eye, half closed. Beads of steam on his whiskers | Close-up; focus travels from whisker to eye | Breath, a soft bass note |
| 3 | 20 to 30 | Boots stop at the pool's edge. Up past camouflage and ribbons to Colonel Marmalade, standing upright | Tilt up, 35 mm | Boots on wet stone; the music stops |
| 4 | 30 to 42 | "Cadet Yuzu. Bath time's over." A pause. "Five more minutes." The orange falls in | Two-shot, slow push | A plop, with far too much echo |
| 5 | 42 to 58 | Night rain in a citrus grove. Recruits shuffle onto old buses, each with a towel and one orange | Crane down, then a dolly along the bus | Diesel idle, air brakes, a snare enters |
| 6 | 58 to 70 | The convoy crosses a causeway at sunrise, sleepy faces at the windows | Fly-by, long lens | The march builds |
| 7 | 70 to 80 | Fort Loofah: bunks with folded towels, a whistle, a very uneven line | A rail through the barracks | Whistle, boots, bunks |
| 8 | 80 to 90 | Hangar doors part on jets loaded with carrots. Title | Low dolly to wide | Afterburner, title chord |

**Tone.** The bus ride plays like the first day of summer camp: grumpy, damp and voluntary. There are no guards, fences or fear, so it never resembles a real event.

### How it gets made

1. **Previsualize in the game.** RaySynapse turns Blender cameras bound to timeline markers into film shots, so the whole film plays in the engine with gray models before a frame is rendered.
2. **Lock the cut with sound.** The Sound Director scores the previsualization; timing changes stop there.
3. **Render in Cycles.** Fur becomes real strands with the [Principled Hair shader](https://docs.blender.org/manual/en/3.4/render/shader_nodes/shader/hair_principled.html), whose melanin inputs set the reddish brown. Steam is a volume lit from behind.
4. **Deliver one MP4.** H.264 video with AAC sound plays through [Media Foundation](https://learn.microsoft.com/en-us/windows/win32/medfound/supported-media-formats-in-media-foundation) on Windows and is among the [most widely supported formats in browsers](https://developer.mozilla.org/en-US/docs/Web/API/WebCodecs_API/Codec_selection). It is a patented format, so the owner should check royalties before selling the game.

Any held key skips the film, captions are on by default, and the game loads behind it. Mission briefings use the same tools but play live in the engine.

## Sound

One Sound Director makes every sound with [ChatGPT's sound generator](https://help.openai.com/en/articles/20001764-generating-sound-in-chatgpt-and-codex) and answers for the whole mix. The generator arrived on 23 December 2026. It makes effects, ambience, instrumental music and speech from text prompts, in ChatGPT Work and in Codex, on paid plans.

| What the generator does | What that means here |
| --- | --- |
| No API, but it runs in Codex | The Sound Director works as a Codex task that generates, picks and files each take. An agent that cannot hear measures them and leaves the choice to the owner. Builds never make sound |
| Synthetic voices, no cloning | A voice can drift between sessions. Each character's lines are made in long takes in one sitting, then cut |
| Finished stereo files | A cue is made as a calm, a fight and a finale version at one tempo; the engine [switches on the bar](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/music.md) |
| No stated export format | Every file is converted to what RaySynapse plays: 48 kHz Ogg Vorbis for music and ambience, WAV for short effects |
| Prompts and results are screened | Prompts speak of fruit, water, rubber and air, never of weapons hurting anyone |
| Every clip carries a watermark | It stays in, and the credits say the sound was generated |

**Rights.** OpenAI's [terms](https://www.openai.com/policies/terms-of-use/) give the user the output, warn that it may not be unique, and forbid passing it off as human work. ChatGPT's spoken voice mode is different: its output is [for non-commercial use only](https://openai.com/policies/service-terms/). No line may be recorded from it.

### The cast

| Character | Who | Voice |
| --- | --- | --- |
| Commando | The player; Cadet Yuzu until his first briefing | Dry, unhurried, always a little sleepy |
| Colonel Marmalade | Commanding officer | Gravel, with patience running out |
| Honeybell | Radio control | Bright, fast, usually eating |
| Satsuma | Guns lead | Cool and exact |
| Tangelo | Strike lead | Far too cheerful about explosions |
| Kumquat | Escort lead | Tiny and very loud |
| Admiral Rind | The villain | Grand, wounded, theatrical |
| The General | Central Command, on every channel | Old, flat, official; pauses in the wrong places |
| News anchor | A voice from an old television | Polished and urgent, without a doubt in the world |

Under every line sits a second layer of capybara barks, chirps, huffs and purrs, and radio lines pass through one shared filter. Both hide small drifts between takes. A listening test decides: if a character stops sounding like one person, a human records the part.

### Score and mix

The score is a full cinematic orchestra with surf guitar, marimba and a marching snare. A four-note falling motif, like drops into a bath, opens the film, turns into the march, and returns alone when the last spring runs.

**One sound belongs to the hero.** The rattle of Commando's bottle is three shakes in one fixed rhythm: short, short, long. It comes half a second before the picture, engines dip for it as they do for the radio, and nothing else in the game may sound like it. Then the radio: "Command, he's taking his vitamins again."

Radio must cut through twenty engines. RaySynapse's [mixer](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/sound-mix.md) lowers music under speech, dips only the engines' tones above 2,500 Hz, and holds the weapons group below a set peak, so a sixteen-jet fight stays clear.

## Assets and licenses

Everything the player sees is either made for this game or free to ship, and every file carries a note that says which.

| Source | Used for | Terms | Rule |
| --- | --- | --- | --- |
| Original work in Blender | Capybaras, jets, vessels, weapons, landmarks, every rig and animation | The studio's own | The .blend file is kept beside the export |
| Generated images | Camouflage, nose art, posters, decals, texture sources | The image tool's terms | Prompt, tool and date recorded; no brands, faces or real insignia |
| [Poly Haven](https://polyhaven.com/license), [ambientCG](https://docs.ambientcg.com/license/) | Concrete, sand, metal, bark, study skies | CC0 | The source link is kept |
| [NVIDIA SimReady](https://huggingface.co/datasets/nvidia/simready-assets) | Crates, pallets, drums and an orange, among 3,285 USD props | CC BY 4.0, not CC0 | One credit line per asset in `CREDITS.md` and on the credits screen |
| U.S. public map data | Terrain, sea floor, land cover, building heights | Free to use | Credit to USGS, NOAA, USDA and Miami-Dade County |
| Generated sound | Foley, voices, score | OpenAI's terms | Disclosed in the credits |
| Reference photos | Measuring and matching only | Mixed | Links and notes in each dossier; never shipped |

No carrot turned up in the SimReady folders that were opened, so the carrot is modeled from scratch, which suits the star of the show. Props usually join their set in Blender, since levels take only .glb files and NVIDIA's MDL materials are not read. A single prop with plain materials can skip that step, because RaySynapse [imports USD](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/import-support.md) directly.

### Names and marks to keep out

- **After Burner** is Sega's [1987 arcade game](https://en.wikipedia.org/wiki/After_Burner). This game shares its genre, a jet seen from behind with guns and a few homing missiles. It borrows no name, jet, stage, sound or logo, and store text does not mention it.
- **NASA's insignia, logotype and seal** [may not be used without permission](https://www.nasa.gov/nasa-brand-center/brand-guidelines/?fs=e). The Vehicle Assembly Building stands without them.
- **Military seals and unit badges** are [protected too](https://secure.in.gov/dva/files/DOD-Guide-About-Use-of-Seals,-Logos,-Insignia,-Service-Medals.PDF). The Aerial Commandos wear citrus.
- **CapyX** is an invented company, and its name is a joke about private spaceflight. Its wordmark, colors and rocket resemble no real company's.
- **Buildings** visible from public places [may be pictured under U.S. copyright law](https://law.cornell.edu/uscode/text/17/120). Their signs, logos and artworks may not, so facades carry none.

One mark comes free: the orange has been [Florida's official fruit by statute](https://www.flsenate.gov/Laws/Statutes/2024/15.0315) since 2005. These notes are research, not legal advice; a lawyer should read them before a commercial release.

## Performance and testing

Speed is judged as frame time on real machines the owner names, never as a content limit. The goals follow RaySynapse's own [qualification gate](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/qualification.md).

| Preset | Goal on its reference machine |
| --- | --- |
| Performance to Cinematic | 95 of 100 frames within 16.67 ms on the graphics card, 99 of 100 within 20 ms |
| Path Traced, playing | 95 of 100 frames within 33.3 ms after upscaling; until then it stays a photo mode |
| Path Traced, photo | No time goal; the picture keeps improving while the camera rests |
| Any preset, streaming | No frame longer than twice the usual one when a map tile arrives |

| Test | Runs on | Proves |
| --- | --- | --- |
| Flight, weapons and mission rules | Continuous integration, Linux and Windows | The jet trims as published; oranges fall as calculated |
| Same flight twice | Continuous integration, native and WebAssembly | One recorded flight ends in the same place on both builds |
| Packets and rooms | Continuous integration | Damaged, stale or oversized messages are refused; a room never seats a seventeenth player |
| Build and package | Continuous integration | Both players compile and carry their license folder |
| Play check | The owner's machines | [`./dev check --all`](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/agent-json.md) flies a script in both players and compares the pictures |
| Speed | Reference machines | [`./dev measure`](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/measure.md) replays each theater against the last good build |
| Real rooms | Several homes, several networks | The spec's stages P0 to P3: delay, loss, host load, reconnects |
| Comfort | Captured frames | No more than three flashes a second; every slider reaches zero |

**Hosted build machines cannot play the game.** They have no graphics card, and the engine's software fallback [loses its device after a few frames](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/errors.md). Play checks therefore need the owner's hardware. A Mac covers the browser build; the Windows build and path tracing need a Windows PC with a DXR 1.1 card.

**A lone player needs no network,** and the whole campaign works offline once it has loaded.

## Sources

Every page below was opened on 29 December 2026. The flight figures, orange paths, message sizes and map distances were calculated for this document.

- **Supplied by the owner:** the keyboard diagram, the points-of-interest bundle, the networking specification, and the canon of 29 December 2026 with its two pictures
- **Engine:** [RaySynapse at v0.1.0-alpha.13](https://github.com/georgevibing/raysynapse/tree/v0.1.0-alpha.13), its [feature list](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/features.md), [compatibility table](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/game-api.md) and the guides linked above
- **Florida:** [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services); [NOAA CUDEM](https://catalog.data.gov/dataset/continuously-updated-digital-elevation-model-cudem-1-9-arc-second-resolution-bathymetric-topogr4); [Annual NLCD](https://www.usgs.gov/centers/eros/science/usgs-eros-archive-land-cover-annual-nlcd-conus-and-hawaii-impervious); [NAIP](https://developers.google.com/earth-engine/datasets/catalog/USDA_NAIP_DOQQ?authuser=2); [Miami-Dade lidar](https://www.fisheries.noaa.gov/inport/item/64464); [EPSG:3086](https://epsg.io/3086)
- **Places:** [Green Banana Hole](https://en.wikipedia.org/wiki/Green_Banana_Hole); [Sunshine Skyway](https://en.wikipedia.org/wiki/Sunshine_Skyway_Bridge); [Seven Mile Bridge](https://en.wikipedia.org/wiki/Seven_Mile_Bridge); [Britton Hill](https://en.wikipedia.org/wiki/Britton_Hill); [Vehicle Assembly Building](https://en.wikipedia.org/wiki/Vehicle_Assembly_Building); [Waldorf Astoria Miami](https://www.dezeen.com/2026/12/17/waldorf-astoria-miami-supertall-tops-out); [Naples Pier](https://www.fox4now.com/naples/naples-pier-rebuild-officially-begins-more-than-three-years-after-hurricane-ian); [Florida Statutes 15.0315](https://www.flsenate.gov/Laws/Statutes/2024/15.0315)
- **Flight and controls:** [Grauer and Morelli, A Generic Nonlinear Aerodynamic Model for Aircraft](https://ntrs.nasa.gov/api/citations/20140011902/downloads/20140011902.pdf); [Keyboard Lock in Chrome](https://developer.chrome.com/docs/capabilities/web-apis/keyboard-lock); [requestFullscreen on MDN](https://developer.mozilla.org/en-US/docs/Web/API/Element/requestFullscreen) and its [browser support](https://caniuse.com/mdn-api_element_requestfullscreen_options_parameter_keyboardlock_option); [Disabling Shortcut Keys in Games](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/disabling-shortcut-keys-in-games); [Control + Space on macOS](https://developer.apple.com/forums/thread/841799)
- **Animals:** [Capybara](https://en.wikipedia.org/wiki/Capybara); [Yuzu bath](https://en.wikipedia.org/wiki/Yuzu_bath); [Cueto, Allekotte and Kravetz, Scurvy in capybaras bred in captivity in Argentine](https://bibliotecadigital.exactas.uba.ar/collection/paper/document/paper_00903558_v36_n1_p97_Cueto)
- **Ratings and names:** [PEGI labels](https://www.pegi.info/what-do-the-labels-mean); [ESRB ratings guide](https://www.esrb.org/ratings-guide/); [U.S. combatant commands](https://www.centcom.mil/ABOUTUS/COMPONENT-COMMANDS)
- **Rendering and comfort:** [Tessendorf, Simulating Ocean Water](https://jtessen.people.clemson.edu/reports/papers_files/coursenotes2004.pdf); [W3C GPU for the Web, 2026 activity](https://www.w3.org/groups/wg/gpu/activity/2026/); [AMD FSR SDK](https://gpuopen.com/manuals/fsr_sdk/getting-started/); [Open Image Denoise 3 alpha](https://wccftech.com/intel-open-image-denoise-3-0-alpha-brings-ai-powered-ray-reconstruction-with-amd-and-nvidia-gpu-support-coming-soon/); [Xbox Accessibility Guideline 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117); [WCAG 2.3.1](https://www.w3.org/WAI/WCAG21/Understanding/three-flashes-or-below-threshold)
- **Networking:** [Durable Objects pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/); [Cloudflare TURN FAQ](https://developers.cloudflare.com/realtime/turn/faq/); [PeerJS FAQ](https://peerjs.com/client/faq); [libdatachannel](https://libdatachannel.org); [Timer throttling in Chrome](https://developer.chrome.com/blog/timer-throttling-in-chrome-88)
- **Film:** [Principled Hair shader](https://docs.blender.org/manual/en/3.4/render/shader_nodes/shader/hair_principled.html); [Media Foundation formats](https://learn.microsoft.com/en-us/windows/win32/medfound/supported-media-formats-in-media-foundation); [Codec selection on MDN](https://developer.mozilla.org/en-US/docs/Web/API/WebCodecs_API/Codec_selection)
- **Sound:** [Generating sound in ChatGPT and Codex](https://help.openai.com/en/articles/20001764-generating-sound-in-chatgpt-and-codex); [sound system card](https://deploymentsafety.openai.com/sound); [OpenAI terms of use](https://www.openai.com/policies/terms-of-use/); [service terms](https://openai.com/policies/service-terms/)
- **Assets and marks:** [NVIDIA SimReady assets](https://huggingface.co/datasets/nvidia/simready-assets); [Poly Haven license](https://polyhaven.com/license); [ambientCG license](https://docs.ambientcg.com/license/); [NASA brand guidelines](https://www.nasa.gov/nasa-brand-center/brand-guidelines/?fs=e); [DoD guide to seals and insignia](https://secure.in.gov/dva/files/DOD-Guide-About-Use-of-Seals,-Logos,-Insignia,-Service-Medals.PDF); [17 U.S.C. 120](https://law.cornell.edu/uscode/text/17/120); [After Burner](https://en.wikipedia.org/wiki/After_Burner)
