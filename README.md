# Capy: Aerial Commandos

![Commando at work: helmet on, head tipped back, vitamin C on the way](docs/reference/commando-vitamin-c.png)

**A comic air-combat game for Windows and the browser. Capybara pilots fly original jets over a true-scale Florida, firing carrots and dropping oranges on an armada of inflatable warships.**

The joke is that everything is taken seriously: photo-real fur, honest aerodynamics, cinematic cameras, and a war fought over bath fruit. Nobody dies. Everybody gets juiced.

> **Status:** pre-production; this README is the build spec
>
> **Playtest builds:** the browser build at <https://creditunionfruitfly.github.io/aerialcommandos/> (latest `main`, live from Milestone 0); the Windows build as a download on each release
>
> **Repository:** <https://github.com/creditunionfruitfly/aerialcommandos> (created by the owner, empty until Day 1)
>
> **Engine:** [RaySynapse](https://github.com/georgevibing/raysynapse) 0.1.0-alpha.13, MIT-licensed C++23, pinned through the fork `creditunionfruitfly/raysynapse`, branch `aerialcommandos`, cut at `d7ee6189762ca53216cab1b38fe67cad9411c189`
>
> **Builds:** Direct3D 12 on Windows 10 and 11, and WebGPU in desktop browsers, from one codebase. Keyboard, mouse, gamepad or flight stick
>
> **Players:** a 12-mission campaign for one, co-op for up to 16, and up to 8 against 8
>
> **Research:** [Capy: Aerial Commandos — Technical Research and Flight Plan](https://claude.ai/artifact/PPqKvcybrNRBpyxhDESq3u), mirrored in `docs/research.md`
>
> **Planning:** nine milestones, each closed by an exit check on both builds

The research document checks the owner's brief claim by claim: six requests stand as written, seven are refined, two change and one needs proof on real networks. This README turns the result into the build. Where the two disagree, the research document's sources win and this README gets a fix.

**Canon comes first.** What the owner has declared true stands in [docs/canon.md](docs/canon.md) and wins over this file.

Four more documents carry detail that only one role needs: [the sound bible](docs/sound-bible.md), [the opening film](docs/opening-film.md), [the mid-campaign film](docs/meanwhile-in-the-keys.md) and [the owner's networking specification](docs/MULTIPLAYER-NETWORKING.md).

## Contents

- [The game](#the-game)
- [Content rules](#content-rules)
- [Controls](#controls)
- [Flight model](#flight-model)
- [Weapons, vessels and pilots](#weapons-vessels-and-pilots)
- [The campaign](#the-campaign)
- [Co-op and versus](#co-op-and-versus)
- [The cast and the jets](#the-cast-and-the-jets)
- [Florida](#florida)
- [Rendering on RaySynapse](#rendering-on-raysynapse)
- [Water, sky and effects](#water-sky-and-effects)
- [Cameras and dollies](#cameras-and-dollies)
- [The films](#the-films)
- [Sound](#sound)
- [Multiplayer](#multiplayer)
- [Performance and testing](#performance-and-testing)
- [Technical decisions](#technical-decisions)
- [Architecture](#architecture)
- [Repository layout](#repository-layout)
- [Getting started](#getting-started)
- [Playtest builds and CI/CD](#playtest-builds-and-cicd)
- [Milestones](#milestones)
- [Working with agents](#working-with-agents)
- [References](#references)
- [Legal](#legal)

## The game

**The story.** Admiral Rind and his Pith Armada have corked Florida's hot springs to corner the bath-orange market. Yuzu, a capybara of very few ambitions, is soaking with an orange on his head when Colonel Marmalade stops at the pool's edge. One bus ride later he is asked for his call sign with both cheeks full of vitamin C, the colonel writes down what he hears, and *Commando* flies until every spring runs again.

**The loop.** Take off, reach the theater, pick targets, puncture them with carrots, burst them with oranges, dodge what comes back, rearm beside the tanker blimp, land, and get debriefed by a colonel who is never impressed.

| Mode | Players | What it is | Lands |
| --- | --- | --- | --- |
| Campaign | 1 | Twelve missions in three acts, each replayable in either flight mode | Act 1 in Milestone 6, all in Milestone 8 |
| Squadron Ops | 2 to 16 | Co-op assaults with four flights of four | Milestone 7 |
| Versus | Up to 8 against 8 | Hot Tub Control, Crate Rush, Dogfight | Milestone 7 |
| Free Flight | 1 to 16 | All of Florida, no enemies | Milestone 3 |
| Photo mode | 1 | Pause, frame, let the light settle, keep the picture | Milestone 5 |

**Two ways to fly.** Sim gives the player the jet. Easy gives the player the intention: point somewhere, and the jet banks, trims and saves itself. Both fly the same airframe through the same air, so there is one flight model to tune.

**Pillars.**

- **Deadpan realism.** Every model, material and motion aims for a photograph. The comedy comes from what is happening, never from how it is drawn.
- **Florida, true to scale.** One coordinate system holds the whole state. Detail gathers around fourteen points of interest, and nothing stops a player from flying between them.
- **Fun in thirty seconds, deep after thirty hours.** Easy mode needs four keys. Sim mode needs all of them.
- **Slapstick, not harm.** Targets are inflatables. They hiss, sag and pop, and their crews drift down under beach umbrellas.
- **The camera is a character.** Jets are filmed from rails, cockpits and carrots, with cuts and lenses chosen like a director's.
- **Light to match the machine.** Path tracing on capable Windows cards, lighter presets and 4x MSAA everywhere else, and one set of content for all of them.

## Content rules

These rules bind every mission, line, texture, sound and store page.

1. **Comedy, not real news.** No real conflict, country, politician, tragedy or military operation is shown, named or hinted at. The one newscast in the game is invented from its fanfare to its general.
2. **No harm.** No blood, no dying, no suffering animals, and no people in the line of fire. Juice, pulp and steam are the only things that spill.
3. **Landmarks and bases are scenery, never targets.** Enemies float offshore or above them. Real structures cannot be damaged, and no mission asks a player to try.
4. **The Sunshine Skyway is treated with respect.** Its predecessor's collapse killed 35 people in 1980, and hundreds have died by suicide at the bridge ([Wikipedia](https://en.wikipedia.org/wiki/Sunshine_Skyway_Bridge)). Nothing falls from it, no pilot bails out near it, and no line jokes about it.
5. **One launch failure, on television, with nobody aboard.** CapyX's rocket falls back onto its pad in the mid-campaign news, because the owner wrote it so. It never breaks up in the sky, and no shot copies a real accident. The grapefruit rocket of mission 10 stays on its barge and deflates.
6. **Quiet places stay out.** No memorials, cemeteries, schools, hospitals or places of worship appear in a mission area, not even as background detail with a readable name.
7. **The bus ride is summer camp.** Recruits are grumpy, damp and there by choice: no guards, no fences, no fear.
8. **Original only.** No real jet, brand, logo, insignia, film line, song or game is copied. See [Legal](#legal).
9. **The bottle holds vitamin C.** Its label can be read in every close shot, the pellets give no power, and no line recommends them.

## Controls

The keyboard layout is the owner's diagram (`docs/reference/keymap.svg`, drawn for a dark page): a laptop keyboard without a number pad. Every key in it is kept. `data/input.json` holds the same table for the game, and players can rebind everything.

| Action | Keys | Gamepad | Notes |
| --- | --- | --- | --- |
| Pitch | W down, S up | Left stick | W pushes the nose down, as a real stick does; an invert switch is in the menu |
| Roll | A left, D right | Left stick | |
| Yaw | Q left, E right | Bumpers | |
| Throttle | Shift up, Ctrl down | Right and left trigger | **X** also lowers the throttle (added) |
| Carrot guns | Space, held | Bottom button | |
| CARROT-MSL | V | Right button | Needs a lock |
| Drop orange | G | Left button | |
| Flares | F | D-pad down | |
| Target lock | T | Top button | Tap for the next target; hold to keep it in frame |
| Free look | C, held | Right stick | The mouse turns the view |
| Camera | Z | D-pad up | Tap to change; hold after a launch to ride the carrot |
| Reset | R | | Tap centers trim and view; hold one second to return to the last checkpoint, never in versus |
| Landing gear | L | D-pad left | |
| Brakes | B, held | D-pad right | Air brake in flight, wheel brakes on the ground |
| Flaps | 1 up, 2 down | | |
| Trim | 3 nose down, 4 nose up | | |
| Pause | Esc | Start | The diagram draws Esc without an action (added) |
| Squad board | Tab, held | Select | The diagram draws Tab without an action (added) |

Caps Lock stays unbound, because it is a toggle that systems report differently. Flight sticks bind through RaySynapse's `joystickAxis` and `joystickButton`, and the binding screen lists every axis that moves.

**Keyboard traps, and what the game does about each.**

- **Browser shortcuts.** Browsers keep Ctrl + W and Ctrl + T for themselves, and here those mean "throttle down, nose down" and "throttle down, next target". The game's page asks for fullscreen on Play and claims its keys there: `navigator.keyboard.lock()` in [Chrome and Edge](https://developer.chrome.com/docs/capabilities/web-apis/keyboard-lock), which show a permission prompt, and `requestFullscreen({ keyboardLock: "browser" })` in [Firefox 151 and Safari 26.4 or later](https://caniuse.com/mdn-api_element_requestfullscreen_options_parameter_keyboardlock_option), where the page must also call `preventDefault()`. If the request is refused, or the player leaves fullscreen, Ctrl is unbound, the HUD shows "X slows down", and the page asks before it closes during a match. Holding Esc always leaves fullscreen; a short press pauses.
- **Language switching on a Mac.** Ctrl + Space is a [system shortcut](https://developer.apple.com/forums/thread/841799) and means "throttle down while firing" here. X avoids it, and the Mac tip in the controls screen says so.
- **Sticky Keys on Windows.** Five taps of Shift open its prompt. The Windows build follows [Microsoft's method](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/disabling-shortcut-keys-in-games): remember the player's settings at start, switch off only the shortcut and only while the game is fullscreen, and restore it on leaving fullscreen, on exit and after a crash. The browser build shows a one-time tip.
- **Key ramps.** A key is all or nothing, so each stick axis ramps to full in 0.15 s and back in 0.10 s (`data/input.json`, `feel`; design values).

## Flight model

**One jet, two layers.** The airframe is a rigid body with six degrees of freedom. Above it sits a fly-by-wire controller, and in Easy mode an autopilot above that. The code lives in `src/sim/` and knows nothing of graphics, sound or the network.

**Aerodynamics.** The starting point is NASA's [generic nonlinear aerodynamic model](https://ntrs.nasa.gov/api/citations/20140011902/downloads/20140011902.pdf), which fits eight aircraft with the same 45 terms. `data/flight/aero.json` holds the terms, two columns of values, the reference geometry and the checks below. Force and moment coefficients, with angles in radians:

```text
C_D = θ1 + θ2 α + θ3 α q̃ + θ4 α δe + θ5 α² + θ6 α² q̃ + θ7 α² δe + θ8 α³ + θ9 α³ q̃ + θ10 α⁴
C_Y = θ11 β + θ12 p̃ + θ13 r̃ + θ14 δa + θ15 δr
C_L = θ16 + θ17 α + θ18 q̃ + θ19 δe + θ20 α q̃ + θ21 α² + θ22 α³ + θ23 α⁴
C_l = θ24 β + θ25 p̃ + θ26 r̃ + θ27 δa + θ28 δr
C_m = θ29 + θ30 α + θ31 q̃ + θ32 δe + θ33 α q̃ + θ34 α² q̃ + θ35 α² δe + θ36 α³ q̃ + θ37 α³ δe + θ38 α⁴
C_n = θ39 β + θ40 p̃ + θ41 r̃ + θ42 δa + θ43 δr + θ44 β² + θ45 β³

p̃ = p b / 2V     q̃ = q c̄ / 2V     r̃ = r b / 2V
α angle of attack   β sideslip   δe, δa, δr elevator, aileron, rudder   V airspeed   b span   c̄ mean chord
```

Lift, drag and side force are the coefficients times dynamic pressure ½ρV² and wing area; moments also take the chord for pitch and the span for roll and yaw. Side force and the roll and yaw moments are odd in β, so the θ44 term takes the sign of β.

| Outside the data | What the game adds | Source |
| --- | --- | --- |
| Air | U.S. Standard Atmosphere, 1976: 288.15 K and 101,325 Pa at sea level, 6.5 K cooler per kilometer up to 11 km, 216.65 K above | Standard values |
| Angle of attack beyond −4° to 30° | A blend over 5° into a flat plate: normal force coefficient 2 sin α | Design approximation |
| Near the speed of sound | Drag rises from Mach 0.85; the jets stay below Mach 1.1 | Design value |
| Thrust | 0.6 of the jet's weight at full dry power and 0.95 with afterburner at sea level, falling with air density to the power 0.7 | Design values |
| Ground effect, wind, gusts | Induced drag falls within one span of the surface; mission weather sets the wind | Design values |

**The three jets** scale mass, inertia, wing area, thrust and control power from this base in `data/flight/jets.json`, and each must pass its own trim test.

**Fly-by-wire.** The stick asks for motion, not for surfaces.

- Pitch asks for a load factor: 1 g with the stick centered, 7 g at full pull, −2 g at full push. An angle-of-attack limit at 25° takes over when speed runs out.
- Roll asks for a roll rate, up to 240° a second on the Tangent.
- The rudder holds the nose into the airflow; Q and E add sideslip on purpose.
- Trim moves the load factor that a centered stick asks for.

**Easy mode** sets the targets that the fly-by-wire layer flies.

| | Sim | Easy |
| --- | --- | --- |
| A and D | Roll rate | Turn left or right; the jet banks up to 70° and levels itself |
| W and S | Load factor | Dive or climb, to 60° at most |
| Q and E | Sideslip | A flat nudge for aiming |
| Shift and Ctrl | Throttle, stays where it is set | Boost and slow; cruise returns on release |
| Stall | Warned at 22°; at 25° the limiter holds, lift runs out and the jet sinks | Prevented |
| Load | 7 g; the view narrows after five seconds of it | No effect shown |
| Gear, flaps, trim | By hand | Automatic |
| Landing | Flown | Lined up from the marker, then automatic |
| Guns | Lead marker | Lead marker, and the aim bends up to 1.5° toward it |
| Hitting the ground or sea | Bail out on a pool float | A rubbery bounce and a scolding |

**Steps.** The simulation runs 60 ticks a second with two physics steps per tick. A trial of the coefficients with a simple controller stayed stable from one to eight steps per tick, and with two steps a 7 g pull ended within 1% of the speed that eight steps gave.

**Checks.** `tests/sim/` compares the solver with `data/flight/aero.json`:

| Level flight at sea level | Angle of attack | Elevator | Thrust ÷ weight |
| --- | --- | --- | --- |
| 100 m/s | 6.84° | −5.82° | 0.108 |
| 150 m/s | 2.48° | −3.70° | 0.152 |
| 200 m/s | 1.04° | −2.97° | 0.256 |
| 250 m/s | 0.39° | −2.64° | 0.397 |

A steady 7 g turn at 200 m/s must cover 19.5° a second on a 589 m radius, from ω = g√(n² − 1) / V.

**Frames.** The game uses RaySynapse's axes: +X east, +Y up, −Z north, meters and radians. The aerodynamics use body axes: x forward, y right, z down. `src/sim/frames.hpp` is the only place that converts between them, with a test for each axis and rotation.

## Weapons, vessels and pilots

**Weapons.** Starting values live in `data/weapons.json` and are design values unless a source is named.

| Weapon | Behavior | Starting values |
| --- | --- | --- |
| Carrot guns | Every round is simulated: it leaves at the jet's speed plus its own and falls with gravity. Every fifth glows. Long bursts overheat the belt, which then steams | 600 m/s, 20 rounds a second, 3 s of flight |
| CARROT-MSL | Locks a target inside a cone, then steers toward where the target will be, with a limited turn rate. Flares may draw it away; it gives up after 8 s | 20° cone, 4 km, 1.2 s to lock, 4 carried |
| Oranges | Fall with drag. The HUD marks where one would land right now | 0.6 m across, 102 kg, drag coefficient 0.47; 8 on the Tangent, 24 on the Pulp Wagon |
| Flares | A shower of burning peel | 12 carried |

A real orange would fall almost straight down: from 1,000 m at 200 m/s it lands about 410 m ahead. The 0.6 m jumbo carries about 1,610 m in 17.9 s, which a player can see and aim. `tests/sim/` holds both paths.

**Rearming.** Fly beside the tanker blimp, the *Juice Box*, for a few seconds.

**Vessels** are inflatables made of chambers. Each chamber has a pressure; every puncture lets it fall, and an orange tears a hole. The pressure drives the shape: at full it is taut, then it sags, folds and pops. A vessel is out when its marked chambers are flat. Its crew leaves on umbrellas and swim rings.

| Vessel | Where | Role |
| --- | --- | --- |
| Rindcraft | Air | Nimble drones that hunt in threes |
| Pith blimp | Air | Slow gun platform with a crew that waves |
| Peelboat | Water | Fast hovercraft |
| Barge | Water | Carries launchers, crates and, once, a rocket |
| *Big Peel* | Under and on the Gulf | Submarine boss of mission 5 |
| *The Sourpuss* | Air | Rind's flagship, missions 9 and 11 |
| Citadel | Britton Hill | The inflatable fortress of mission 12 |

**Damage to the player** is juice. Hits splash the canopy, clog an intake or jam a flap, each of which clears with time or a rearm. At full juice the pilot leaves on a pool float and returns after five seconds in co-op and versus, or at the last checkpoint in the campaign.

**Enemy pilots** fly the same jets through the Easy layer, so they obey the same physics. A pilot chooses among patrol, intercept, evade, bombing run and showing off, by a score that `data/ai.json` weights. They steer around terrain and towers with height queries and sphere casts, and difficulty changes their reaction time and aim, never their physics. RaySynapse's [air paths and flocks](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/flying.md) are made for bodies that can hover, and its guide tells a jet to steer for itself, so pilots do. Gulls and pelicans use the flocks.

## The campaign

Twelve missions in three acts use all fourteen points of interest. `data/campaign.json` holds the list; each mission's script, waves and lines live in `data/missions/<id>.json`.

![The campaign map: twelve numbered missions across Florida](docs/images/campaign-map.svg)

| # | Mission | Theater | Light | What happens | Shows off |
| --- | --- | --- | --- | --- | --- |
| 1 | Wet Feet | Fort Loofah | Morning | First take-off, landing and carrots, at giant rubber ducks | Both flight modes |
| 2 | Swan Song | Orlando | Dusk | Inflatable swans blockade Lake Eola | Target lock, city reflections |
| 3 | High Tide | Tampa Bay | Noon | A barge flotilla fills the ship channels | Oranges on moving ships |
| 4 | Thread the Needle | Tampa Bay | Golden hour | A chase under the Sunshine Skyway's main span, 55 m above the water | Precision, dolly passes |
| 5 | Going Bananas | Green Banana Hole | Afternoon | The submarine *Big Peel* surfaces 80 km offshore | Open sea and spray |
| 6 | Pier Pressure | Naples | Sunset | Guard the pier builders | Defense, low sun on water |
| 7 | Neon Peel | Miami | Night | A blimp hides among Brickell's towers | City light, glass, path tracing |
| 8 | Seven Mile Dash | Seven Mile Bridge | Storm | Escort an orange convoy through a squall line | Clear shallows, storm |
| 9 | Sunset Squeeze | Key West | Sunset | The fleet battle; Rind slips away | Every weapon at once |
| 10 | T-Minus Juice | Space Coast | Before dawn | A grapefruit rocket inflates on a barge offshore | A climb above the clouds |
| 11 | Anchors A-Peel | Jacksonville | Fog | The armada corks the St. Johns River mouth | Ships in sea fog |
| 12 | Storm the Summit | Britton Hill | Sunrise | Rind's inflatable citadel stands on Florida's highest point | The finale, at a mighty 345 ft |

**The last joke is true.** Britton Hill, at 345 ft, is the [lowest high point of any U.S. state](https://en.wikipedia.org/wiki/Britton_Hill). The colonel briefs it like an assault on a great mountain.

**Shape of a mission.** Briefing (a live in-engine scene, with a mouthful of vitamin C), take-off or an air start, two to four beats, a turn that nobody saw coming, a finish, a dolly replay of the best pass, a debrief. Checkpoints fall between beats. A mission lasts as long as its beats stay fresh; the design target is 12 to 18 minutes.

**Fort Loofah** is invented. It stands on an island that does not exist in Lake Okeechobee, so training happens far from any real landmark. The opening film's barracks, the hangar menu and the free-flight start all live there.

**Progress.** Missions unlock in order. Each has three medals (finish, clean run, a hidden rubber duck) that unlock camouflage, nose art and call-sign badges, never power.

### Commando's vitamin C habit

The hero carries an amber bottle of round, brown vitamin C pellets, and it never lasts long. This is the running gag of the campaign and [canon](docs/canon.md#1-commandos-vitamin-c-habit), where the owner's words, the picture and the timing stand.

| Beat | When | How it is built |
| --- | --- | --- |
| Preflight | Every briefing: a casual mouthful | Part of the live scene |
| Dogfight | At most twice a mission, in a quiet moment: one paw flies, one shakes the bottle | 2.6 s on the pilot rig, shown in the [pilot picture](#cameras-and-dollies) |
| Boss | The reveal of *Big Peel*, *The Sourpuss* and the Citadel: the entire bottle, in one tremendous gulp | A live scene of 5 s that can be skipped |
| Idle | In the hangar or on the ramp, after 20 s without input: he shakes an empty bottle, distressed | Three variants |

`src/game/gags.cpp` reads the simulation to find its moment and never writes to it: flying, aiming and health stay as they were. The numbers are in `data/gags.json`. Real capybaras [cannot make vitamin C either](https://en.wikipedia.org/wiki/Capybara), so the habit is sound medicine.

### Meanwhile, in the Florida Keys…

Between missions 6 and 7 the game leaves the war for 44 seconds and visits a rusty trailer, a very bored viewer, and a general who is on every channel. The script is the owner's, word for word; the shots are in [docs/meanwhile-in-the-keys.md](docs/meanwhile-in-the-keys.md). The film opens on the sunset that ends *Pier Pressure*, cuts to black before Miami at night, and plants mission 10: with CapyX grounded, nobody is watching the Space Coast.

## Co-op and versus

**Squadron Ops** seats up to sixteen against the armada in four flights of four. Any flight may be empty, and the armada grows with the squad.

| Flight | Job |
| --- | --- |
| Guns | Clear the drones |
| Strike | Carry the oranges |
| Escort | Keep Strike and the tanker alive |
| Rescue | Fetch juiced pilots from the water for a faster return |

Three operations ship first, each on a theater that Act 1 has finished: the *Sourpuss* over Tampa Bay, a night defense of Fort Loofah, and a hunt for *Big Peel* in the open Gulf. Miami and the Space Coast follow with their acts.

**Versus** seats two teams of up to eight. Rooms open with any even split.

| Mode | Rules | Ends |
| --- | --- | --- |
| Hot Tub Control | Three floating tubs. A tub belongs to the team with more jets inside its ring; held tubs fill the score | At 1,000 points or 12 minutes |
| Crate Rush | Steal the other team's orange crate, which slows the carrier, and land it at home | At three crates or 12 minutes |
| Dogfight | Juice the other team | At 40 or 10 minutes |

**One flight mode per versus room.** The host picks Sim or Easy for everyone, so assists never meet raw flying. Co-op rooms may mix.

**Fair play.** All three jets are open from the first minute, medals change looks only, and friendly fire splashes without filling the juice meter.

## The cast and the jets

**Measured from life.** The models start from the real animal: 106 to 134 cm long, 50 to 62 cm at the withers, 35 to 66 kg, with coarse fur 30 to 120 mm long and no underfur, reddish brown above and yellowish below. Nostrils, eyes and ears sit high on a blunt head; there are four toes in front and three behind, slightly webbed ([Wikipedia](https://en.wikipedia.org/wiki/Capybara)).

| Character | Who | Reads as |
| --- | --- | --- |
| Commando | The player. Cadet Yuzu until his first briefing | Half-closed eyes, a dented gray helmet, an amber bottle in the harness |
| Colonel Marmalade | Commanding officer | Upright, camouflage, a chest of ribbons for unspecified events |
| Honeybell | Radio control | Headset, snack, clipboard |
| Satsuma | Guns lead | Sunglasses, immaculate fur |
| Tangelo | Strike lead | Singed whiskers, enormous smile |
| Kumquat | Escort lead | The smallest helmet in the service |
| Admiral Rind | The villain | A cape, epaulettes, a dry towel |
| The General | Citrus Command, on every channel | A gold citrus wreath on the cap, three microphones |
| The viewer | A trailer in the Keys | A torn undershirt, a remote, orange juice from the carton |

**One head, two bodies.** All characters share one head topology. The four-legged rig serves the bath and the wildlife; the upright rig serves the uniformed cast. The head carries the 52 ARKit-style face shapes and 15 `viseme_*` mouth shapes that RaySynapse's [faces](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/faces.md) and [speech-driven mouths](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/speech.md) read by name. Human shapes are translated to a muzzle in `art/characters/head/shape-notes.md`: a smile lifts the cheek pads, a frown lowers the brow pads and folds the ears, surprise flares the nostrils.

**The gulp** needs more than the 52 shapes: `cheeks_full`, `gulp_01` to `gulp_04` for the lump that travels down the throat, and a jaw that opens as far as in [the owner's picture](docs/reference/commando-vitamin-c.png). The bottle is a prop with two controls, `cap` and `fill`. While it is out, the left paw's target moves from the throttle to the bottle and back, and the throttle keeps its setting.

**Fur** is drawn with RaySynapse's [hair shading](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/hair.md) on shells, with cards at the cheeks, neck, rump and brow, because the renderer grows no strands. The two films use real strands from the same groom. Wet fur is a second material state: darker, clumped, smoother.

**Moving parts.** Ears, cheek pads, bellies and dewlaps swing through RaySynapse's [swinging parts](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/swinging-parts.md). Under load factor the cheeks sag; inverted, they do the opposite.

**The jets** are original. None copies a real aircraft's outline, panel lines or name.

| Jet | Role | Flies like | Silhouette |
| --- | --- | --- | --- |
| Tangent | Light fighter, the default | Quick to roll, tight in turns | Short, a cranked delta wing, one intake under a stubby nose |
| Pulp Wagon | Strike | Steady and slow, carries the most oranges | Straight wings, two engines high on the back, a belly like a crate |
| Zephyr Peel | Interceptor | Fastest, first to run out of speed in a turn | Long, thin wings, one tall fin |

Each jet rig exposes named controls that the simulation drives through `src/art/jet_rig.cpp`: `elevon_L/R`, `rudder_L/R`, `flap_L/R`, `airbrake`, `gear`, `gear_doors`, `canopy`, `nozzle`, `belt`, `rack_01..24`, `stick`, `throttle`, `pedals`, and every cockpit needle. The pilot's paws follow stick and throttle by inverse kinematics.

**From Blender to the game.**

1. Model, unwrap and texture in Blender 5.1, in meters, with real thickness on every panel edge the camera can reach.
2. Bake wear, seams and dirt from geometry. Paint decals on a separate layer so nose art can change.
3. Rig with the control names above; animate only what the simulation does not drive (idle, salute, bail-out, panic).
4. Export glTF binary into `art/export/`. `pnpm art` checks it, then either copies it to `models/`, which the build imports and the game loads at start, or runs RaySynapse's importer and writes a pack into the theater's folder, loaded on arrival.
5. `./dev shot` takes the same five pictures of the asset in three lights; the pull request shows them beside the reference.

Detail comes from the sculpt, not from a number: the importer builds its own [simpler versions and streamed clusters](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/virtual-geometry.md), and frame time on the reference machine is the only limit.

### Where assets come from

| Source | Used for | License in `.prov.yaml` |
| --- | --- | --- |
| Our own work in Blender | Capybaras, jets, vessels, weapons, landmarks, every rig and animation | `original`; the `.blend` stays beside the export |
| Image generation | Camouflage, nose art, posters, decals, sources for materials | `generated-image`, with prompt, tool and date; no brands, faces or real insignia |
| [Poly Haven](https://polyhaven.com/license), [ambientCG](https://docs.ambientcg.com/license/) | Concrete, sand, metal, bark, study skies | `CC0-1.0`, with the page it came from |
| [NVIDIA SimReady](https://huggingface.co/datasets/nvidia/simready-assets/tree/main) | Props for the hangar, the barracks and the harbors | `CC-BY-4.0`, with one line each in `CREDITS.md` |
| U.S. public data | Terrain, sea floor, land cover, building heights | `US-public-data` |
| Reference photos | Measuring and matching only | None: they stay links in the dossier |

**From the NVIDIA collection,** start with `storage_crate_plasticBlack_a01`, `automotive_wheelChock_a01` for the ramp, `airSystem_compressor_a01` for the hangar, `appliance_radio_old_a01` and `appliance_fan_vintage_a01` for the barracks, and the pallets, drums and orange that the research found beside them. The set holds 3,285 props in 506 GB, so fetch single folders, never the whole. No carrot turned up in the folders we opened; the star of the show is modeled by hand.

**Every prop passes through Blender.** Levels take `.glb` only, and RaySynapse [reads](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/import-support.md) just UsdPreviewSurface and simple MaterialX or OpenPBR materials from a USD file. In Blender, MDL materials become principled ones, simulation parts are removed, and the prop gets the wear and light of its set.

## Florida

**One map.** Everything is placed in [EPSG:3086](https://epsg.io/3086), Florida GDL Albers, in meters: about 776 km from west to east and 739 km from south to north. `data/pois.json` holds the fourteen points of interest and eleven theaters, already projected. Key West to Britton Hill is 840 km, 56 minutes at 250 m/s.

**Theater coordinates.** Inside a theater the game uses x = east − theater east, y = height above sea level, z = −(north − theater north). `src/world/geo.cpp` converts, and a test sends every point of interest there and back.

**Corrections to the supplied bundle** (the original stays in `docs/reference/`):

- **Images.** None of the 14 Wikimedia links works: their paths fail the site's own naming rule, and the two we opened returned "not found". Reference photos are collected again in each dossier, with their page and license.
- **Green Banana Hole** moves 31 km south to its [published position](https://en.wikipedia.org/wiki/Green_Banana_Hole). Its rim is 47 m under water, so mission 5 supplies its own spectacle: a ring of green light under the surface that belongs to *Big Peel*, not to the sea.
- **Naples Pier** is shown as it is, [under reconstruction since January 2026](https://www.fox4now.com/naples/naples-pier-rebuild-officially-begins-more-than-three-years-after-hurricane-ian). If the new pier opens before release, the theater is updated.

**Rings.** From 1,000 m up the horizon is 113 km away, and from 5,000 m it is 252 km. The world is therefore loaded in rings.

| Ring | Tile | Height every | Color and cover | Loaded |
| --- | --- | --- | --- | --- |
| Base | Whole state, one grid of 3,881 by 3,697 heights | 200 m | Land-cover tint, a distance field for a smooth coastline | Always |
| Region | 32 km | 40 m | Four blended layers by land cover | Around the jet, anywhere |
| Theater | 16 km | 10 m | Four blended layers plus aerial color | Around the points of interest |
| Hero | Hand-made | — | Modeled buildings, bridges, piers, boats, trees | Inside a theater, by distance |

A theater tile is 1,601 by 1,601 heights, 5.1 MB before compression, and a jet at 250 m/s crosses it in 64 seconds. Tiles share their border row, so seams match by construction. Heights are 16-bit codes with 0.1 m steps, deflate-compressed.

**The map pipeline** is `tools/map/`, in Python with GDAL and PROJ. It runs on an artist's machine, never in CI, and its outputs are committed as tiles with a record of every input file.

1. **Fetch** the raw data into `art/map/raw/` (not committed): [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) heights, [NOAA CUDEM](https://catalog.data.gov/dataset/continuously-updated-digital-elevation-model-cudem-1-9-arc-second-resolution-bathymetric-topogr4) sea floor, [Annual NLCD](https://www.usgs.gov/centers/eros/science/usgs-eros-archive-land-cover-annual-nlcd-conus-and-hawaii-impervious) land cover, [NAIP](https://developers.google.com/earth-engine/datasets/catalog/USDA_NAIP_DOQQ?authuser=2) aerial color.
2. **Warp** to EPSG:3086, for example `gdalwarp -t_srs EPSG:3086 -tr 10 10 -r bilinear`.
3. **Join** land and sea floor along the coast in one height datum, NAVD88, after reading it from each file's header. The sea surface stands at 0 m.
4. **Classify** land cover into the four terrain layers of the theater: sand, grass and scrub, wetland, built ground.
5. **Raise the city.** For Brickell, building points (class 6) in the [2018 Miami-Dade lidar](https://www.fisheries.noaa.gov/inport/item/64464) give footprints and heights. Towers finished since then are modeled from references.
6. **Cut** tiles, write `manifest.json` with checksums, and render a contact sheet for review.

**Data terms.** The owner's brief lists CC0 assets; U.S. public data goes beyond that list and was marked approved in the research document on 29 December 2026. `CREDITS.md` names USGS, NOAA, USDA and Miami-Dade County. OpenStreetMap and Microsoft's building footprints stay out, because their share-alike terms would reach the game's map files.

**Dossiers.** No theater is built without `docs/references/<theater>.md`, from the template there: what makes the place recognizable from the air, materials, light, plants, sounds, dimensions with sources, what must be left out, and photo links with licenses.

## Rendering on RaySynapse

RaySynapse supplies the renderer, window hosts, input, sound, physics, terrain, sky, saves and tools for both builds. The game starts from its [starter project](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/examples/starter/README.md) and adds content, rules and four fork patches.

**Presets.** They extend the Low, Medium and High levels in the starter's `raster.hpp`. The Performance to Cinematic names match Hold My Hand.

| Preset | Runs on | Sun and bounce light | Water | Live volumes | Scene samples | Upscaling |
| --- | --- | --- | --- | --- | --- | --- |
| Performance | Both | Low: one 512² sun map, no bounce, fixed exposure | Sky reflection, foam | Coarse | 1, or 4 with MSAA on | Allowed |
| Balanced | Both | Medium: three 1024² cascades, bounce probes, automatic exposure, bloom | Screen reflections | Coarse | 1, or 4 with MSAA on | Allowed |
| High | Both | High: four 1024² cascades, bounce probes, ray-traced sun and lamp shadows where the card can | Screen reflections, one mirrored plane on calm water | Full | 1, or 4 with MSAA on | Allowed |
| Cinematic | Both | As High, always at full resolution, focus and motion blur on | As High | Full | 4 | Off |
| Path Traced | Windows with DXR 1.1 | Sun, sky, lamps and bounces all traced | Traced reflection and refraction | Full, laid over by depth | 1, accumulated | Allowed |

- **4x MSAA** (`Quality::sceneSamples = 4`) is a switch in the menu for the first three presets. Upscaling needs [one sample](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/game-api.md#which-features-work-together), and so does a Pipeline that only has it prepared, so turning one on turns the other off and says why. A mirrored plane at four samples can show [hard edges](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/reflections.md), so the Rendering Engineer compares it with the screen path per theater.
- **Changing preset.** Performance, Balanced and High switch on one prepared Pipeline, as the starter's levels do. The sample count is fixed when a Pipeline is made, so MSAA and Cinematic change only from the menu or a loading screen.
- **First start** uses Auto. The browser and the Mac app start with Performance lighting. The adapter sets the initial pixel budget. Auto keeps that lighting through the briefing and into flight, then reduces the scene size if the engine measures sustained late frames. The title menu keeps its own text resolution. An explicit preset in Options or the browser address takes priority. With upscaling Off, the browser and Mac app defer its graphics programs until you first enable it. The menu holds its picture during that switch. A saved upscaling choice is ready at startup. See the [browser measurements](docs/perf/S2-browser.md).
- **Browsers** need WebGPU. RaySynapse has run in Chromium, Edge and Firefox on Windows and in Chromium and Safari on a MacBook Air M5 ([devices](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/devices.md)); phones and Linux are untested. A browser without WebGPU gets the engine's explanation page before any large download, with a link to the Windows build.

**Set-up.** The starter's `prepared()` reserves shadows, bounce probes, reflections and bloom for all of its levels at once, and `select()` picks among them while the game runs. `CMakeLists.txt` turns on `GAME_UPSCALING` for the upscaling menu and `GAME_STREAM_MODELS`, so large models leave their fine detail on the disk or the server until the camera needs it. The game adds what stays fixed for the life of a Pipeline:

```cpp
// src/render/setup.cpp
auto q = raster::prepared(sky, world->stage.scene());
q.reversedDepth = true;                     // Precision from the cockpit to the horizon.
q.openSky = q.weather = true;               // Sun, moon, clouds, storms, rain and wet ground.
q.volumes = 16;                             // Live fire, steam and smoke at once.
q.screenReflections = true;                 // The mirrored planes need it too.
q.reflectionPlanes = world::mirrors();      // Every calm-water rectangle in the game. Patch 1 moves them.
q.lobes = q.scatterBlur = true;             // Canopy glass, fur, skin, eyes.
q.shaders = {"terrain_layers", "sea", "calm_water", "inflatable", "juice"};
q.sceneSamples = cinematic || msaa ? 4 : 1;
if (q.sceneSamples == 4) q.upscale.reset(); // Prepared upscaling, even switched off, holds the scene at one sample.
q.pathTracing = pathTraced;                 // Fork patch. Refused elsewhere, with a reason.
```

Two costs change with the preset instead. Performance and Balanced give each live volume an eighth of the cells through `Volume::cells`, and Performance draws glass and fur as plain materials through `Effects::disableLobes`.

After every draw the overlay reads `rayShadows()`, `reflectionState()`, `temporalState()`, `upscaleState()`, `volumeState()`, `openSkyState()` and the fork's `pathTracing()`, so a screenshot always says which technique drew it.

**Sun shadows follow height.** The stock levels draw sharp shadows to 40 or 80 m and coarse ones to 320 m. `src/render/sun.cpp` calls `setSunCascades` as the camera climbs, from 80 m of sharp shadow on the ramp to 2 km of it at 1,000 m, with far maps to 8 km, so towers and blimps always throw a shadow on the ground.

**Camera range.** Near 0.1 m, far 400 km, reversed depth. The range never changes in flight, because the director shares one near and far distance between all cameras.

### Fork patches

Each patch lives on the fork's `aerialcommandos` branch, takes caller data and no game content, has tests on both players, follows RaySynapse's [contributor rules](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/AGENTS.md) (an enhanced technique lands with its fallback) and is offered upstream. The [patch log](docs/engine/patches.md) records purpose, tests and upstream status. Review the decisions and log each commit before advancing the fork. The build takes its exact revision from [raysynapse.json](raysynapse.json).

| # | Patch | What it adds | Accepted when | Milestone |
| --- | --- | --- | --- | --- |
| 1 | Origin shift that keeps the picture | One call moves the Stage, terrain, director, trails, particles, volumes, lights, mirrored planes and the Pipeline's record of the last frame by the same offset, together with `physics::World::shift` | A flight across a shift matches the same flight without one, within `./dev compare`'s normal limits, and `cameras.why()` reports no cut | 1 |
| 2 | Terrain tiles from disk | A tile set that shares one pool of chunk slots, loads in the background through `Residency`, joins borders, swaps layer textures without waiting for the graphics card, and answers `height`, `normal` and `raycast` across tiles | A 300 m/s flight over 200 km shows no seam, no hole and no frame longer than twice the usual one | 3 |
| 3 | Effects behind clouds | Glass, particles, trails and live volumes fade by the cloud between them and the eye | A burning blimp behind a cumulus disappears on both players and at every sky level | 5 |
| 4 | Path tracer | `Quality::pathTracing` and `Effects::pathTracing`, described below | The tests below pass and photo mode ships | 5, play in 8 |
| 5 | Reflection bindings | Release the bindings that refer to a reflection image when its view changes | Manual and automatic tier changes work with 1× and 4× sampling without using a destroyed texture | 3 |
| 6 | Camera velocity | Let each shot supply the velocity of its subject to the director | Uneven frames, banks and missile rides preserve the shot while jumps still cut | 3 |
| 7 | Moving light probes | Update overlapping cells during continuous flight and blend in fresh light as samples arrive | The pilot stays evenly lit at short and long frame intervals across a change of origin. A jump still resets the lighting | 3 |
| 8 | Origin resets | Clear consumed shifts and volume offsets explicitly on every compiler | Only the leading view consumes a shift, and a second submission leaves the cells in place | 3 |

Patch 1 exists because the engine's [physics guide](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/physics.md) asks for a cut on every shift, and cuts reset the picture's history. Physics is exact to a millimeter within 8 km of the origin, so the world shifts by whole meters whenever the jet passes 4,096 m, about every 16 seconds at 250 m/s.

### Path tracing

Upstream RaySynapse 0.1.0-alpha.13 has no path tracer. Its DXR mode, `Quality::tracing`, stops after [one bounce](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/engine/device/README.md) and [refuses](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/game-api.md#raster-option-reference) the open sky, weather, live volumes, glass and fur, so the game leaves it off. The still renderer shares the engine’s acceleration structures and issues its own ray queries (`engine/device/shaders/path-surfaces.slang`). Browsers offer no ray queries: the W3C group's [proposals](https://www.w3.org/groups/wg/gpu/activity/2026/) of October 2026 are still under discussion. The patch therefore targets Direct3D 12 with DXR 1.1 and leaves the raster presets untouched.

1. **Raster first.** The normal pass writes depth, normals, materials and motion at one sample.
2. **One set of trees.** The engine's [ray-traced shadows](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/ray-traced-shadows.md) already keep a tree per mesh, share it between copies and refit animated bodies. The patch reuses them and adds terrain tiles, the sea surface and alpha-tested leaves.
3. **Trace** with inline ray queries in compute. At each hit: sample the sun, the open sky, lamps and explosions directly; choose the next direction by the material; stop dark paths early. Three bounces in play, eight in photo mode (`data/presets.json`).
4. **Materials** match the raster ones: metal and roughness, clear coat, glass, skin scattering, fur, and water with Beer–Lambert absorption.
5. **Denoise** diffuse and glossy light apart, guided by motion, depth and normals, then hand linear light to the engine's exposure and tone curve.
6. **Lay over** clouds, volumes and particles from raster by depth, with the clouds' shadow on the traced ground.

| Denoiser | Role | Status on 29 December 2026 |
| --- | --- | --- |
| The fork's spatial and temporal filter | Default on every card | To be written, MIT like the engine |
| DLSS Ray Reconstruction | Option on NVIDIA RTX | RaySynapse ships an [experimental adapter](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/engine/device/d3d12/upscale/README.md); NVIDIA's runtime files have their own terms, which the owner reads first |
| FSR Ray Regeneration 1.2.1 | Option on Radeon | In AMD's [MIT-licensed SDK](https://gpuopen.com/manuals/fsr_sdk/getting-started/) |
| Intel Open Image Denoise 3 | Watch | [Alpha](https://wccftech.com/intel-open-image-denoise-3-0-alpha-brings-ai-powered-ray-reconstruction-with-amd-and-nvidia-gpu-support-coming-soon/), Intel XMX cards only; other vendors are targeted for 31 March 2027 |

**Order of delivery.** Photo mode comes first (Milestone 5): the camera rests, samples add up, and the picture converges. Path Traced becomes a play preset in Milestone 8 only if the reference machine holds 33.3 ms at the 95th percentile after upscaling. Otherwise it stays a photo mode, and the menu says so.

**Tests.** A closed room of one reflectance must reach the analytic brightness; a white object in a white room must vanish; two runs with one seed must match; and the converged photo of the look-dev scene must match a Blender Cycles render of the same glTF within a stated tolerance.

**What a card without DXR sees.** The Path Traced entry is present, disabled, with the engine's reason under it.

## Water, sky and effects

**Coastal color.** Follow the [owner's direction](docs/canon.md#addendum-b-florida-coastal-water). Keep the sea clear and bright turquoise-blue off Southwest Florida and along the Southeast coast through mid Florida. Blend gradually toward Atlantic brown on approach to the Panhandle or Jacksonville. Sample the water at its geographic position so that crossing a tile, shifting the origin or turning the camera never moves the transition. Let depth and absorption reveal the bottom in the shallows. Both the material shader and the path tracer reflect the sky and surroundings over that same water. Measure the coastal flight in Electron with WebGPU on Metal against a 60 Hz target on macOS.

**The sea** starts from a shared sum of Gerstner waves with ω² = g k tanh(k D) ([Tessendorf](https://jtessen.people.clemson.edu/reports/papers_files/coursenotes2004.pdf)). `data/sea/<theater>.json` lists each wave's length, height and heading; `tools/sea/` writes the same table into C++ for RaySynapse's [`Water`](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/floating.md) and into Slang for the surface, so barges ride the waves that players see. Its clock is the match clock, so all players share one sea and nothing about it is sent.

**Wave variation.** Vary the strength, spacing and direction of wave groups across open water. Mix longer swells with short wind ripples. Let distant detail fade before it shimmers and retain calmer patches between crests. The owner allows departures from the base formula to break up repetition. Check the surface from a low pass, a climb and a bank in the sun. Reflections, foam and floating objects should respond to the same sea, even after an origin shift or a pause in Photo mode.

| Part | How |
| --- | --- |
| Surface | Rings of grid around the camera, moved in `materialVertex`, in theater coordinates so an origin shift never moves a wave |
| Transparency | The engine's [clear-water method](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/recipes/clear-water.md): `behind()` and `behindAlong()` for refraction, absorption that takes red first, the real NOAA sea floor below |
| Reflection | Sky, then the screen trace, then the mirrored plane for calm water: the hot spring, Lake Eola, hangar floors after rain. The engine takes the list of planes when the Pipeline is made and mirrors the nearest |
| Foam | Where the water is thin, where a crest is steep, and in wakes painted into one of the engine's host pictures |
| Splashes | `Water::splashes()` starts spray, a ring and a sound |

**The sky** is RaySynapse's [open sky](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/open-sky.md), placed by the theater's latitude, longitude, date and hour through `placeSky`, with haze set for Florida's humid air. Each mission has a sky in `data/skies/`; weather blends over 20 seconds or more. Lightning stays under the engine's cap of 30 flashes a minute and has an off switch.

**Effects** share one vocabulary, and presets change density, never the event.

| Event | Beats |
| --- | --- |
| Carrot hit | Thud, a carrot stands in the skin, a hiss, a thin jet of steam |
| Orange hit | Wet burst, ring of pulp, a rip, steam, sagging panels |
| Pop | A bright snap, flapping skin, confetti of peel, crew on umbrellas |
| Orange on water | A crown splash, orange foam that fades in ten seconds |
| Afterburner | Shock diamonds, heat haze, a light on the tail |
| Contrails | `fx::Trail` ribbons behind jets above a set height and at the wing tips under load; the open sky's own `highClouds.trails`, four at most, for old ones that widen and fade far above |

Live volumes keep their boxes along the world's axes, so they serve bursts and wrecks that stay put. Anything that moves with a jet is a trail or a particle. When more than sixteen volumes are wanted, the nearest and largest on screen win and the rest fall back to particles.

## Cameras and dollies

Every camera is an offer to RaySynapse's [director](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/game-cameras.md): a name, a priority, seconds to blend in, seconds to blend out. The highest priority has the picture. `src/camera/` holds the rigs and `data/cameras.json` their numbers.

| Camera | Priority | Blend | Rig |
| --- | --- | --- | --- |
| Chase | 0 | — | The game's own `State`: behind the flight path, late on the roll, wider and farther with speed |
| Cockpit | 0 | 0.35 s | `within(jet, view)`, with a head that leans into load |
| Free look | 1 | 0.2 s | An angle added to either view |
| Target | 1 | 0.4 s | Jet and target in one frame |
| Carrot | 2 | 0.25 s in, a cut out | Behind the missile until it hits or gives up |
| Dolly | 5 | A cut | `Rail`: the point on the track nearest the jet, 85 to 200 mm lens, 180° shutter |
| Film | 10 | A cut in, 0.8 s out | `Film` shots from Blender |
| Photo | 20 | 0.5 s | `Fly`, with lens, focus, shutter and roll |
| Pilot | In the HUD; 8 in a boss reveal | 0.3 s | On the instrument panel, looking back at Commando, 20 mm: the framing of [the owner's picture](docs/reference/commando-vitamin-c.png) |

**Dolly tracks** are the signature shot. Each theater's level file holds curves named `rail.<name>`, drawn in Blender and exported as points with a custom property for lens and height range. Take-offs, landings, medal passes and the mission replay pick the nearest free rail. In versus they run only in the kill replay, never over a live jet.

**The pilot picture** opens beside the captions when Commando reaches for his bottle and closes after the gulp. It is a live [second view](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/display.md#show-a-live-view-in-the-hud) of 640 × 360, half that on Performance, whose draw policy leaves out everything but the pilot, the cockpit, the player's jet and the sky. In cockpit view the bottle also rises into the lower left, and the view itself never moves.

**In-game scenes** (briefings, openings, endings) are Blender cameras bound to timeline markers, which the engine imports as [film shots](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/film-shots.md). `film.passed(seconds)` starts lines, doors and engines on time. Every scene can be skipped.

**Speed.** At 250 m/s the camera moves 4.2 m per frame at 60 frames a second. The director treats an unexplained change of more than 0.25 m as a cut, so the rigs must receive exactly the elapsed time that the interpolated jet used. A test flies each rig at 330 m/s with uneven frames and expects no guessed cut.

**Comfort.** `Director::comfort` drives three sliders (shake, motion blur, focus blur) that reach zero; field of view runs from 60° to 110°; horizon lock, a steady cockpit and reduced effects are one switch. First- and third-person views are always both available ([Xbox Accessibility Guideline 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117)). Nothing flashes [more than three times in any second](https://www.w3.org/WAI/WCAG21/Understanding/three-flashes-or-below-threshold).

**HUD.** Speed, height, heading, throttle, load, juice, weapons, lock, lead and impact markers, a round radar and the squad. Friend and foe differ by shape as well as color. Knots and feet by default, metric in the menu. Captions are on by default, with speaker names. The pilot picture is one of the reduced effects, so the same switch removes it.

## The films

Two films are rendered in Blender Cycles with the game's own characters. Everything else (briefings, boss reveals, endings) plays live in the engine.

| Film | Plays | Length | Shots, lines and cues |
| --- | --- | --- | --- |
| *Bath Time's Over* | At the start of every New Campaign | 90 s, eight shots, 2,160 frames | [docs/opening-film.md](docs/opening-film.md) |
| *Meanwhile, in the Florida Keys…* | Between missions 6 and 7 | 44 s, seven shots, 1,056 frames | [docs/meanwhile-in-the-keys.md](docs/meanwhile-in-the-keys.md) |

- **They are previsualized in the engine.** The same Blender cameras play as a RaySynapse film with gray models, so timing, framing and sound are locked before the long render starts.
- **Each ships as one MP4,** H.264 video with AAC sound, 1920 × 1080. RaySynapse plays no video, so each host does: a `<video>` element above the canvas in the browser, [Media Foundation](https://learn.microsoft.com/en-us/windows/win32/medfound/supported-media-formats-in-media-foundation) on Windows. `src/film/player.hpp` is the shared interface.
- **Playback.** Captions start on. Hold any key for one second to skip. The game loads during the film. New Campaign plays the opening, Continue resumes the saved flight and Extras lets you watch the film again. The Keys film plays once at the midpoint and then joins Extras.
- **Only finished films play.** The developer camera edit stays in scripted captures. Until the completed Cycles lighting, animation, grading, stereo mix and captions pass review, New Campaign starts at the live briefing. On a decoder failure the campaign proceeds to the briefing and a screening returns to Extras.

H.264 is a patented format that [may carry royalties](https://developer.mozilla.org/en-US/docs/Web/API/WebCodecs_API/Codec_selection); the owner checks this before any sale.

## Sound

The **Sound Director** owns every sound, line and note, made with [ChatGPT's sound generator](https://help.openai.com/en/articles/20001764-generating-sound-in-chatgpt-and-codex) inside Codex and played through RaySynapse's [mixer](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/sound-mix.md). [docs/sound-bible.md](docs/sound-bible.md) holds the cast, the cue sheet, prompts, file names and the mix.

- **How it is made.** The generator has no API, so the Sound Director runs as a Codex task on a paid plan, generates several takes per cue, keeps one and logs it. Taste needs ears: an agent that cannot hear measures the takes, drops the broken ones and puts the rest on an audition page (`pnpm sound:audition`) for the owner to choose from. CI only checks files; it never makes sound.
- **What it cannot do** shapes the plan: it clones no voice, takes no audio as input and writes no lyrics. Each character's lines are generated in long takes in one sitting and cut; a capybara layer and a radio filter bind them. If a character stops sounding like one person in the listening test, a human records the part.
- **What may ship.** Output of the sound generator, under OpenAI's [terms](https://www.openai.com/policies/terms-of-use/). Never a recording of ChatGPT's voice mode, whose output is [for non-commercial use only](https://openai.com/policies/service-terms/). The watermark stays in, and the credits disclose generated sound.
- **Formats.** 48 kHz Ogg Vorbis for music, ambience and speech, WAV for short effects. RaySynapse plays WAV, Ogg Vorbis and MP3.
- **The signature.** The rattle of Commando's bottle is three shakes in one fixed rhythm, heard half a second before anything is seen. Engines dip for it as they do for the radio, and no other sound may resemble it.
- **Score.** Each piece exists in a calm, a fight and a finale version at one tempo; `sounds.music(next, {.when = When::bar})` changes between them on the bar.
- **Mix.** Music ducks under speech; engines dip only above 2,500 Hz under radio; the weapons group is held below a set peak; flybys use Doppler; menus and underwater have saved mixes. The volume sliders are master, music, effects, speech and menus.
- **Mouths.** `sounds.mouth(voice)` drives the face shapes from the line that is playing, in every language and with no extra files.

## Multiplayer

The owner's [networking specification](docs/MULTIPLAYER-NETWORKING.md) is the contract: a player-hosted, authoritative star over WebRTC data channels, with a Cloudflare Worker and Durable Object as the room directory. This section adds only what the game needs on top of it. Where the two differ, the specification wins until an ADR says otherwise.

```mermaid
flowchart TB
  DIR["Room directory<br/>Cloudflare Worker and Durable Object<br/>codes, slots, roster, connection offers"]
  HOST["Host: the match authority<br/>simulation at 60 ticks a second<br/>Windows build, or a browser tab in front"]
  G1["Guest 1"]
  G2["Guests 2 to 14"]
  G3["Guest 15"]
  TURN["TURN relay<br/>only if a direct link fails"]
  DIR -. "offers and answers" .- HOST
  DIR -. "join by code" .- G1
  HOST == "inputs up, snapshots down" === G1
  HOST === G2
  HOST === TURN
  TURN === G3
```

**Who can host.** Any build can. The Windows build is recommended for more than eight players, because it holds its connections through [libdatachannel](https://libdatachannel.org) (C++17, MPL 2.0) and never sleeps like a browser tab. The browser build uses the page's own `RTCPeerConnection`. Both sit behind `src/net/transport/`, so rooms mix builds freely.

**A hidden host cannot simulate.** Chrome checks a hidden page's timers [once a second](https://developer.chrome.com/blog/timer-throttling-in-chrome-88) even with a data channel open. When a browser host is hidden, it sends one "paused" message; every guest freezes with a notice. After ten seconds the match ends as the specification's host-loss case.

**Snapshots** follow the specification's binary, versioned, sequenced format, 20 to 30 a second.

| Part | Bits | Notes |
| --- | --- | --- |
| Header | 128 | Protocol version, message type, match epoch, sequence, host tick, last input seen, 32 acknowledgment bits |
| Slot and state | 16 | Slot, gear, brake, flares, afterburner, stall, lock |
| Position | 3 × 24 | Steps of 1/128 m around the theater's center, 131 km across |
| Orientation | 35 | The three smallest parts of a quaternion, 11 bits each, and which one is missing |
| Velocity | 3 × 14 | Steps of 1/16 m/s |
| Turn rates | 3 × 10 | For extrapolation |
| Throttle, surfaces, juice | 6 + 15 + 7 | What other players see move |

One aircraft is 223 bits, sent as 28 bytes. Sixteen and the header are 464 bytes, inside the specification's 512-byte planning figure: 1.84 Mbps of upload for the host at 30 snapshots a second to 15 guests. Co-op adds vessels, nearest and most dangerous first, up to a hard limit of 1,200 bytes per message, which is 4.32 Mbps. The lobby measures the host's upload before it offers sixteen seats.

**What travels as an event.** Reliable: mission beats, score, pops, joins and leaves. Unreliable but repeated in three messages: a carrot burst (time, place, direction, count, seed), an orange drop, a flare release. Every machine flies those shots itself for the picture; only the host decides what they hit. Missiles are sent as entities while they live.

**Prediction.** The local jet runs the same `src/sim/` code ahead of the host and replays unacknowledged inputs when a snapshot disagrees; small errors fade over 0.15 s, large ones snap with a camera cut. Other jets are drawn 100 ms in the past between two snapshots, and extrapolated for at most 250 ms.

**What a room fixes at the start:** build version, theater, mission seed, weather seed, clock, flight mode, teams. The sea, the clouds and the crowds follow from those, so they cost no traffic.

**Room service.** `services/room-directory/` holds the Worker, one SQLite-backed Durable Object per room and its tests, written in TypeScript against the specification's routes. It runs locally with `pnpm rooms` for all development. Deploying it needs the owner's Cloudflare account and yes. TURN stays off until the owner approves the billing: it is free for the [first 1,000 GB a month](https://developers.cloudflare.com/realtime/turn/faq/) and then charges without a hard stop.

**Stages.** The specification's P0 to P3 land in Milestones 4 and 7. The shipped cap is the largest room that completes a measured match on real networks: 4, then 8, then 16. Ranked play (P4) is outside this plan.

**Privacy.** Direct links reveal players' internet addresses to the host. The lobby says so before the first join and offers relay-only play once TURN is on.

## Performance and testing

Speed is judged as frame time on machines the owner names in `docs/perf/machines.md`, never as a content limit. The goals follow RaySynapse's [qualification gate](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/qualification.md).

| Goal | Measured |
| --- | --- |
| Performance to Cinematic: 95 of 100 frames within 16.67 ms and 99 of 100 within 20 ms on the graphics card, on each preset's reference machine | `./dev measure --budget 16.6` with a scripted flight per theater |
| Path Traced in play: 95 of 100 frames within 33.3 ms after upscaling | The same flights |
| Streaming: no frame longer than twice the usual one when a tile arrives | A 200 km flight at 300 m/s |
| Host: 60 ticks a second with sixteen players, with a quarter of each tick to spare | The host's own log in a full match |
| Memory: the browser build's WebAssembly memory stays under 1.6 GB in every theater; it stops growing at 2 GB unless the build raises that | The profiler's memory list |

| Test | Runs on | Proves |
| --- | --- | --- |
| `tests/sim` | CI on Linux and Windows | Trim, turns, orange paths, frames, weapons, vessel pressure, mission rules |
| `tests/replay` | CI, native and WebAssembly under Node | One recorded flight ends within 1 cm and 0.01° on both builds |
| `tests/net` | CI | Encoding round trips; damaged, stale, repeated and oversized messages are refused; prediction converges under 150 ms of delay, 40 ms of jitter and 3% loss |
| `services/room-directory` tests | CI with local emulation | Simultaneous joins never seat a seventeenth player; expiry; rate limits; reconnects |
| `tests/world` | CI | Every point of interest converts there and back; tiles share borders; checksums match |
| Fork patches | The fork's CI, then the owner's machines | Each patch's tests, and RaySynapse's own suite |
| `pnpm play` | The owner's machines | `./dev check --all --json`, then a scripted flight per theater with pictures compared to the last approved ones |
| Real rooms | Several homes and networks | The specification's measurements at 4, 8 and 16 players |
| Comfort | Captured frames | Flashes stay under three a second; every slider reaches zero |

**CI cannot play the game.** Hosted machines have no graphics card, and the engine's software path [loses its device after a few frames](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/errors.md). CI proves that both players build, package and pass every test that needs no screen. A person or an agent on the owner's hardware proves that they play. A Mac covers the browser build; the Windows build and path tracing need a Windows PC with a DXR 1.1 card.

## Technical decisions

Changing one needs an ADR in `docs/decisions/`.

| # | Area | Decision | Why |
| --- | --- | --- | --- |
| D1 | Engine | RaySynapse 0.1.0-alpha.13 through a pinned fork | The owner's choice; an alpha changes weekly, a pin does not |
| D2 | Start | The engine's starter project and its `./dev` commands, not a build of our own | Builds, imports, packages, plays and measures both players today |
| D3 | Engine changes | Four generic fork patches, tested on both players and offered upstream | Keeps upgrades possible |
| D4 | Builds | Direct3D 12 and WebGPU from one codebase; no WebGL | RaySynapse's two players and its own rule |
| D5 | Path tracing | Fork patch on DXR 1.1; photo mode first, play when measured | Neither player has it, and browsers have no ray queries |
| D6 | Anti-aliasing | 4x MSAA as a switch; never together with upscaling | The engine's sample rules |
| D7 | Map | One projection for the state, streamed rings, eleven theaters | True scale without storing what nobody sees |
| D8 | Map data | U.S. public data only, no share-alike sources | Free to ship inside the game |
| D9 | Flight | NASA's generic model under fly-by-wire; Easy is an autopilot on the same jet | One model, two ways to play |
| D10 | Simulation | Plain C++ in `src/sim/`, 60 ticks a second, two steps per tick, no engine headers | Runs in tests, in a host and one day on a server |
| D11 | Weapons | Every shot simulated; hits decided by the host | Readable shots and one referee |
| D12 | Multiplayer | The owner's specification; WebRTC star; Windows host through libdatachannel | Free to run, and works across builds |
| D13 | Film | Previsualized in the engine, rendered in Cycles, shipped as one MP4 | Locks timing before the expensive step |
| D14 | Sound | Generated in Codex by the Sound Director, mixed by RaySynapse | The owner's choice; no other tool to license |
| D15 | Hosting | Playtests on GitHub Pages; large tiles move to Cloudflare R2 when Pages is nearly full | Pages caps a site at 1 GB; R2 charges nothing for downloads |
| D16 | Names | "After Burner" and all real marks stay out of the product | [Legal](#legal) |

## Architecture

```mermaid
flowchart LR
  IN["Input<br/>keys, pads, sticks"] --> SIM["Simulation, 60 ticks a second<br/>flight, weapons, vessels, pilots, missions"]
  NET["Net<br/>host or guest, prediction"] <--> SIM
  DIR["Room directory<br/>Cloudflare"] -.-> NET
  SIM --> VIEW["Presentation<br/>rigs, fur, effects, HUD"]
  SIM -->|"events"| SND["Sound<br/>engines, radio, score"]
  SIM --> CAM["Cameras<br/>director, rails, films"]
  WORLD["World<br/>rings, theaters, sea, sky"] --> VIEW
  WORLD -->|"height, waves"| SIM
  VIEW --> RS["RaySynapse<br/>Direct3D 12 or WebGPU"]
  CAM --> RS
  SND --> RS
  DATA[("Data and tiles")] --> SIM
  DATA --> WORLD
```

- **`src/sim/` depends on nothing** but the standard library and GLM. It reads inputs and data, and returns state and events. The host, the guest's prediction, the tests and the replay all run the same code.
- **Presentation never feeds back.** Fur, smoke, camera and sound read the simulation and cannot change it.
- **Events** carry everything that others react to: `shot`, `hit`, `leak`, `pop`, `splash`, `lock`, `juiced`, `rescued`, `beat`, `line`, `medal`.
- **Platform code** stays in the starter's `host/` and in `src/film/`, `src/net/transport/` and `src/platform/`. The rest compiles unchanged for both builds.
- **The starter's `host/` folder is not edited.** What the game needs there (keyboard capture, film, tile downloads) lives in `src/platform/` and in the page's own script, so `./dev upgrade` stays simple.

## Repository layout

```text
aerialcommandos/
├── README.md               # this spec
├── AGENTS.md               # RaySynapse's managed notes, then this project's roles and rules
├── CLAUDE.md               # points to AGENTS.md, from the starter
├── CREDITS.md              # credit lines: SimReady assets, public data, generated sound
├── RAYSYNAPSE.md           # starter credits, from the starter
├── raysynapse.json         # title, id and the pinned fork commit
├── dev, dev.cmd, dev.mjs   # the engine's commands, from the starter
├── CMakeLists.txt          # from the starter, plus src/, shaders and modules
├── CMakePresets.json       # the cpu preset: src/sim, src/net and tests without a graphics card
├── package.json            # pnpm scripts: checks, art, map, sound, rooms, play
├── game.json, main.cpp, actions.hpp, views.hpp, raster.hpp, looks.hpp, moves.hpp, skies.hpp
├── host/                   # the starter's hosts, unedited
├── src/
│   ├── sim/                # flight, weapons, vessels, pilots, missions; no engine headers
│   ├── game/               # modes, progress, medals, saves
│   ├── world/              # geo, rings, tiles, theaters, sea, props
│   ├── render/             # presets, sun, water, effects, photo mode
│   ├── art/                # jet rigs, capybara bodies and faces, inflatables
│   ├── camera/             # rigs, rails, replays
│   ├── film/               # the MP4 player, briefing and developer camera edit
│   ├── sound/              # engines, radio, score, events to sounds
│   ├── ui/                 # HUD, menus, lobby, captions
│   ├── net/                # protocol/, transport/, authority/, sync/, lobby/, telemetry/
│   └── platform/           # keyboard capture, Sticky Keys, downloads
├── shaders/                # sea, calm_water, inflatable, juice, ground
├── data/                   # input, pois, campaign, gags, missions/, flight/, weapons, ai, cameras, presets, sea/, skies/, strings, flags
├── models/, levels/, sounds/   # imported at build time and part of the first download: menu, hangar, Fort Loofah
├── theaters/               # tiles, packs and sounds per theater, downloaded on the way, with manifest.json
├── art/                    # .blend files, textures, export/, characters/, jets/, vessels/, theaters/
├── audio/                  # masters, takes and logs behind sounds/
├── film/                   # both films: storyboards, previsualization, render projects; frames stay out of Git
├── services/room-directory/    # Worker, Durable Object, tests
├── tools/                  # map/, sea/, art/, audio/, provenance/, engine/, site/
├── tests/                  # sim/, replay/, net/, world/, flights/ (input scripts for ./dev shot)
├── docs/
│   ├── research.md         # the research document, mirrored
│   ├── MULTIPLAYER-NETWORKING.md   # the owner's specification
│   ├── canon.md            # what the owner has declared true; wins over everything else
│   ├── sound-bible.md, opening-film.md, meanwhile-in-the-keys.md, kickstart-day1.md
│   ├── reference/          # the owner's keymap, points-of-interest bundle and two pictures
│   ├── references/         # one dossier per theater, plus _template.md
│   ├── engine/patches.md   # every fork patch
│   ├── images/, sprints/, tasks/, decisions/, perf/
└── .github/                # workflows, pull request and issue templates
```

## Getting started

```bash
GIT_LFS_SKIP_SMUDGE=1 git clone https://github.com/creditunionfruitfly/aerialcommandos.git
cd aerialcommandos
git lfs pull --include="theaters/florida/*.tile,theaters/*/models/*.glb,theaters/*/sounds/**/*.ogg,theaters/*/sounds/**/*.wav,art/ui/*.png,art/review/title.png,art/jets/livery.png,models/**,levels/*.glb,film/out/bath-times-over.mp4,film/out/meanwhile-in-the-keys.mp4,sounds/*.wav,sounds/*.ogg,sounds/*.mp3,sounds/**/*.wav,sounds/**/*.ogg,sounds/**/*.mp3" --exclude=""
pnpm install --frozen-lockfile

./dev doctor                 # what is installed and what is missing
./dev                        # the Windows player (./dev.cmd in PowerShell)
./dev --web                  # the browser player at http://127.0.0.1:8080
./dev check --all --json     # build, play 60 frames and compare both players
./dev shot --input tests/flights/loofah.json --json   # a scripted flight with pictures
./dev measure --keep good    # then --against good after a change
./dev package --pinned       # dist/windows and dist/web, with licenses

cmake --preset cpu && cmake --build --preset cpu && ctest --preset cpu   # simulation and protocol, no graphics card
pnpm check                   # data, provenance, patches, links, content rules, PR template
pnpm art --check             # compare the Blender exports and imported models
pnpm art                     # publish the exports to models/
pnpm map                     # verify the baked Florida tiles and shared borders
pnpm map --theater tampa-bay # verify the Bay and riverfront without network access
pnpm map --theater tampa-bay --rebuild   # rebuild them from the local map cache
pnpm map --help              # instructions for rebuilding from public data
./dev measure --web --input tests/flights/skyway.json --runs 3 --budget 16.6 --timeout 3600 --json
python3 tools/qa/route.py path/to/frames.csv   # use the table from the run under out/measure/
pnpm sound:check             # formats, loudness, loops, names, logs
pnpm sound:audition          # listen to each cue and check its loop locally
pnpm rooms                   # reserved for local emulation after the network gate
pnpm rooms:test              # directory tests are deferred. Protocol tests run in ctest
pnpm play                    # on a machine with a graphics card: the scripted flight of every finished theater
pnpm site                    # the web build under /aerialcommandos/, as Pages serves it
```

**Tools.** Windows: Node.js 24, Git with LFS, and Visual Studio 2022 or newer with the C++ desktop workload. Browser build on any system: Node.js 24, CMake 3.28, Ninja and Emscripten 7.0.5 with `EMSDK` set. `./dev` downloads its pinned Slang compiler by itself. Artists add Blender 5.1; the map pipeline adds Python 3.12, GDAL and PROJ; film and sound work add FFmpeg.

**First Florida flight.** The [playtest guide](docs/playtest.md) covers the map, cameras, saves, Act 1 and the Hangar. The [coverage sheet](docs/references/free-flight.md) lists the modeled districts and terrain at every marker.

**Mac playtest.** The Electron app carries the packaged WebGPU player and serves it locally, including range requests for terrain and the film. On a Mac with the browser tools installed, run these commands from the project root. Keep the checkout at the same commit through both packaging steps. The ad hoc signature is for a local playtest.

```bash
pnpm --dir tools/mac install --frozen-lockfile
./dev package --web --pinned
pnpm package:mac local
node tools/mac/smoke.mjs local
node tools/qa/chart.mjs local --coasts   # all 15 starts and six coastal frame-time samples
open "builds/local/Capy Aerial Commandos.app"
```

Give each milestone its own folder by substituting `M2` or `M3` for `local`. The packager preserves previous bundles. Space starts a quick flight. Z cycles chase, cockpit and pilot views. Options contains Sound, Graphics and Controls. Your pilot and flight settings persist on this device.

**Owner set-up (once).**

- [x] `creditunionfruitfly/aerialcommandos` exists, public and empty.
- [x] `creditunionfruitfly/raysynapse` exists, a fork of `georgevibing/raysynapse`. Day 1 adds the branch `aerialcommandos`; the `holdmyhand` branch stays untouched.
- [x] Codex has repository access. GitHub Actions publishes the playtest to Pages.
- [ ] Name the reference machines in `docs/perf/machines.md`: one Windows PC with a DXR 1.1 card, and the Mac or PC whose browser counts.
- [x] Sound generation in Codex is available for this project.
- [ ] Before Milestone 7, open a Cloudflare account and approve the room directory's deployment. TURN and R2 are separate, later decisions.
- [x] The owner chose lit cigarettes and the fictional name “Citrus Command” for the [Keys film](docs/meanwhile-in-the-keys.md#owner-decisions).

## Playtest builds and CI/CD

Every merge to `main` deploys the browser build to <https://creditunionfruitfly.github.io/aerialcommandos/>. Each milestone freezes a copy beside it and attaches the Windows build to its release.

| Path or file | Holds | Updated by |
| --- | --- | --- |
| `/aerialcommandos/` | The latest `main` | Every merge |
| `/aerialcommandos/m<n>/` | Milestone *n*, frozen | Its newest `v0.<n>.x` tag |
| `version.json`, `builds.json` | Commit, tag and time of each build | Every deploy |
| `AerialCommandos-windows-v0.<n>.<p>.zip` on the release | The Windows build | Each tag |

| Workflow | Runs on | Does |
| --- | --- | --- |
| `ci.yml` | Every pull request | `cpu` on Ubuntu and Windows: the `cpu` preset, its tests and `pnpm check`. `web` on Ubuntu: `./dev package --web --pinned`, then a test that every file loads from a subfolder. `windows` on Windows: `./dev.cmd package --windows --pinned`. `rooms`: the room directory's tests |
| `pages.yml` | Every push to `main`, or by hand with a `ref` | The web package, the frozen milestones from their releases, `version.json` and `builds.json`, then the deploy and a check that the live page answers |
| `release.yml` | A `v0.<n>.<p>` tag | Both packages, attached to the tag's release |

Actions are pinned to full commit hashes. Emscripten is pinned at 7.0.5 the way RaySynapse's own Pages workflow does it. The deploy job runs in the `github-pages` environment with only `pages: write` and `id-token: write`.

**Limits to plan for.** A Pages site may hold [1 GB, with a soft limit of 100 GB of downloads a month](https://docs.github.com/en/pages/getting-started-with-github-pages/github-pages-limits); a release file must stay [under 2 GiB](https://docs.github.com/en/repositories/releasing-projects-on-github/about-releases); GitHub Free includes [10 GiB of LFS downloads a month](https://docs.github.com/en/billing/concepts/product-billing/git-lfs), which CI also uses. So CI fetches only what the build imports and keeps it in a cache, `pages.yml` warns at 800 MB, and theater tiles can move to [Cloudflare R2](https://developers.cloudflare.com/r2/platform/pricing/) (10 GB stored free, no charge for downloads) by changing one address in `data/hosting.json`.

**Downloads.** In the browser build, everything in `models/`, `levels/` and `sounds/` becomes part of the first download, so those folders hold only what the menu, the hangar and Fort Loofah need. A theater's tiles, packs and sounds download while the player flies there and enter through the engine's `Stage::load(bytes)` and `Mixer::load(name, bytes)`. The Windows build reads the same files from its folder.

**Page rules.** Every address is relative. Before they package, the workflows set the `id` in `raysynapse.json` to `aerialcommandos-<channel>` (`latest`, `m3`), so that builds keep separate saves: all of the owner's Pages sites share one origin. The page needs no special headers; the engine runs on one thread. Unfinished work sits behind `data/flags.json`, off by default, on with `?flags=`.

**`pnpm check`** also runs four guards:

- **Provenance.** Every file under `art/`, `audio/`, `film/`, `theaters/`, `models/` and `sounds/` has a `.prov.yaml` with source, tool, date, license and role; generated files add the prompt. Allowed licenses: `original`, `CC0-1.0`, `US-public-data`, `CC-BY-4.0` (NVIDIA SimReady only, with its line in `CREDITS.md`), `generated-image`, `generated-sound`, `OFL-1.1`.
- **Patches.** Every commit on the fork's branch after `d7ee618` has an entry in `docs/engine/patches.md`.
- **Content.** Mission text, captions and file names are searched for the words in `data/blocked-words.json`: real units, brands, game titles and the subjects in [Content rules](#content-rules).
- **Pull request template.** Generated from the roles in AGENTS.md, so sign-offs match ownership.

## Milestones

Work moves in daily sprints; a milestone closes when its exit check passes on both builds, not on a date. The Master writes `docs/sprints/S<n>.md` each morning and records the review each evening.

**Current playtest order.** The owner brought M5’s visual work into M1–M3, including the cast, cockpits, water, presets, photography and opening film. The first official playtest reached Pages at `960bb12`. The owner requested three refinements before Act 1. Increase the motion of the sea where frame times permit, give the title menu more room and character, and make the app icon read at Finder size. M6 covers the five single-player missions of Act 1 and full production of the Keys film, including animation, lighting, sound and post-production. The film retains its story position between missions 6 and 7. Revisit the multiplayer code and infrastructure after M6. Keep Squadron Ops and Versus disabled until the owner approves network play after protocol and readiness tests. The milestone numbers and exit checks below stay available for release tracking.

| # | Milestone | What exists at the end | Exit check |
| --- | --- | --- | --- |
| M0 | Foundation (Day 1) | The repository, the pinned fork, both players, CI, Pages; a gray jet over a blue plane with every key wired; the room directory running locally | A clean clone builds both players; tests pass; the live page flies in Easy; `v0.0.0` |
| M1 | First flight | Sim and Easy on the NASA model; chase and cockpit cameras; take-off and landing at gray Fort Loofah; patch 1 | The trim table passes; a 20-minute flight shows no camera cut; three people who never flew land in Easy |
| M2 | Carrots and oranges | All weapons, inflatables with pressure, enemy pilots, HUD, juice; Commando's bottle, its rattle and the idle; mission 1 in gray | Mission 1 can be won and lost in both modes on both builds |
| M3 | Florida | The map pipeline, the state base, rings, patch 2; Tampa Bay on real terrain; the sea; Free Flight | Fly from Fort Loofah to the Skyway and back with no long frame |
| M4 | Rooms | Protocol, prediction, browser and Windows hosts, lobby; stages P0 and P1 | Four players on two networks finish a dogfight; reconnect works |
| M5 | The look | Commando with his gulp, Marmalade and the Tangent final; fur, canopy, water, sky, patches 3 and 4; all presets, MSAA, photo mode | Look-dev frames approved against references; the path tracer's tests pass; presets hold their goals on Tampa Bay |
| M6 | Act 1 | Missions 1 to 5 final, with the first whole bottle at *Big Peel*; the opening film; voices, foley and score for Act 1; the Keys film rendered and mixed | A new player goes from the film to the end of mission 5 without help |
| M7 | Squadrons | Squadron Ops, three versus modes, stages P2 and P3 | Complete measured matches at 8 and then 16 players; the cap ships at the size that passed |
| M8 | Acts 2 and 3 | Missions 6 to 12 with the Keys film between 6 and 7, all theaters, credits; Path Traced in play if it holds its goal; comfort, content and legal audits | The whole campaign plays on both builds; `v1.0.0` |

**M0 in detail** is the Day 1 bootstrap in [AGENTS.md](AGENTS.md) and [docs/kickstart-day1.md](docs/kickstart-day1.md).

**What runs side by side.** Artists start with Commando, the Tangent and the Tampa Bay dossier in M1. The Cinematics Director previsualizes the opening film in M1 and locks its cut in M2 for the M3 playtest. The Sound Director delivers the bottle's rattle, engine loops and weapon foley in M2, voices for Act 1 in M5. The Network Engineer writes the protocol and its tests in M1.

**After 1.0:** ranked play on an independent server (stage P4 of the specification), more operations, phones and tablets, and path tracing in the browser once WebGPU has ray queries.

## Working with agents

[AGENTS.md](AGENTS.md) defines nine roles: **Master**, **Engine Engineer**, **Rendering Engineer**, **Flight and Gameplay Engineer**, **Network Engineer**, **Character and Vehicle Artist**, **World Artist**, **Cinematics Director** and **Sound Director**. It holds the rules, path ownership and the Day 1 bootstrap. RaySynapse writes its own notes for agents at the top of the same file; they teach the `./dev` loop, and the project's rules follow below them.

## References

- **Research:** [Capy: Aerial Commandos — Technical Research and Flight Plan](https://claude.ai/artifact/PPqKvcybrNRBpyxhDESq3u), mirrored in `docs/research.md`, with every source it used
- **From the owner:** `docs/canon.md`, `docs/reference/commando-vitamin-c.png`, `docs/reference/keys-trailer.png`, `docs/reference/keymap.svg`, `docs/reference/florida_aerial_pois.md`, `docs/MULTIPLAYER-NETWORKING.md`
- **Engine:** [RaySynapse at v0.1.0-alpha.13](https://github.com/georgevibing/raysynapse/tree/v0.1.0-alpha.13): [starter](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/examples/starter/README.md), [agents](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/agents.md), [command output](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/agent-json.md), [cameras](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/game-cameras.md), [film shots](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/film-shots.md), [terrain](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/terrain.md), [world coordinates](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/engine/world/README.md), [open sky](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/open-sky.md), [volumes](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/volumes.md), [ray-traced shadows](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/ray-traced-shadows.md), [input](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/input.md), [sound](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/sound.md)
- **Flight:** [Grauer and Morelli, A Generic Nonlinear Aerodynamic Model for Aircraft](https://ntrs.nasa.gov/api/citations/20140011902/downloads/20140011902.pdf)
- **Hosting:** [GitHub Pages limits](https://docs.github.com/en/pages/getting-started-with-github-pages/github-pages-limits), [releases](https://docs.github.com/en/repositories/releasing-projects-on-github/about-releases), [Git LFS billing](https://docs.github.com/en/billing/concepts/product-billing/git-lfs)

## Legal

Research, not legal advice. A lawyer should read this list before any commercial release.

- **Engine.** RaySynapse is MIT-licensed. `./dev package` writes the license folder; the credits screen names the engine. The fork keeps the notice, and the fork's patches are MIT too.
- **libdatachannel** is under MPL 2.0: ship its notice, and publish any change to its files.
- **NVIDIA SimReady assets** are under CC BY 4.0. Each one used needs a line in `CREDITS.md` and on the credits screen with title, author, source, license and changes.
- **Public data.** Credit USGS, NOAA, USDA and Miami-Dade County, and say that none of them endorses the game.
- **Generated sound and images.** Disclose them in the credits, keep the sound's watermark, never present them as human performances, and never use ChatGPT voice mode recordings.
- **After Burner** is Sega's arcade game. Its name, jets, stages, sounds and logo stay out of the game, its title, tags and store page.
- **Government marks.** NASA's insignia, logotype and seal [may not be used without permission](https://www.nasa.gov/nasa-brand-center/brand-guidelines/?fs=e), and [military marks](https://secure.in.gov/dva/files/DOD-Guide-About-Use-of-Seals,-Logos,-Insignia,-Service-Medals.PDF) are protected too. None appears anywhere.
- **Buildings** seen from public places [may be pictured](https://law.cornell.edu/uscode/text/17/120) in the United States. Their signs, logos and artworks may not, so facades carry none.
- **Aircraft.** The jets are original designs. `data/flight/aero.json` names two real aircraft only as the source of published numbers.
- **Film codec.** Check H.264 royalties before selling the game.
- **CapyX** is an invented company, and its name is a joke about private spaceflight. Its wordmark, colors and rocket are original and resemble no real company's.
- **Ratings.** The content rules aim at a family rating; the rating boards decide. Tobacco on screen is the known risk: PEGI rates games that depict its use [16 or 18](https://www.pegi.info/what-do-the-labels-mean), so the owner decides about the Keys trailer's cigarettes before the render.
