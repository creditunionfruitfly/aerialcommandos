"""Build and verify the permanent riverbed and land-cover classes for Tampa."""
import argparse
import json
import numpy as np
from rasterio.enums import Resampling
from scipy.ndimage import distance_transform_edt, label
from sources import ROOT, RAW, dem_tile, digest, read, warp


def bake():
    d = json.loads((ROOT/"data/world/riverfront.json").read_text())
    g, source = d["grid"], d["input"]
    points = json.loads((ROOT/"data/pois.json").read_text())["pois"]
    pin = next(x for x in points if x["id"] == "tampa")
    grid = dict(west=pin["east_m"]+g["west_m"], north=pin["north_m"]-g["north_m"],
                cols=g["side"], rows=g["side"], step_m=g["step_m"])
    image = read(source["aerial"], "naip/river.tif")
    dem, records = dem_tile(source["dem_tile"])
    dem_source = json.loads(records[0].with_suffix(".tif.source").read_text())
    if (digest(image.read_bytes()) != source["aerial_sha"] or
            dem_source["sha256"] != source["elevation_sha"] or dem_source["url"] != source["elevation"]):
        raise ValueError("Ground or imagery changed. Review the waterfront against the new inputs.")
    rgb = np.stack([warp(image, grid, band=i, interpolation=Resampling.average)
                    for i in (1, 2, 3)], axis=-1)
    height = warp(dem, grid)
    if not np.isfinite(height).all() or height.min() < -100 or rgb.min() < 0 or rgb.max() > 255:
        raise ValueError("Missing Tampa source coverage")

    # Preserve the complete branch network of the river. Ignore isolated
    # inland depressions and cap newly exposed coast above the wave crests.
    components, count = label(height < g["wet_m"])
    if not count:
        raise ValueError("River missing from the height field")
    wet = components == 1 + np.argmax(np.bincount(components.ravel())[1:])
    distance = np.where(wet, distance_transform_edt(wet), distance_transform_edt(~wet))
    shore = np.clip(np.rint(distance), 0, 15).astype(np.uint8)
    dry = np.rint(np.maximum(height, g["min_m"]) * g["height_scale"])
    if np.max(dry) > 255 or np.min(dry) < 1:
        raise ValueError("Urban terrain outside the packed height range")
    code = np.where(wet, 0, dry).astype(np.uint8)

    # No photographic texture or text is retained. One of sixteen city
    # colors occupies the high nibble. The low nibble counts cells to shore.
    palette = np.asarray(source["colors"], dtype=np.float64)
    delta = rgb.reshape(-1, 1, 3) - palette
    tones = np.argmin(np.sum(delta**2, axis=-1), axis=-1).reshape(wet.shape)
    tint = np.where(wet, 0, tones).astype(np.uint8)
    packed = np.stack((code, tint*16 + shore), axis=-1).tobytes()
    if digest(packed) != source["grid_sha"]:
        raise ValueError(f"Unexpected river grid {digest(packed)}. Check source versions and classification.")
    return packed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rebuild", action="store_true", help="Write the verified local relief and color classes")
    args = parser.parse_args()
    packed = bake()
    path = ROOT/"data/world/tampa.tint"
    if args.rebuild:
        path.write_bytes(packed)
    if path.read_bytes() != packed:
        raise ValueError("Tampa relief is stale. Run with --rebuild.")
    print(f"Verified {len(packed)//2:,} city cells in {len(packed):,} bytes. Raw inputs remain under {RAW}.")


if __name__ == "__main__":
    main()
