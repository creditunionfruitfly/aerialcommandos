"""Check the shoreline, water level and urban cover against public sources."""
import argparse
import json
import numpy as np
from scipy.interpolate import CubicSpline
from rasterio.enums import Resampling
from sources import ROOT, RAW, dem_tile, digest, read, warp


def classify(pin, rebuild):
    m = json.loads((ROOT/"data/world/lakefront.json").read_text())["cover"]
    source = read(m["url"], "naip/city.tif")
    if digest(source.read_bytes()) != m["sha256"]:
        raise ValueError("NAIP city sample changed. Review the palette before rebaking.")
    grid = dict(west=pin["east_m"]+m["west_m"], north=pin["north_m"]-m["north_m"],
                step_m=m["spacing_m"], cols=m["side"], rows=m["side"])
    def features(rgb):
        r, g, b = np.asarray(rgb, dtype=float).T
        w = m["chroma_weight"]
        return np.stack([(r+g+b)/3, w*(g-r), w*(b-r)], axis=-1)
    bands = [warp(source, grid, band=i, interpolation=Resampling.average) for i in range(1, 4)]
    pixels = np.stack(bands, axis=-1).reshape(-1, 3)
    if pixels.min()<0 or pixels.max()>255:
        raise ValueError("Incomplete city coverage")
    delta = features(pixels)[:, None, :] - features(m["palette"]["rgb"])[None, :, :]
    fields = np.argmin(np.sum(delta**2, axis=-1), axis=-1).astype(np.uint8)
    packed = (fields[::2]*16+fields[1::2]).tobytes()
    target = ROOT/"data/world/orlando.tint"
    if digest(packed) != m["digest"]:
        raise ValueError("Urban classification changed. Check GDAL and the palette.")
    if rebuild:
        target.write_bytes(packed)
    if target.read_bytes() != packed:
        raise ValueError("Urban cover is out of date. Run with --rebuild.")
    print(f"Verified {fields.size} projected color samples in {len(packed)} bytes")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rebuild", action="store_true", help="Regenerate the classified urban samples")
    args = parser.parse_args()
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
    classify(pin, args.rebuild)
    print(f"Review the projected trace against {image.relative_to(ROOT)}. Keep photos under {RAW.relative_to(ROOT)}.")


if __name__ == "__main__":
    main()
