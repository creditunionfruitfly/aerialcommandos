# Reference machines

The owner selects the two machines used to judge frame time. Leave unknown values blank. A hosted build runner cannot establish these results.

| Record | Windows player | Browser player |
| --- | --- | --- |
| Owner's machine name | | |
| Date and game commit | | |
| OS and version | | |
| CPU and installed RAM | | |
| Graphics adapter and driver | | |
| Graphics memory | | |
| Graphics capability | DXR 1.1 check pending | WebGPU adapter pending |
| Browser and version | N/A | |
| Display, resolution and refresh rate | | |
| Power mode | | |
| Preset, MSAA, render scale and upscaling | | |
| Median, p95 and p99 frame time in ms | | |
| Hitches and dropped frames | | |
| Check JSON, measurement and screenshot links | | |

Start with `./dev doctor`. On Windows use `./dev.cmd check --all --json`. Run `./dev measure --keep good` for the selected player and capture the same [Loofah flight](../../tests/flights/loofah.json) for comparisons. Record adapter and settings with the evidence. Keep identifying details such as serial numbers out of this public file.
