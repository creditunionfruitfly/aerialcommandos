# New Campaign in the browser

## Reproduce the first visit

Start a new browser profile on a hardware WebGPU adapter. Use Auto at the title, choose Campaign immediately and then New Campaign. Compare Marmalade on the steps, the close-up of the bottle, the salute and the first six seconds on the runway. Play the whole film separately. Waiting at the title or watching the whole film gives the graphics compiler time that a pilot who skips will never see.

```sh
./dev package --web --pinned
pnpm exec playwright install firefox webkit chromium
VISIBLE_QA=1 BROWSER=firefox EVIDENCE_DIR=builds/qa/firefox node tools/qa/briefing.mjs
BROWSER=webkit EVIDENCE_DIR=builds/qa/webkit node tools/qa/briefing.mjs
BROWSER=chromium EVIDENCE_DIR=builds/qa/chromium node tools/qa/briefing.mjs
BROWSER=webkit EVIDENCE_DIR=builds/qa/webkit-film node tools/qa/opening.mjs
```

Each command can take a running site URL as its final argument. [The test](../../tools/qa/briefing.mjs) uses a fresh profile at 1440 × 900 CSS pixels and 2× display density. Keep the window visible for Firefox. The headless Firefox build on this Mac offered no WebGPU adapter. The WebKit run exercises Playwright's build of WebKit.

For a run in the installed Safari or Firefox, start `node tools/qa/briefing-local.mjs` after packaging. Open its loopback address in a fresh window. Select Campaign, wait for the prompt, press Enter and keep the tab visible. The timing table appears after six seconds on the runway. Save the JSON there if needed. The [local check](../../tools/qa/briefing-local.mjs) uses a temporary copy of the packaged player and the same recorder as the automated check. The results stay on the computer. Stop the local server with Ctrl+C.

The JSON includes the browser version, commit, drawing buffer changes and raw display times. FPS counts submitted game frames within those display intervals. The delay columns measure the intervals between display callbacks. A callback can repeat a picture. This diagnostic therefore complements the GPU timestamps from `./dev measure`. State probes occur at most once each [150 ms](../../data/measurement.json), so a transition can land in the adjacent interval. The first observed moving frame gives an upper bound on the wait after New Campaign. The combined `briefingTotal` includes the first-pose hold. Check `titleMs` and `firstMotionMs` as well as the moving dialogue.

When the opening is enabled, the briefing test holds Q to skip it. Run [the screening](../../tools/qa/opening.mjs) in a different evidence directory to let the whole film play. Both store `summary.film` in `briefing.json`. The first motion time includes the full wait from New Campaign. Compare `handoffMs` to separate the delay after the last film frame or skip from time spent watching. The recorder tracks the duration of each buffering interval and distinguishes a successful skip from a missing decoder. The screening also checks frame loss, sound settings, captions, the end of the film and the return to flight.

## What changed

The reference was the owner's [HoldMyHand checkout](https://github.com/creditunionfruitfly/holdmyhand/tree/15f67cd49541c97fce8722da4961f2e47792ca3f). Its [moving trial](https://github.com/creditunionfruitfly/holdmyhand/commit/64ad7ff17bcc2edfd5735f74df9f0f9f80c64ad4) samples a real animated scene under the loading screen. Its [crowd update](https://github.com/creditunionfruitfly/holdmyhand/commit/e9d45ae5697795a17d514da91afff74059b9251e) excludes idle actors from expensive updates. Capy uses those two ideas in its own code. No media or game content was imported.

- [Auto](../../src/platform/flight-size.mjs) runs Performance lighting. It can draw sharper menu text on a capable adapter. During movement it uses the starter's late-frame test to reduce the scene budget from 921,600 through 746,496 to 518,400 pixels. A slower adapter can start lower. [Manual, saved and scripted selections](../../tests/browser.test.mjs) retain their own settings.
- [The crew and aircraft](../../src/art/sortie.cpp) are close together in the animation buffer. The range spanning the moving vertices in the Tangent briefing fell from 26,773,440 to 9,005,376 bytes. It is 7,493,760 bytes on the runway. These are logical pose ranges. The driver determines the actual traffic. [The replay](../../tools/qa/play.mjs) checks the extra cost of the Colonel against flight.
- [The runway](../../src/world/landscape.cpp) can finish loading behind the menu. The game prepares the briefing sounds in advance. The browser [first pose](../../src/film/first-pose.hpp) keeps the story clock still while graphics settle. The skip control keeps its own clock.
- The local web server streams the uncompressed asset archive to avoid constructing a second large Blob in WebKit. The release player loads the finished movie on demand. Separate movie stems stay out of the startup archive.

