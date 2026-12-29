# Sound bible

Owner: **Sound Director**. Everything the player hears is directed from this file: foley, ambience, voices, score and the mix. The README's [content rules](../README.md#content-rules) apply to every prompt and line.

**The sound of the game in one line:** a serious war film recorded in a bathhouse.

## The job

1. Read this file, [the canon](canon.md), the cue tables of [the opening film](opening-film.md#sound) and [the Keys film](meanwhile-in-the-keys.md#sound), and the task.
2. Write the prompt from the cue sheet and generate at least three takes.
3. Judge them by ear, on speakers and headphones. An agent that cannot hear measures length, loudness, clipping and loop ends, drops what fails, and puts the rest on an audition page (`pnpm sound:audition <cue>`), where the owner chooses.
4. Keep one, or none. Edit, convert, name and log it, with the name of whoever chose.
5. Put it in the game, fly past it, and judge it there. A sound that is good alone and wrong in the mix is wrong.
6. Run `pnpm sound:check` and open a pull request with the takes list and a 30-second recording of the sound in play.

## The tool

[ChatGPT's sound generator](https://help.openai.com/en/articles/20001764-generating-sound-in-chatgpt-and-codex) makes effects, ambience, instrumental music and speech from text. It runs in Codex and in ChatGPT Work on paid plans, with usage limits.

| It cannot | So |
| --- | --- |
| Be called by a script | The Sound Director generates by hand inside a Codex task. Nothing in the build or CI makes sound |
| Listen to a reference file | Describe sources, materials, distance and room in words |
| Clone or remember a voice | Make each character's lines in long takes in one sitting, then cut them apart |
| Write songs or lyrics | The score is instrumental. Crowds hum, never sing words |
| Promise a tempo or a length | Measure every piece, trim it to whole bars, and record tempo and first beat in the log |
| Return a promised file type | Keep the file as delivered in `audio/takes/`, then convert |

**Allowed:** output of the sound generator. **Not allowed:** recordings of ChatGPT's voice mode, whose output is [for non-commercial use only](https://openai.com/policies/service-terms/); samples from films, games, libraries or the web; prompts that name an artist, a film, a game, a brand or a real person. Leave the generator's watermark in place.

## Files

| Kind | Format in the game | Where | Name |
| --- | --- | --- | --- |
| Short effects | WAV, 48 kHz, 16-bit; mono if placed in the world | `sounds/fx/` | `fx_<source>_<event>_<nn>.wav` |
| Loops | Ogg Vorbis, 48 kHz, quality 6; mono if placed | `sounds/loops/` | `loop_<source>_<state>.ogg` |
| Ambience | Ogg Vorbis, stereo | `theaters/<id>/sounds/` | `amb_<theater>_<layer>.ogg` |
| Speech | Ogg Vorbis, mono, quality 5 | `theaters/<id>/sounds/`, or `sounds/vo/` for radio calls | `vo_<character>_<mission or call>_<nn>.ogg` |
| Music | Ogg Vorbis, stereo, quality 7 | `theaters/<id>/sounds/`, or `sounds/music/` for menus | `mus_<piece>_<calm, fight or finale>.ogg` |
| Takes as delivered | Unchanged | `audio/takes/`, in Git LFS | The cue's name and a letter |

`sounds/` belongs to the browser build's first download, so it holds only what the menu, the hangar, Fort Loofah and the player's own jet need.

**The log.** Every file has a `.prov.yaml` beside it: `source: chatgpt-sound-generator`, date, the full prompt, take chosen, edits, tempo and first beat for music, character for speech, `license: generated-sound`, `author_role: sound`.

## The cast

Voices are invented. None imitates a real person, and no accent is played for a laugh. Put the card's words, unchanged, at the start of every speech prompt.

| Character | Voice card | Capybara layer |
| --- | --- | --- |
| Commando | A young adult with a low, soft, unhurried voice. Always a little sleepy, dry, never raises it. Close microphone | A purr under vowels, a huff before replies |
| Colonel Marmalade | An old officer with a deep gravel voice, short sentences, patience running out. Slight room | A bark on the first word of an order |
| Honeybell | A bright, quick radio controller who talks while eating a snack. Crisp consonants, cheerful under pressure | Chirps between sentences |
| Satsuma | A cool, exact pilot. Even pace, no wasted words | A single whistle to confirm |
| Tangelo | A big, delighted voice, always on the edge of laughing | Quick huffs, like a giggle |
| Kumquat | A tiny, high, very loud voice, completely fearless | Sharp barks |
| Admiral Rind | A grand theatrical villain, rolling and wounded, who loves long words | A long, offended whistle |
| The General | An old, flat official voice that has read this statement many times today and pauses in the wrong places. Hard room, three microphones | One low bark before the first word |
| News anchor | A polished, urgent newsreader with perfect diction who has never doubted a sentence. Studio microphone, tired television speaker | A swallowed chirp at each full stop |

**Lines.** Every line has an id in `data/strings.json`, which also feeds the captions. Keep radio calls under three seconds. A starting set for the tone:

| Id | Who | Line |
| --- | --- | --- |
| `m01.brief.01` | Marmalade | "This is a jet. That is the sky. Introduce them." |
| `m01.brief.02` | Marmalade | "Call sign?" |
| `m01.brief.03` | Commando, cheeks full | "Can't, man. No." |
| `m01.brief.04` | Marmalade, writing | "Commando. Fine." |
| `m01.takeoff.01` | Honeybell | "Cadet, you are cleared for take-off. You were cleared nine minutes ago." |
| `m01.first_hit.01` | Commando | "Huh. It hissed at me." |
| `m02.swans.01` | Satsuma | "Swans. Inflatable. Hostile. Elegant, though." |
| `m03.bombs.01` | Tangelo | "Everybody gets an orange! Everybody!" |
| `m04.bridge.01` | Honeybell | "Under the bridge, Cadet. Under. The bridge is not involved." |
| `m05.peel.01` | Rind | "Behold! The *Big Peel!* Unsinkable, because it is already underneath!" |
| `call.lock` | Satsuma | "Locked. Politely." |
| `call.missile` | Tangelo | "Carrot away!" |
| `call.juiced` | Commando | "I'm wet. In the wrong way." |
| `call.rescue` | Kumquat | "ON MY WAY! HOLD YOUR FLOAT!" |
| `call.low_height` | Honeybell | "Pull up, please. Please. Pull up." |
| `call.vitamins.01` | Satsuma | "Command, he's taking his vitamins again." (the owner's line, word for word) |
| `call.vitamins.02` | Honeybell, in answer | "Copy. Let him finish." |
| `call.vitamins.03` | Kumquat | "HE DIDN'T EVEN CHEW!" |

**Calls to cover, six variants each:** lock, missile away, orange away, hit, pop, miss, flares, juiced, rescue, rearm, low height, stall, enemy behind, enemy ahead, good pass, landing cleared, landing done, waiting too long. The vitamins need only the owner's line and a few answers to it, because they come at most twice a mission.

**How a line is made.** Generate a character's whole scene as one take from the card and the script. Cut, trim breaths to taste, then add the capybara layer 12 dB below the words. Radio lines go through one shared chain: band 300 to 3,400 Hz, light distortion, a click at both ends. Export dry speech without music under it, because RaySynapse shapes the mouths from the sound itself.

**The listening test.** Before an act ships, three people hear twenty shuffled lines from four characters and name the speaker. Below eighteen right answers of twenty, the weakest character is made again; after a second failure a human records it, with a signed release kept by the owner.

## Cue sheet: the vitamin bottle

This is the signature sound of the game ([canon](canon.md#1-commandos-vitamin-c-habit)). A player who hears it in the dark must smile before the picture opens.

| Cue | File | Prompt |
| --- | --- | --- |
| The rattle, full | `fx_vitamins_rattle_full_01.wav` … `04` | Hard round pellets shaken in a small plastic bottle, three shakes, two short and one long, very close, dry, dense |
| The rattle, half | `fx_vitamins_rattle_half_01.wav` … `04` | The same bottle half empty, three shakes, two short and one long, looser, each pellet almost countable |
| The empty bottle | `fx_vitamins_rattle_empty_01.wav` … `03` | An empty plastic bottle shaken three times, two short and one long, only a loose cap ticking, close, a little sad |
| Cap | `fx_vitamins_cap_01.wav` | Plastic screw cap turning, four quick clicks, then coming off |
| A mouthful | `fx_vitamins_pour_01.wav` … `03` | A handful of hard pellets dropping from a plastic bottle onto something soft, half a second |
| The whole bottle | `fx_vitamins_rush_01.wav` | Two hundred hard pellets rushing out of an upturned plastic bottle, ending with one late last pellet |
| Cheeks | `fx_vitamins_cheeks_01.wav` | Hard pellets shifting inside stuffed cheeks, muffled, a leather strap creaking |
| The gulp | `fx_vitamins_gulp_01.wav` … `03` | One enormous cartoon swallow, deep, round, slow, then silence |
| Afterwards | `fx_vitamins_purr_01.wav` | One short, low, satisfied purr of a large animal, close |

- **One rhythm.** 0.15 s, 0.15 s, 0.4 s, with 0.08 s between them, at every fill. Generators drift, so cut the shakes apart and set them by hand.
- **One owner.** No other cue may use hard pellets in plastic: no spray cans, dice, maracas or loose screws.
- **Close, always.** It stays at the player's ear in every camera. Engines dip for it as they do for the radio. It never covers a lock tone or a warning.
- **In the score.** The fight versions may tap the same rhythm on the rim of a drum, quietly enough that players notice late.

## Cue sheet: the jets

| Cue | File | Prompt |
| --- | --- | --- |
| Idle on the ramp | `loop_tangent_idle.ogg` | Small jet engine idling outdoors, close, steady airy whine with a low rumble under it, no wind, no voices, seamless loop |
| Cruise, inside | `loop_tangent_cockpit.ogg` | Inside a fighter cockpit in level flight, muffled turbine, airflow over glass, faint rattle of a wooden crate, steady, seamless loop |
| Cruise, outside | `loop_tangent_flight.ogg` | Jet aircraft in steady flight heard from close behind, full roar with a clear high whine, steady, seamless loop |
| Afterburner, on | `fx_tangent_burner_01.wav` | Jet afterburner lighting, a deep soft thump then a tearing roar, two seconds |
| Afterburner, held | `loop_tangent_burner.ogg` | Continuous jet afterburner, deep crackling roar, powerful low end, seamless loop |
| Heavy jet | `loop_pulpwagon_flight.ogg` | Two slow, heavy turbofans, warm drone like a flying truck, crates creaking, seamless loop |
| Fast jet | `loop_zephyr_flight.ogg` | Slim high-speed jet, thin piercing whine with rushing air, seamless loop |
| Wind over the wings | `loop_air_rush.ogg` | Fast air rushing past a smooth surface, no engine, seamless loop |
| Shaking near the limit | `loop_buffet.ogg` | Metal airframe shuddering in rough air, deep irregular thuds and rattles, seamless loop |
| Landing gear | `fx_gear_down_01.wav` | Hydraulic landing gear lowering, whir, two heavy clunks, lock |
| Flaps | `fx_flaps_01.wav` | Small electric motor moving wing flaps, one second, soft stop |
| Touchdown | `fx_touchdown_01.wav` | Rubber tires chirping onto a runway, then a rolling rumble |
| Fly-by | `fx_flyby_01.wav` | Fighter jet passing low overhead from left to right, long tail over open water |

## Cue sheet: weapons and vessels

| Cue | File | Prompt |
| --- | --- | --- |
| Carrot gun | `loop_carrotgun.ogg` | Rapid mechanical popping, like a fast wooden machine launching vegetables with air pressure, dry, crunchy, steady rate, seamless loop |
| Belt overheated | `fx_carrotgun_steam_01.wav` | Hot metal hissing with steam, a small ping, settling |
| Carrot into rubber | `fx_carrot_hit_01.wav` … `08` | A firm carrot thudding into a tight inflatable, short, hollow, slightly comic |
| Leak | `loop_leak.ogg` | Air escaping from a small hole in a big inflatable, wavering squeal, seamless loop |
| CARROT-MSL launch | `fx_missile_launch_01.wav` | Small rocket igniting beside you, whoosh moving away, leaves fluttering |
| CARROT-MSL in flight | `loop_missile.ogg` | Small rocket motor in flight with fluttering leaves, seamless loop |
| Lock tone, seeking and locked | `loop_seek.ogg`, `loop_locked.ogg` | Soft electronic pulse, marimba-like, slow; then the same note, steady |
| Orange release | `fx_orange_drop_01.wav` | Wooden latch opening, a heavy fruit sliding off a rack, a soft whistle downward |
| Orange burst | `fx_orange_burst_01.wav` … `06` | A huge ripe orange bursting on impact, very wet, juicy, splattering pulp, deep and satisfying |
| Orange into water | `fx_orange_splash_01.wav` | Heavy round object falling into the sea, deep plunge, tall splash, bubbles |
| Panel rips | `fx_rip_01.wav` … `04` | Thick rubber fabric tearing quickly, air rushing out |
| Vessel pops | `fx_pop_big_01.wav` … `04` | An enormous balloon popping outdoors, soft low boom, flapping rubber, confetti falling |
| Flares | `fx_flares_01.wav` | A handful of citrus peels sparkling and fizzing past, bright crackle |
| Umbrella bail-out | `fx_umbrella_01.wav` | A large beach umbrella snapping open in the wind, then gentle fabric flutter |
| Pool float inflates | `fx_float_01.wav` | A pool float inflating in one second with a rubbery squeak |

## Cue sheet: places

Each theater needs a bed (air and distance), a near layer (what is close) and one signature.

| Theater | Signature | Prompt for the bed |
| --- | --- | --- |
| Hot spring | Drip, purr | Night forest around a hot spring, water lapping on stone, steam, distant frogs, very calm |
| Fort Loofah | A loudspeaker with bad manners | Small island airfield in the morning, light wind, flag rope tapping a pole, distant whistles, lake water |
| Orlando | Fountain on the lake | Evening city park beside a lake, fountain, soft distant traffic, insects |
| Tampa Bay | Ship horn | Wide harbor at noon, gulls, distant ship engines, water on steel hulls |
| Green Banana Hole | Something large, breathing | Open sea far from land, long swells, wind, nothing else |
| Naples | Pile driver on a lunch break | Calm Gulf beach at sunset, small waves, distant tools being packed away |
| Miami | A bass line behind a window | Warm city night from a rooftop, distant traffic, muffled party, sea air |
| Seven Mile Bridge | Thunder over water | Approaching squall over shallow sea, gusts, first heavy drops |
| Key West | A rooster, at sunset, wrong | Harbor town at sunset, rigging tapping masts, small boats, gentle crowd |
| Space Coast | A countdown nobody asked for | Marsh before dawn, frogs, slow surf, a far mechanical hum |
| Jacksonville | Fog bell | River mouth in dense fog, buoy bell, muffled engines, dripping |
| Britton Hill | Wind, far too heroic | Low wooded hill at sunrise, pine wind, birds |

## Cue sheet: the Keys film

Its shot sheet says [when each one sounds](meanwhile-in-the-keys.md#sound). The files stay beside the film's project in `audio/film/`, because the finished mix ships inside the MP4.

| Cue | File | Prompt |
| --- | --- | --- |
| Outside | `amb_keys_swamp.ogg` | Mangrove swamp at sunset, frogs starting, water under a wooden dock, a distant outboard motor |
| Ceiling fan | `loop_keys_fan.ogg` | Old ceiling fan turning slowly, loose sheet metal, one dull knock per turn, no fast rattle |
| News fanfare | `mus_keys_news.ogg` | Four-second television news fanfare, brass and timpani, very important, heard through a tired old speaker |
| Television | `loop_keys_tube.ogg` | Hum and faint whine of an old tube television in a small wooden room |
| Carton | `fx_keys_carton_01.wav` | A cardboard juice carton slowly collapsing under suction in three stages, a last gurgle |
| Channel | `fx_keys_channel_01.wav` | One rubber button click, a short burst of television static |
| The sigh | `vo_viewer_keys_01.ogg` | One long, bored sigh through the nose of a very large animal, close, a recliner creaking |

## Score

Cinematic orchestra with surf guitar, marimba, steel pan and a marching snare. Brass is allowed to be enormous. All of it is instrumental.

**The bath motif** is four falling notes, like drops into still water: E, C sharp, A, F sharp, long-short-short-long. It opens the film on a lone marimba, becomes the march, hides in every act's music, and returns alone when the last spring runs.

| Piece | Used in | Tempo | Prompt core |
| --- | --- | --- | --- |
| `mus_title` | Film, menu | 96 | Heroic military march for full orchestra with surf guitar and marimba, proud, warm, slightly absurd, big finish |
| `mus_hangar` | Hangar, loading | 84 | Relaxed marimba and brushed drums with muted trumpet, bathhouse after hours |
| `mus_loofah` | Mission 1 | 104 | Light training march, snare, piccolo, pizzicato strings, one confident tuba |
| `mus_act1` | Missions 2 to 4 | 126 | Driving surf guitar over orchestral strings and timpani, sun on water, urgent and bright |
| `mus_banana` | Mission 5 | 92 | Deep sea suspense, low brass, bowed cymbals, a slow marimba pulse |
| `mus_act2` | Missions 6 and 8 | 132 | Fast strings, steel pan and hand drums, thunder rolls in the timpani |
| `mus_miami` | Mission 7 | 118 | Night city chase, analog synthesizer bass with orchestra, tight drums |
| `mus_keywest` | Mission 9 | 140 | Full sea battle, brass fanfares, racing strings, surf guitar lead |
| `mus_act3` | Missions 10 and 11 | 122 | Tense low strings, anvil, distant horns, a clock-like marimba |
| `mus_summit` | Mission 12 | 144 | The march theme at full power, choir humming without words, bells |
| `mus_springs` | Ending, credits | 72 | The four-note motif on solo marimba, strings enter slowly, gentle and complete |
| `mus_versus` | Versus | 136 | Punchy loop for team play, drums and guitar first, room for speech |

Every piece except `mus_title` and `mus_springs` exists as **calm**, **fight** and **finale**: same key, tempo and number of bars. Generate the fight version first, then ask for the other two with the same words and tempo. Measure all three, trim them to whole bars, and check that a switch on any bar sounds intended. If the versions will not match, shorten the pieces to loops of 16 or 32 bars and rely on the bar switch.

## The mix

RaySynapse's [mixer](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/sound-mix.md) does the work; the numbers are starting values in `data/mix.json`.

| Rule | Setting |
| --- | --- |
| Speech over music | `duck(music, speech)`: 9 dB down in 0.15 s, back in 0.8 s (the engine's defaults) |
| Radio over engines | `duck(engines, radio, {.volume = .4f, .attack = .02f, .from = 2500})`: only the tones above 2,500 Hz |
| Sixteen jets firing | `hold(weapons, decibels(-7))` |
| Fly-bys | [Doppler](https://github.com/georgevibing/raysynapse/blob/v0.1.0-alpha.13/docs/sound-space.md) on every jet, missile and orange |
| Cockpit view | A saved mix: outside sounds at 0.5 and below 1,800 Hz |
| Menu and pause | A saved mix: effects at 0.3, music at 0.7 |
| Under water, for the *Big Peel* scene | A saved mix below 700 Hz |
| Commando's bottle over engines | The radio rule again: `duck(engines, vitamins, {.volume = .4f, .attack = .02f, .from = 2500})` |
| Priority when voices run out | Radio, lock tones, Commando's bottle, own jet, nearest enemy, everything else |

House loudness: about −18 LUFS over ten minutes of play, with no peak above −1 dB. Test on laptop speakers, headphones and a television.

**Sound carries information, but never alone.** Lock, stall, low height and an enemy behind each have a sign on the HUD too. Captions cover speech and the sounds that matter, with a direction arrow.

## Credits text

> Sound effects, voices and music were generated with ChatGPT's sound generator and directed, edited and mixed by the Aerial Commandos team.

If a human records a part, name them here.

## Done when

- [ ] `pnpm sound:check` passes: names, formats, sample rate, loop ends without a click, loudness, `.prov.yaml` for each file
- [ ] Every line in `data/strings.json` that has a speaker has a file, and every file has a caption
- [ ] The listening test is logged in `audio/tests/`
- [ ] Three people who have played one mission name the bottle from its rattle alone, at every fill
- [ ] Music changes on the bar in all three states for every piece in the milestone
- [ ] A sixteen-jet recording stays clear: radio words can be written down by someone who has not read the script
