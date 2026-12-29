"""Bake the coastal/inland boundary and a smooth inverse projection for both players."""
import json
import numpy as np
from scipy import ndimage
import pyproj
from sources import ROOT, CONFIG, PROJECT, cover, digest


SEA = ROOT / "data/sea"
GEOGRAPHY = json.loads((SEA / "geography.json").read_text())
PARAM = GEOGRAPHY["map"]
EXTENT = CONFIG["chart"]["extent_m"]
CENTER = EXTENT * .5


def coordinates():
    """Fit the inverse EPSG:3086 on normalized chart XY. Retain an independent error check."""
    degree = PARAM["fit_order"]
    powers = [(i, j) for i in range(degree + 1) for j in range(degree + 1 - i)]

    def samples(side):
        a, b = np.meshgrid(*[np.linspace(-1, 1, side)] * 2)
        a, b = a.ravel(), b.ravel()
        poly = np.stack([a**i * b**j for i, j in powers], axis=1)
        longitude, latitude = PROJECT.transform((a + 1) * CENTER, (b + 1) * CENTER)
        return poly, np.stack((latitude, -longitude), axis=1)

    poly, values = samples(PARAM["fit_side"])
    coeff = np.linalg.lstsq(poly, values, rcond=None)[0].round(10)
    poly, values = samples(PARAM["check_side"])
    residual = np.max(np.abs(poly @ coeff - values), axis=0)
    if max(residual) > PARAM["max_error_deg"]:
        raise ArithmeticError("Coastal latitude or longitude exceeds design tolerance")
    return [list(power) + row.tolist() for power, row in zip(powers, coeff)], residual.round(10).tolist()


def coast():
    """Classify connected open sea at 200 m before feathering across the swash zone."""
    spacing = CONFIG["state"]["step_m"]
    side = PARAM["raster_size"]
    step, remainder = divmod(EXTENT, side * spacing)
    if remainder or step % 2:
        raise ValueError("Coast sample centers must fall on the 200 m lattice")
    grid = dict(west=0, north=EXTENT, step_m=spacing, cols=side*step+1, rows=side*step+1)
    land, inputs = cover(grid)
    water = np.isin(land, CONFIG["cover"]["classes"]["water"])
    labels, _ = ndimage.label(water, np.ones((3, 3), bool))
    component = np.argmax(np.bincount(labels.ravel())[1:]) + 1
    if not labels[-1, 0] == component == labels[-1, -1]:
        raise ValueError("Gulf and Atlantic disconnected")
    # Preserve thin channels entering a bay within a coarser texture cell.
    area = (labels[:-1, :-1] == component).reshape(side, step, side, step)
    centers = area.any(axis=(1, 3))
    distance = ndimage.distance_transform_edt(~centers) * step * spacing
    t = np.clip((distance - PARAM["estuary_m"]) / (PARAM["inland_m"] - PARAM["estuary_m"]), 0, 1)
    mask = np.rint(255 * (1 - (3 - 2*t)*t*t)).astype(np.uint8).ravel()

    starts = np.r_[0, np.flatnonzero(mask[:-1] != mask[1:]) + 1, mask.size]
    result = bytearray()
    for begin, end in zip(starts[:-1], starts[1:]):
        while begin < end:
            size = min(255, end - begin)
            result.extend([mask[begin], size])
            begin += size
    return result, [json.loads(p.with_suffix(p.suffix+".source").read_text()) for p in inputs]


def bake():
    coeff, residual = coordinates()
    mask, inputs = coast()
    project = pyproj.Transformer.from_crs(4269, CONFIG["crs"], always_xy=True)
    samples = {name: [round(x, 2) for x in project.transform(lon, lat)]
               for name, (lat, lon) in GEOGRAPHY["samples"].items()}
    record = {
        "_source": "tools/map/coast.py. USGS Annual NLCD 2024. Inverse NAD83 Florida GDL Albers derived from PROJ. Terms are exponents of normalized east and north followed by degrees north and west. Error checked on an independent grid. Sample positions in metres, EPSG:3086.",
        "inputs": inputs, "sha256": digest(mask), "terms": coeff,
        "max_error_deg": residual, "samples": samples
    }
    (SEA / "coast.rle").write_bytes(mask)
    (SEA / "coast.sources.json").write_text(json.dumps(record, indent=2) + "\n")
    print("Coast mask:", len(mask), "bytes. Latitude/longitude errors in degrees:", residual)


if __name__ == "__main__":
    bake()