## Investigation on Apple M5

The following local runs were taken during film production on a 16 GB Mac. The player was served under `/aerialcommandos/`. Compiler caches, other GPU work and the window manager affect timing. These measurements show why a first-visit check matters. They do not qualify a reference machine.

| Stage | Browser | Title in s | First shot FPS | Moving briefing FPS | Runway FPS | Briefing p95 in ms | Worst interval in ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Original Auto, warmed | Firefox 162 | 10.68 | 18.13 | 21.91 | 20.85 | 83.34 | 316.68 |
| Original Auto | WebKit 27.2 | 7.06 | 12.89 | 18.77 | 22.14 | 95 | 547 |
| Performance Auto, warmed | Firefox 162 | 6.78 | 50.47 | 51.49 | 56.86 | 33.34 | 133.34 |
| Performance Auto, warmed | WebKit 27.2 | 7.09 | 54.42 | 54.11 | 59.02 | 26 | 76 |
| First visit at `264f9fd` | Firefox 162 | 55.85 | 5.52 | 15.57 | 59.18 | 50 | 4,116.68 |
| First visit at `264f9fd` | WebKit 27.2 | 26.75 | 50.91 | 53.97 | 52.14 | 25 | 163 |
| First visit at `264f9fd` | Chromium | 7.41 | 59.72 | 56.37 | 59.18 | 16.8 | 66.6 |

The cold Firefox trace needed over 20 seconds to move one second into the first shot. A separate WebKit trace of the next build still found 22 asynchronous render programs starting at or after game frame 12. Several started after the first live cut. The [startup review](M3-web-startup.md) describes the change to the optional upscaler and how to check saved settings.

### First check after deferring the upscaler

Local test build `2e7e571` used the C++ and shaders from `66a957b`, RaySynapse `2c1621c` and fast texture import. Two fresh browser profiles timed graphics calls with the campaign movie disabled. Renderer caches could carry over between profiles. The measurements include ongoing Cycles work and are useful for locating startup stalls. Neither browser began a single optional upscaling pass.

| Browser | Title in s | First motion in ms | First shot FPS | Moving briefing FPS | Including hold FPS | Runway FPS | Moving p95 in ms | Worst moving interval in ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Firefox 162 | 12.38 | 387 | 52.57 | 56.78 | 56.10 | 55.70 | 17.66 | 115.92 |
| WebKit 27.2 | 10.70 | 188 | 34.08 | 42.13 | 41.92 | 48.23 | 43 | 90 |

Firefox started three more scene programs after frame 11. All were complete within 36 ms of submission. In WebKit all pipeline creation calls had started by frame 11. WebKit still ran the steps shot slower than flight while the GPU was shared. The shot-by-shot numbers keep that gap visible.

## M3 playtest with the finished opening

The [startup changes](M3-web-startup.md) keep optional upscaling programs out of the initial load. Browser Auto uses compact focus with the same camera moves, lens and aperture. The [visibility test](M3-briefing.md) covers the actors outside the frame. Manual settings and the desktop players keep their focus options.

At `a4dac0b`, all four full screenings displayed 2,160 frames and all 17 caption cues with zero drops. Each decoder reported a wait at startup, then played through. The [stream review](M3-screening.md) covers the player and transfer checks. The table measures the live scene after the pre-rendered film. Handoff is the time from the last movie event to the first observed moving shot. The state probe samples every 150 ms, so treat handoff as an upper bound.

