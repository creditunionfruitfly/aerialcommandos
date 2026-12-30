# Canon

What the owner has declared true. This file wins over every other document. Only the owner changes the parts called "In the owner's words"; the parts called "How it is built" belong to the team and change by pull request.

## Addendum A: BGM
./data/Capy-Aerial-Commandos-Main-Title.m4a - This theme plays on loop on the title screen at all phases of the project.

## Addendum B: Florida coastal water

The owner set this direction on 29 December 2026. The sea is clear, bright turquoise-blue off Southwest Florida and along the Southeast coast through mid Florida. It gradually turns Atlantic brown toward the Panhandle and Jacksonville. A pilot can follow either coast without seeing a boundary between colors. Reflections belong on both the shaded and path-traced water. On macOS the target remains 60 Hz using Metal.

The owner also approved more varied waves on 29 December. Let wave groups arrive at different angles and strengths so long flights do not reveal a repeating pattern. The README formula is a starting point. Keep the water continuous through map boundaries, with the same moving crests under the boats and in their reflections.

## Addendum C: Scenery at flight altitude

On 29 December 2026 the owner called for a higher level of detail across all scenery, especially from M6 onward. Trees, buildings and other scenery need detailed meshes and texture maps that hold up at high altitude, at middle distance and near the ground. Review all three views in motion, including the transitions during a climb or descent.

