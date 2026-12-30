# Bath Time’s Over at the Florida playtest

Start **Campaign → New Campaign** to watch the opening and then board the aircraft. **Extras → Bath Time’s Over** returns to the title menu’s screening room. The [playtest guide](../playtest.md) covers captions, sound, replay, skipping and the saved pilot.

The [approved film](../../film/out/bath-times-over.mp4) runs for 90 seconds at 24 frames per second. The [release record](../../data/film-release.json) identifies the exact 92,544,374-byte H.264 and AAC file. The first download of the game does not request it. Each player gets [17 English cues](../../film/out/bath-times-over.en.vtt).

## Picture

Blender 5.3.1 rendered all 2,160 frames in Cycles on Metal. Each frame has Beauty, Albedo, Normal and Motion passes. The [manifest](../../film/manifest.json) ties the scene, render settings, eight production batches and post-production decisions to the resulting images. The 1080p source plates and prints took 115.19 GB. The playtest uses native 1920 × 1080 throughout. The separate 3840 × 2160 archive remains pending because of local storage and rendering limits.

| Scene | Camera stills | Check |
| --- | --- | --- |
| Bath | [Steam](../../film/storyboard/F01_Steam.png) and [eye](../../film/storyboard/F02_Eye.png) | The warm reflection survives the move through the steam. The Colonel’s face and groom remain outside both views. |
| Order | [Boots](../../film/storyboard/F03_Boots.png) and [two-shot](../../film/storyboard/F04_Two.png) | The tilt settles on the Colonel before he speaks. Frames 961–972 replace the splash. |
| Boarding | [Grove](../../film/storyboard/F05_Grove.png) and [bus](../../film/storyboard/F05_Bus.png) | Frames 1269–1392 replace the close view of the bottle. The label keeps its lettering through all three beats. |
| Convoy | [Causeway](../../film/storyboard/F06_Causeway.png) | The passing piers break up the reflected sunrise. The glare on the rail stays below the passengers. |
| Roll call | [Barracks](../../film/storyboard/F07_Barracks.png) | The motion pass closes at the last frame of the camera so no vector from the hangar enters the print. |
| Departure | [Hangar](../../film/storyboard/F08_Hangar.png) and [apron](../../film/storyboard/F08_Title.png) | The logo enters above the three jets. The exposure eases down before the live briefing. |

In the first batch seven child objects of the Colonel could still be submitted before his entrance. Their bounds stayed outside both cameras for all 480 frames. Fresh renders with those objects explicitly hidden at frames 20, 220 and 420 differed by at most 0.053 display levels on average on a scale of 0 to 255. The [production guide](../art/cinema.md) explains the separate render and print checks.

## Screening

The first compressed export triggered the [flash check](../../tools/art/cinema/scan.mjs) under the bridge and beside the passing wheels. The [final grade](../../data/art/lenses.json) reduces the saturation of the reflected sunrise below the deck and rolls off the moving rail highlights. The [test thresholds](../../data/art/screening.json) stayed fixed. All three complete scans of the new cut returned zero warnings, zero held frames and zero unexpected within-shot jumps.

The table shows the peak simultaneous area meeting the repeated-change test. The first number in each pair refers to the entire screen. The second refers to the most affected one of 32 regions.

| Input | General, screen | General, region | Red, screen | Red, region |
| --- | ---: | ---: | ---: | ---: |
| Source prints | 0.337% | 5.111% | 0.356% | 5.278% |
| H.264 with BT.709 conversion | 0.347% | 5.167% | 0.273% | 5.167% |
| H.264 with standard decode | 0.359% | 5.222% | 0.234% | 5.056% |

The Master and Gameplay reviewer each inspected one picture per second across all eight scenes. Both checked the spoken lines against the captions. Gameplay also checked seven full-resolution bottle views and the title. The label is in motion at 79.5 seconds and legible again before the cut to the hangar. These inspections complement the automated scan of every frame. They cannot predict every viewer’s response.

The final three BT.709 frames had a median frame mean of 0.178 in linear light. The [Auto reference](../images/M3-lift-first.png) measured 0.160, a change of −0.156 stops into the live shot. The plain decoder gave −0.315 stops. The original difference before grading was −1.25 stops into Cinematic.

The stereo AAC track runs at 48 kHz. Its measured level is −18.0 LUFS integrated, with a true peak of −1.8 dBTP. The QuickTime copy preserves the compressed audio and picture packets. Its English subtitle track round-tripped all 17 cue times and texts.

## Playback and transfer

The approved [movie](../../film/out/bath-times-over.mp4) is 92,544,374 bytes. A full play in Playwright WebKit 27.2 on the M5 led the local HTTP server to write 1,017,002,218 bytes across 69 overlapping responses. On the same server the [indexed player](../../src/film/segments.js) delivered the same cut in 50 consecutive responses totaling 92,481,995 bytes. These are server writes for the movie payload, excluding request headers and the separate 88,710-byte [index](../../film/out/bath-times-over.mse.json). Safari on the owner's Mac still needs a timing pass.

Desktop WebKit with both Media Source interfaces uses a [fragmented MP4 stream](https://www.w3.org/TR/mse-byte-stream-format-isobmff/). Every group starts at a keyframe. The player checks the returned interval, feeds the decoder in order and pauses reads about eight seconds ahead of playback. Skipping aborts the read and revokes the temporary URL. If the host lacks byte ranges, playback can switch to the ordinary MP4 before the first picture. A later failure returns control to the game without repeating a line.

Cinematics reconstructed the stream through the actual JavaScript player and compared all 2,160 video and 4,220 audio packets with FFprobe. Packet bytes, presentation and decode times, keyframes and the 1,024-sample AAC priming edit match. Both tracks end at 90 seconds.

Electron reads that same MP4 from the bundle. During the [campaign test](../../tools/mac/campaign.mjs), an induced decoder failure returned the player to Extras. Selecting the film again requested fresh bytes and presented pictures before the next deliberate skip. A normal replay can use cached data.

## Repeat the review

With the [game files](../../README.md#getting-started), FFmpeg and FFprobe installed, fetch the movie, Blender scene and ten camera stills. The Python checks verify the source signatures, the delivery and the indexed packet layout. Run both decoders against any new export. The local QuickTime command refuses to overwrite a previous copy.

```sh
git lfs pull --include="film/bath-times-over.blend,film/storyboard/*.png,film/out/bath-times-over.mp4" --exclude=""
python3 tools/art/cinema/stills.py --check
python3 tools/film/encode.py --check
python3 -B tools/film/fragments.py --check
node tools/art/cinema/scan.mjs --video film/out/bath-times-over.mp4 --bt709
node tools/art/cinema/scan.mjs --video film/out/bath-times-over.mp4
python3 tools/film/screening.py
```

Use [the browser trials](S2-browser.md) to time the skip separately from the complete film. Test the [Windows video surface](S2-flight-assets.md) on the review PC after the package passes CI.