| Player | Film | First shot FPS | Whole briefing FPS | Runway FPS | Briefing p95 ms | Worst ms | Handoff ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Firefox 162.0.2 | Watched | 60.00 | 60.00 | 60.00 | 17.14 | 17.60 | 207 |
| WebKit 27.2 | Watched | 60.00 | 60.00 | 60.00 | 17.00 | 18.00 | 151 |
| Chromium | Watched | 60.00 | 60.00 | 60.00 | 16.80 | 16.80 | 143 |
| Electron 45.8.2 | Watched | 60.00 | 60.00 | 60.00 | 17.50 | 17.70 | 123 |
| Firefox 162.0.2 | Skipped, first run | 59.98 | 56.73 | 60.00 | 17.50 | 66.66 | 99 |
| Firefox 162.0.2 | Skipped, second run | 59.99 | 60.00 | 60.00 | 17.22 | 17.64 | 103 |
| Firefox 162.0.2 | Skipped, third run | 60.00 | 60.00 | 60.00 | 17.24 | 17.66 | 106 |
| WebKit 27.2 | Skipped, first run | 60.01 | 60.00 | 60.00 | 18.00 | 18.00 | 120 |
| WebKit 27.2 | Skipped, second run | 60.00 | 60.00 | 59.99 | 17.00 | 18.00 | 119 |
| Chromium | Skipped | 60.00 | 60.00 | 60.00 | 16.70 | 16.80 | 164 |

The first Firefox skip averaged 51.87 FPS during Call. The slow frames clustered five to seven seconds after New Campaign. Both repeats kept 60 FPS in that shot. No input or setting changed between them. This leaves a first-run risk on other machines.

The tests used a 16 GB Apple M5, the local pinned package, a separate profile per launch and 2× display density. The renderer and operating system could reuse compiled programs across trials. Installed Firefox used a visible 1440 × 779 viewport with a 1305 × 706 moving scene. The Playwright Firefox binary on this machine could not decode the H.264 track. Playwright WebKit and Chromium used 1440 × 900 with 1214 × 759 scenes. Electron used 1440 × 832 with a 1263 × 730 scene. The WebKit timings are a proxy for Safari. The installed Safari has remote automation off. The [local probe](../../tools/qa/briefing-local.mjs) works without a settings change.

## Motion and frame timing

Auto used to read the system clock near the end of the draw. A longer draw followed by a short one could trip its late-frame test even when both reached the next refresh. In a 90-frame stretch after the first reduction on Firefox at `2e7e571`, 14 of the intervals between graphics submissions passed 25 ms. Only two intervals between display callbacks passed 25 ms. In the next stretch, the display missed that mark once. Auto still cut the picture from 1093 × 683 to 911 × 569.

The [timing code](../../src/platform/flight-size.mjs) now samples the document’s animation clock on a game submission. It skips the title menus, changes in Graphics, hidden tabs and film playback. Opening the chart, pausing a flight or entering Photo still counts toward the sample. In a controlled test alternating 1 ms and 12 ms of work over 90 display callbacks, Firefox counted zero late callbacks and 43 late returns from the work. WebKit counted one and 45. The animation clock matched the late callback counts in both browsers. The [regression test](../../tests/browser.test.mjs) also verifies that genuinely slow 30 Hz output can still lower the pixel budget.

## Matching the first daylight shot

On the same 1280 × 720 display, the Performance preset originally left the Colonel's uniform and Commando's cockpit in deep shadow. The first view on the steps measured 0.107 in linear light. Cinematic, which meters the view, measured 0.176. The [fixed gain](../../data/presets.json) of 1.5 brought Performance to 0.160 and left the metered presets unchanged. Auto uses Performance lighting.

| Original setting | Revised setting |
| --- | --- |
| ![Marmalade on the steps at the original exposure](../images/M3-normal-first.png) | ![Marmalade on the steps at the revised exposure](../images/M3-lift-first.png) |
| ![Original exposure above Tampa Bay](../images/M3-normal-sunshine-skyway.png) | ![Revised exposure above Tampa Bay](../images/M3-lift-sunshine-skyway.png) |

Fourteen pairs from the briefing, runway, chase and cockpit cameras, pilot view and chart approaches were compared on the same Mac. Motion during input and capture means the pairs can differ by a few frames. The analysis linearized each sRGB channel and applied the [screening weights](../../data/art/screening.json). At the revised gain the brightest 99.5th percentile across these views was 0.566. The portion at or above 0.98 luminance rounded to 0.000% in every view. The clouds still show their shaded undersides, the dial markings are visible and the patches of deeper blue stand out from the sunlit shallows. The [film handoff](../art/cinema.md) compares the final graded apron with Cinematic. The change to the revised Auto levels was −0.126 stops across the three opening captures.
