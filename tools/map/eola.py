"""Check the lake outline and water level against the two local public sources."""
import json
import numpy as np
from scipy.interpolate import CubicSpline
from sources import ROOT, RAW, dem_tile, digest, read, warp


def main():
    data = json.loads((ROOT/"data/world/eola.json").read_text())
    m = data["measurements"]
    pins = json.loads((ROOT/"data/pois.json").read_text())["pois"]
    pin = next(item for item in pins if item["id"] == "orlando-lake-eola")
    dem, _ = dem_tile((29, 82, 1, 1))
    image = read(m["aerial"], "naip/eola.tif")
    for file, key in ((dem, "dem"), (image, "aerial")):
        if digest(file.read_bytes()) != m[key + "_sha256"]:
            raise ValueError(f"Source {key} has changed. Review before using the old trace.")
    size = m["review_extent_m"]
    grid = dict(west=pin["east_m"]-size, north=pin["north_m"]+size, step_m=1,
                rows=2*size+1, cols=2*size+1)
    x, z = np.ogrid[-size:size+1, -size:size+1]
    level = float(np.median(warp(dem, grid)[np.hypot(x, z) < m["median_radius_m"]]))
    if round(level, 1) != data["site"]["level_m"]:
        raise ValueError(f"Elevation changed to {level:.4f} m")

    # Measure clockwise from east in the original projected plan, in metres.
    # Interpolate the artist's points by chord length, then sample by azimuth.
    knots = np.array(m["trace_m"] + m["trace_m"][:1])
    distance = np.r_[0, np.cumsum(np.linalg.norm(np.diff(knots, axis=0), axis=1))]
    curve = CubicSpline(distance, knots, bc_type="periodic")
    east, south = curve(np.arange(0, distance[-1], .25)).T
    phase = np.linspace(0, 2*np.pi, len(m["shore_m"]), endpoint=False)
    radii = np.interp(phase, np.arctan2(south, east), np.hypot(east, south), period=2*np.pi)
    if not np.array_equal(np.rint(radii), m["shore_m"]):
        raise ValueError("Radial shore no longer follows the measured outline")
    print(f"Eola waterline {level:.4f} m NAVD88 and {len(radii)} shore stations verified")
    print(f"Review the projected trace against {image.relative_to(ROOT)}. Keep photos under {RAW.relative_to(ROOT)}.")


if __name__ == "__main__":
    main()
