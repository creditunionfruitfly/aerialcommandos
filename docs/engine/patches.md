# RaySynapse fork patches

The baseline is [v0.1.0-alpha.13](https://github.com/creditunionfruitfly/raysynapse/commit/d7ee6189762ca53216cab1b38fe67cad9411c189). Record each subsequent commit on `aerialcommandos` here, including commits ahead of the game's pin.

| Full commit SHA | Purpose | Tests on Windows and WebGPU | Upstream status |
| --- | --- | --- | --- |
| 34572303ff97e0daf1b44fc0119551b0271b3d63 | P1. Translate a complete scene and its history at the frame boundary. [Decision 0002](../decisions/0002-continuous-origin.md) | 118 portable tests and 12 focused Emscripten tests passed. WebGPU on Apple M5 passed six reference pairs with at most 0.285% changed pixels and no cut. Full WebGPU stage suite passed 210 images and 60 timed edits. Windows checks pending. | Fork only, awaiting cross-player review |
