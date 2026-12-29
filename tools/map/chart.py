"""Bake a north-up, label-free topographic relief chart from the public grids."""
import json
import numpy as np
from scipy import ndimage
from PIL import Image

from sources import ROOT, RAW, CONFIG, cover, digest, elevations, lattice


def encode(values):
    flat = values.reshape(-1)
    edges = np.r_[0, np.nonzero(flat[1:] != flat[:-1])[0]+1, flat.size]
    lengths = np.diff(edges)
    codes = flat[edges[:-1]]
    words = []
    for n, color in zip(lengths, codes):
        while n > 4095:
            words.append((int(color) << 12) | 4095)
            n -= 4095
        words.append((int(color) << 12) | int(n))
    return np.array(words, dtype=">u2").tobytes()


def grid_at_chart(values, grid, order=0):
    _, origin = lattice(grid)
    pixels = CONFIG["chart"]["pixels"]
    offset = (np.arange(pixels)+.5) * CONFIG["chart"]["extent_m"] / pixels
    col, row = (~origin) * (offset, offset[::-1])
    return ndimage.map_coordinates(values, np.meshgrid(row-.5, col-.5, indexing="ij"), order=order, cval=0)


def classify(land, height, grid):
    # Let a narrow land or inlet survive even if most of its neighbours are sea.
    wet = np.isin(land, CONFIG["cover"]["classes"]["water"])
    pct = grid_at_chart(ndimage.uniform_filter((~wet).astype(np.float32), 4), grid, 1)
    classes = grid_at_chart(land, grid)
    classes[(classes == 0) & (pct > 0)] = 95
    base = grid_at_chart(ndimage.gaussian_filter(np.where(wet, 0, np.maximum(height, 0)), 6), grid, 1)
    topo = ndimage.gaussian_filter(base, 1.)
    dry = pct > .385
    # Accurate state outline and water margins. These bands describe distance to
    # shore rather than claiming measured depth on a navigation chart.
    offshore = ndimage.distance_transform_edt(~dry)
    spacing = CONFIG["chart"]["shelf_m"] * CONFIG["chart"]["pixels"] / CONFIG["chart"]["extent_m"]
    ink = np.select([offshore<spacing*.34, offshore<spacing, offshore<spacing*2.75, offshore<spacing*6.],
                    [4, 3, 2, 1], default=0).astype(np.uint8)
    cover_type = ndimage.median_filter(classes, size=3)
    soil = np.select([topo>90, topo>60, topo>35, cover_type>=90,
                      np.isin(cover_type,[41,42,43]), cover_type==52], [11,10,9,12,8,7], default=6)
    contours = np.floor(topo/CONFIG["chart"]["contour_m"])
    border = (contours != ndimage.minimum_filter(contours, 2)) & (topo>10)
    soil[border] = 15
    soil[(classes>=21)&(classes<=24)] = 13
    soil[(classes>=23)&(classes<=24)] = 14
    soil[(pct<.76)|(classes==31)] = 5
    ink[dry] = soil[dry]
    # Fort Loofah exists in the game only. Place it on the same coordinates as
    # the airfield geometry. The pilot and labels remain dynamic HUD elements.
    center = json.loads((ROOT/"data/pois.json").read_text())["theaters"][0]["center"]
    air = json.loads((ROOT/"data/world/airfield.json").read_text())
    y, x = np.indices(ink.shape)
    scale = CONFIG["chart"]["extent_m"]/len(ink)
    x = ((x+.5)*scale-center["east_m"])/air["island_east_m"]
    y = (center["north_m"]-(len(ink)-y-.5)*scale)/air["island_south_m"]
    ink[x*x+y*y<=1] = 5
    return ink


def provenance(paths, target, info):
    records = [json.loads(path.with_suffix(path.suffix + ".source").read_text()) for path in paths]
    index = target.with_suffix(".sources.json")
    index.write_text(json.dumps({"_source":info, "sha256":digest(target.read_bytes()), "inputs":records},
                                indent=2) + "\n")
    target.with_suffix(target.suffix+".prov.yaml").write_text(
        f"source: {info}. Input hashes in {index.relative_to(ROOT)}\n"
        'tool: tools/map/chart.py using GDAL and PROJ\n'
        'date: "2026-12-29"\nlicense: US-public-data\nrole: world\n')


def bake(land, height, sources, grid):
    index = classify(land, height, grid)
    palette = np.array(list(CONFIG["colors"].values()), dtype=np.uint8)
    target = ROOT/"data/world/chart.rle"
    target.write_bytes(encode(index))
    provenance(sources, target, "USGS 3DEP, USGS Annual NLCD 2024, original palette and fictional Fort Loofah")
    Image.fromarray(palette[index]).save(RAW/"chart.png")
    print(target.name, target.stat().st_size, "bytes")


if __name__ == "__main__":
    extent, spacing = CONFIG["chart"]["extent_m"], CONFIG["state"]["step_m"]
    size = int(extent/spacing)+1
    grid = dict(west=0, north=extent, cols=size, rows=size, step_m=spacing)
    land, cover_files = cover(grid)
    height, elevation_files = elevations(grid, land)
    bake(land, height, cover_files + elevation_files, grid)