For cloud and mist effects, the World Artist and Rendering Engineer should study the skydive and the space station drop in *HoldMyHand*. The owner says the only place to view *HoldMyHand* is the [creditunionfruitfly/holdmyhand Git repository](https://github.com/creditunionfruitfly/holdmyhand). Use those sequences as visual references. Build original assets for this game.

| # | Canon | Declared | Detail |
| --- | --- | --- | --- |
| 1 | [Commando's vitamin C habit](#1-commandos-vitamin-c-habit) | 29 December 2026 | Below |
| 2 | [Meanwhile, in the Florida Keys…](#2-meanwhile-in-the-florida-keys) | 29 December 2026 | [Shot sheet](meanwhile-in-the-keys.md) |

**Just as fixed, from the brief of the same day:** capybaras fly the jets, shoot carrots and drop oranges. The enemy vessels are crewed by capybaras. The comedy is slapstick and never about real events. The film opens on a capybara in a steaming hot spring with an orange balanced on his head, and his colonel, upright and in camouflage, comes to fetch him.

The two pictures are the owner's, generated with OpenAI's image tool and kept with their content credentials. They set the look and never ship in the game.

## 1. Commando's vitamin C habit

![Commando in his cockpit above the clouds, head tipped back, pouring round brown pellets from an amber bottle into his open mouth](reference/commando-vitamin-c.png)

### In the owner's words

> Commando constantly carries a bottle of round, brown Vitamin C pellets, which he scarfs down with exaggerated Popeye-style enthusiasm. Head tilted back, cheeks bulging, one tremendous gulp.
>
> A recurring character gag throughout the campaign:
>
> - Preflight — A casual mouthful during the briefing.
> - Dogfight — Flying one-handed while shaking pellets into his mouth.
> - Boss encounter — Unscrews the cap and downs the entire bottle.
> - Idle animation — Shakes an empty bottle, visibly distressed.
>
> The distinctive rattle of the bottle becomes an instantly recognizable audio cue.
>
> "Command, he's taking his vitamins again."

### How it is built

**Who he is.** Commando is the player's hero. In the bath he is still Cadet Yuzu. In the first briefing Colonel Marmalade asks for his call sign while both his cheeks are full. "Can't, man. No," says the cadet. The colonel writes down *Commando*, and nobody uses the old name again.

**The four beats.** `data/gags.json` holds the numbers.

| Beat | Where | What he does | Bottle | Length |
| --- | --- | --- | --- | --- |
| Preflight | Every briefing | Tips back a casual mouthful without taking his eyes off the map, then answers with full cheeks | Full | 3 s, inside the scene |
| Dogfight | In the air | The left paw leaves the throttle, shakes the bottle and pours. The right paw keeps flying | Three quarters, then half | 2.6 s |
| Boss | The reveal of *Big Peel*, *The Sourpuss* and the Citadel | Looks at it. Looks at the bottle. Unscrews the cap and downs the lot | Full to empty | 5 s, a live scene |
| Idle | Hangar and ramp, after 20 s without input | Shakes an empty bottle beside his ear. Looks inside with one eye. Shakes it again. His ears fold | Empty | 6 s, three variants |

He carries more than one bottle. When he is idle, he always finds the empty one.

**The gulp,** in its full boss version:

| Second | Picture | Sound |
| --- | --- | --- |
| 0.0 | He sees the boss, then the bottle | The rattle |
| 0.9 | The cap spins off | Four plastic clicks |
| 1.5 | Head back past vertical, bottle upside down | A rush of pellets |
| 2.4 | The cheeks swell until the chin strap creaks | Muffled clatter, leather |
| 3.3 | Nothing moves but one ear | Engines and music sink to almost nothing |
| 3.7 | One lump travels down his neck | One tremendous gulp |
| 4.3 | Eyes fully open, for the only time in the game | One low purr |
| 5.0 | Cut to the fight | The boss theme, on the bar |

The dogfight version keeps the rattle, the tilt, the cheeks and the gulp. Popeye sets the size of the gesture, not the design: no pipe, sailor suit, spinach, laugh or tune.

**The bottle.** Amber plastic, about 20 cm tall, with a cream label that reads VITAMIN C in orange capitals. The pellets are round, brown and about 1.5 cm across, large enough to read at arm's length. The rig has `cap` and `fill`; loose pellets are a dozen separate copies on authored paths, with a second set of paths for less than 0 g, in which they float and he snaps them out of the air.

**The pilot.** Dented gray helmet, dark visor pushed up, mask hanging from one clip, green flight suit, harness, and a name patch that reads COMMANDO. The emblem on the patch becomes a winged orange slice, because wings with a star are real pilots' badges.

**It is a gag, not a power-up.** The pellets change no speed, health, damage or aim, and flying works as if nothing happened.

**When it may play in a fight.** Twice a mission at most and three minutes apart. Never with a missile after him, within eight seconds of a hit, below 150 m, above 3 g, or over a radio line that carries an order. If one of these begins, the bottle goes away and the view is clear within 0.2 s.

**What the player sees.** A small live picture of the pilot opens beside the captions, framed like the owner's picture. In cockpit view the paw and the bottle also rise into the lower left, and the view itself never moves. Reduced effects switches the picture off. Photo mode can hold him at any moment of the gulp.

**The rattle** is three shakes, always the same: short, short, long. Hard pellets in a plastic bottle, dry and close, and nothing else in the game sounds like it. It comes half a second before the picture. A fuller bottle is denser, a half-empty one looser, and the empty one keeps the rhythm with nothing but a loose cap. The cues are in [the sound bible](sound-bible.md#cue-sheet-the-vitamin-bottle).

**On the radio.** "Command, he's taking his vitamins again." belongs to Satsuma, on the first mouthful of a fight. Other lines may answer it. None replaces it.

### It is also true

Capybaras [cannot make their own vitamin C](https://en.wikipedia.org/wiki/Capybara). In a [study published in 2000](https://bibliotecadigital.exactas.uba.ar/collection/paper/document/paper_00903558_v36_n1_p97_Cueto), seven young ones fed without it all showed signs of scurvy within 104 days, broken incisors among them. The loading screen may say so:

> Capybaras can't make their own vitamin C. Without it, their front teeth can break. Commando takes no chances.

### Never

- Another label or another pill, or a close shot in which the label cannot be read
- A reward, a cure or a power for taking them, or a line that recommends them
- The gag in co-op or versus. There the bottle stays shut in the harness, and nothing about it crosses the network
- A joke about the color of the pellets. Players will make it without help

## 2. Meanwhile, in the Florida Keys…

![A very large, bored capybara in a taped recliner points a remote at an old television and drinks orange juice from the carton; on the screen, a general under the words SIEGE OF FLORIDA](reference/keys-trailer.png)

### In the owner's words

> The mid-campaign includes a cutscene where the news features a failed CapyX Launch, and a Capy General is updating on the status of the capybara siege of Florida, and a bored, obese capybara is holding his remote outstretched, drinking OJ straight from a carton in a smoky, musty, rusty trailer in a Florida keys swampland:
>
> CAPY: AERIAL COMMANDOS
>
> Mid-campaign cutscene — Meanwhile, in the Florida Keys…
>
> NEWS ANCHOR: "Following this morning's catastrophic CapyX launch failure, we go live to Citrus Command."
>
> GENERAL: "The siege of Florida continues. We are asking every able-bodied capybara to do his part."
>
> The ceiling fan rattles. The carton of orange juice slowly collapses under suction.
>
> He changes the channel.
>
> GENERAL: "…on every major television network until further notice."
>
> He sighs.
>
> CUT TO BLACK.

### How it is built

It runs 44 seconds between missions 6 and 7, the middle of the campaign, and is rendered like the opening film. On 30 December 2026 the owner chose **Citrus Command** for the anchor’s line and captions, and kept the **lit cigarettes** in the ashtray as shown in the reference. The [shot sheet](meanwhile-in-the-keys.md) records both choices. The owner moved the Blender production, edit, voices, music, foley and final mix into M6. Its place in the story stays the same.
