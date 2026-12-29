"""Screen consecutive frames from tools/mac/rig.mjs for a flash across the canopy."""
import json
from pathlib import Path
import sys
from PIL import Image, ImageChops, ImageStat

limits = json.loads(Path("data/art/fit.json").read_text())["motion"]
for folder in map(Path, sys.argv[1:]):
    for name in ("cockpit", "pilot", "chase", "cockpit-bank", "pilot-bank", "chase-bank"):
        frames = sorted((folder / name).glob("*.png"))
        assert len(frames) >= 2, (folder, name, "no sequence")
        largest, jump, previous = 0, 0, None
        for file in frames:
            with Image.open(file) as picture:
                pixels = picture.convert("L")
            mean = ImageStat.Stat(pixels).mean[0]
            if previous is not None:
                assert int(file.stem) == number + 1, (name, "missing frame")
                changed = ImageChops.difference(pixels, previous).histogram()
                area = sum(changed[limits["luminance_step"]:]) / (pixels.width*pixels.height)
                largest = max(largest, area)
                jump = max(jump, abs(mean-level))
            previous, level, number = pixels, mean, int(file.stem)
        print(folder.name, name, len(frames), "peak area %.2f%%, level step %.2f" % (largest*100, jump))
        assert largest < limits["frame_fraction"] and jump < limits["max_average_step"], (folder, name, "check the canopy and exposure")
