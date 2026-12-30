"""Build the permanent Florida grid, the flying corridor and local surveys.

Python 3.12, tools/map/requirements.txt. All projection, resampling, classification
and packaging happen here, never on a player's machine. Unknown datums are skipped.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import struct
import xml.etree.ElementTree as XML
import zlib

import numpy as np
from scipy import ndimage
from PIL import Image
import rasterio
import tifffile

from sources import CONFIG, RAW, ROOT, cover, digest, download_overview, elevations, lattice, read, warp

STREAM = json.loads((ROOT / "data/world/stream.json").read_text())
ENC = STREAM["encoding"]
TARGET = ROOT / "theaters/florida"
MISSING = -9999
MAGIC = b"FLA1"
HEADER = struct.Struct("<4sBBHiiHHHHII")
DATE = "2026-12-29"


def footprint(group, x, y, edge=None):
    edge = edge or group["edge_m"]
    pixels = edge // group["step_m"] + 1
    return dict(west=x, north=y, step_m=group["step_m"], cols=pixels, rows=pixels, guard=group["guard"])


def cover_grid(grid, name):
    (rows, cols), transform = lattice(grid)
    if rows != cols:
        raise ValueError("WCS requests use square source footprints")
    return cover(grid, extent=rasterio.transform.array_bounds(rows, cols, transform), pixels=cols, name=name)


def cudem(grid, wanted, survey=None):
    """Take the best requested level we can verify, with no datum guessing."""
    provider = CONFIG["bathymetry"]
    root = provider["root"]
    base, directory = root.split(".com/", 1)
    listing = read(base + ".com/?list-type=2&prefix=" + directory + "/", "cudem/index.xml")
    names = [n.text.rsplit("/", 1)[-1] for n in XML.parse(listing).getroot().findall(".//{*}Key")
             if n.text.lower().endswith(".tif")]
    if survey is not None:
        # Rebuilding a reviewed theater needs only the selected COG headers.
        chosen = {Path(key).name for key in survey["inputs"] if key.startswith("cudem/")}
        chosen.update(survey["excludedNoDatum"])
        names = [name for name in names if name in chosen]
    shape, origin = lattice(grid)
    west, south, east, north = rasterio.transform.array_bounds(*shape, origin)
    skipped = []

    def source(name):
        address = root + "/" + name
        header = read(address, "cudem/headers/" + name, 65536)
        with rasterio.open(header) as item:
            left, bottom, right, top = rasterio.warp.transform_bounds(item.crs, CONFIG["crs"], *item.bounds)
        if right < west or left > east or bottom > north or top < south:
            return None
        with tifffile.TiffFile(header) as tif:
            if provider["datum"] not in tif.pages[0].description:
                skipped.append(name)
                return None
            factor = min(wanted, 1 << (len(tif.pages)-1))
        return download_overview(address, "cudem", factor, provider["datum"])

    depth = np.full(shape, MISSING, np.float32)
    paths = [listing]
    with ThreadPoolExecutor(max_workers=1 if survey is not None else 3) as pool:
        for item in pool.map(source, names):
            if item is not None:
                path, source_path = item
                warp(path, grid, depth)
                paths.append(source_path)
    print(f"{len(paths)-1} validated CUDEM inputs. {len(skipped)} headers lack a vertical datum.", flush=True)
    return depth, paths, sorted(skipped)


def aerial(tile, grid):
    # The server's TIFF embeds its actual footprint. ArcGIS may adjust its
    # extent for aspect ratio, so trust that transform, not the request bbox.
    left, bottom, right, top = tile["imagery"]
    count = tile.get("sections", 1)
    pixels = ENC["aerial_pixels"] // count
    paths = []
    rgb = [np.full(lattice(grid)[0], -1, np.float32) for _ in range(3)]
    for row in range(count):
        for col in range(count):
            dx, dy = (right-left)/count, (top-bottom)/count
            box = (left+dx*col,bottom+dy*row,left+dx*(col+1),bottom+dy*(row+1))
            bounds = ",".join(f"{v:.3f}" for v in box)
            name = tile["id"] + (f"-{col}-{row}" if count > 1 else "")
            url = CONFIG["aerial"]["root"] + f"?bbox={bounds}&bboxSR=4326&imageSR=4326&format=tiff&size={pixels},{pixels}&f=image"
            path = read(url, f"naip/{name}.tif")
            with rasterio.open(path) as image:
                if image.crs.to_epsg() != 4326 or image.count < 3:
                    raise ValueError("Unexpected NAIP bands or projection")
            for channel in range(3):
                warp(path, grid, rgb[channel], band=channel+1, fill=-1)
            paths.append(path)
    if any(np.min(c) < 0 or np.max(c) > 255 for c in rgb):
        raise ValueError("NAIP swath does not contain the theater")
    r, g, b = [np.rint(c).astype(np.uint16) for c in rgb]
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3), paths


def distance_field(wet):
    """Signed shore distance in grid cells, negative on land. Clamp far samples.

    Each subwindow extends past the clamp distance. This bounds peak RAM and
    the transform still agrees bit-for-bit across adjacent subwindows.
    """
    scale, bias = ENC["coast_scale"], ENC["coast_bias"]
    edge, overlap = 640, bias//scale + 1
    field = np.empty(wet.shape, np.uint8)
    for j in range(0, wet.shape[0], edge):
        for i in range(0, wet.shape[1], edge):
            y, x = max(0, j-overlap), max(0, i-overlap)
            patch = wet[y:j+edge+overlap, x:i+edge+overlap]
            if patch.all() or not patch.any():
                field[j:j+edge, i:i+edge] = 255 if patch[0, 0] else 0
                continue
            dist = ndimage.distance_transform_edt(patch) - ndimage.distance_transform_edt(~patch)
            dist -= np.where(patch, .5, -.5)
            crop = dist[j-y:j-y+edge, i-x:i-x+edge]
            field[j:j+edge, i:i+edge] = np.clip(np.rint(bias + scale*crop), 0, 255).astype(np.uint8)
    return field


def coastal_floor(grid, group, land, terrain, wet, survey, *, verify_sand=False):
    water, bathy, skipped = cudem(grid, group["depth_factor"], survey)
    # Land cover can follow the road across a bridge. Its deck belongs to the
    # landmark model, never to a raised wall of dirt across the ship channel.
    classes = CONFIG["cover"]["classes"]
    submerged = ((water != MISSING) & (water < -ENC["bridge_depth_m"]) &
                 np.isin(land, classes["built"]))
    if verify_sand:
        # Naples has NLCD sand cells a full sample seaward of the bank.
        # Retain the published cover unless both NAVD88 grids place that
        # sample below the shallowest modeled floor. Never infer from nodata.
        threshold = -ENC["min_depth_m"]
        submerged |= (np.isin(land, classes["sand"]) &
                      (water != MISSING) & (water < threshold) &
                      (terrain != MISSING) & (terrain < threshold))
    wet |= submerged
    land[submerged] = 11
    measured = wet & (water != MISSING) & (water < -ENC["min_depth_m"])
    distance = distance_field(wet)
    # Local modeled shallows are identified in the manifest, never described
    # as sounding data. Unmeasured inland depths remain shallow.
    shelf = np.clip((distance.astype(np.float32) - ENC["coast_bias"]) / ENC["coast_bias"], 0, 1)
    fallback = np.where(land == 250, ENC["offshore_depth_m"], ENC["inland_depth_m"]).astype(np.float32)
    bed = -ENC["min_depth_m"] - shelf * (fallback - ENC["min_depth_m"])
    # Feather the edge of actual survey coverage. This prevents a square step
    # in the bed at a file limit but leaves the measured channel untouched.
    coverage = distance_field(water != MISSING)
    weight = np.clip((coverage.astype(np.float32)-ENC["coast_bias"]) /
                     (ENC["soundings_edge_cells"]*ENC["coast_scale"]), 0, 1)
    bed[measured] += weight[measured] * (water[measured] - bed[measured])
    terrain[~wet] = np.maximum(ENC["min_height_m"], terrain[~wet])
    terrain[wet] = bed[wet]
    return distance, measured, bathy, skipped


def classify(grid, land, group, imagery=None, survey=None, raised_lakes=False, *, verify_sand=False):
    terrain, dem = elevations(grid, land, group["dem_resolution"], group["dem_factor"])
    # Open water has a flat mean surface at zero. The (usually quite different)
    # floor receives measured depths only where a matching vertical datum exists.
    wet = np.isin(land, CONFIG["cover"]["classes"]["water"])
    if np.any((terrain == MISSING) & ~wet):
        raise ValueError("Missing dry-land elevation")
    if raised_lakes:
        # Landlocked lakes retain 3DEP's surface elevations and NAIP color.
        # Cutting those cells down to the sea would open cliffs in the city.
        if np.any(terrain <= 0):
            raise ValueError("Inland theater needs above-sea elevations at every sample")
        distance = distance_field(wet)
        measured = np.zeros_like(wet)
        bathy, skipped = [], []
    else:
        distance, measured, bathy, skipped = coastal_floor(
            grid, group, land, terrain, wet, survey, verify_sand=verify_sand)
        if imagery is not None:
            imagery[wet] = 0
    quantized = np.rint(terrain * ENC["height_scale"])
    if not np.isfinite(quantized).all() or np.max(np.abs(quantized)) > 32767:
        raise ValueError("Height outside signed decimetres")
    tiles = dict(height=quantized.astype("<i2"), cover=land.copy(), distance=distance, measured=measured)
    if imagery is not None:
        tiles["aerial"] = imagery
    return tiles, dem + bathy, skipped


def trim(data, grid, x=0, y=0, width=None, height=None):
    guard = grid.get("guard", 0)
    width = width or grid["cols"]
    height = height or grid["rows"]
    left, top = guard + x, guard + y
    return {k:v[top:top+height, left:left+width] for k, v in data.items()}


def strips(data):
    # Independent zlib streams bound both decode time per slice and scratch RAM.
    # Each row resets its first-order predictor, so damaged inputs cannot escape
    # their block. 16-bit differences intentionally wrap in two's complement.
    rows, cols = data["height"].shape
    step = max(1, ENC["strip_samples"] // cols)
    for i in range(0, rows, step):
        end = min(i + step, rows)
        height = data["height"][i:end]
        delta = height.copy()
        delta[:, 1:] -= height[:, :-1]
        folded = ((delta << 1) ^ (delta >> 15)).astype(np.uint16)
        planes = [folded.astype(np.uint8), (folded >> 8).astype(np.uint8),
                  data["cover"][i:end], data["distance"][i:end]]
        if "aerial" in data:
            raw = data["aerial"][i:end]
            planes.extend([raw.astype(np.uint8), (raw >> 8).astype(np.uint8)])
        yield np.stack(planes).tobytes()


def pack(data, grid):
    count = 6 if "aerial" in data else 4
    rows, cols = data["height"].shape
    stream = bytearray()
    for block in strips(data):
        compressed = zlib.compress(block, level=6)
        stream.extend(struct.pack("<I", len(compressed)))
        stream.extend(compressed)
    header = HEADER.pack(MAGIC, ENC["format_version"], count, grid["step_m"], grid["west"], grid["north"],
                         cols, rows, max(1, ENC["strip_samples"]//cols), 0,
                         count * rows * cols, zlib.crc32(stream))
    return header + stream


def sidecar(file, source, license_name, date=DATE):
    file.with_suffix(file.suffix + ".prov.yaml").write_text(
        f"source: {source}\ntool: tools/map/tiles.py using GDAL, PROJ and zlib\n"
        f'date: "{date}"\nlicense: {license_name}\nrole: world\n')


def urban_relief(grid, data, target):
    """Keep street and tree grades stable while the wider Orlando survey loads."""
    district = json.loads((ROOT / "data/world/lakefront.json").read_text())["relief"]
    spacing = district["step_m"]
    col, dx = divmod(district["west_m"] - grid["west"], spacing)
    row, dz = divmod(grid["north"] - district["north_m"], spacing)
    if spacing != grid["step_m"] or dx or dz or min(col, row) < 0:
        raise ValueError("The permanent relief must align with the survey")
    n = district["side"]
    cut = np.s_[row:row+n, col:col+n]
    height = data["height"][cut]
    if height.shape != (n, n) or np.any(height <= 0):
        raise ValueError("Invalid inland relief window")
    wet = np.isin(data["cover"][cut], CONFIG["cover"]["classes"]["water"])
    words = height.astype(np.uint16) | (wet.astype(np.uint16) << 15)
    payload = words.astype(">u2").tobytes()
    if digest(payload) != district["digest"]:
        raise ValueError("Orlando heights changed. Review the park and commercial ground first.")
    target.write_bytes(payload)
    sidecar(target, "USGS 3DEP 1/3 arc second NAVD88 heights and USGS Annual NLCD 2024 water mask. "
                    "Grid lake-eola in theaters/florida/manifest.json", "US-public-data")


def quicklook(data):
    cover_data = data["cover"]
    height = data["height"].astype(np.float32) / ENC["height_scale"]
    wet = height < 0
    # Contact sheets are diagnostic products of the grid, kept out of the game.
    pink = [193,177,151]
    tones = np.array([[18,84,96],[215,205,161],[83,119,69],[49,88,68],pink], np.float32)
    kind = CONFIG["cover"]["classes"]
    layer = np.select([wet, cover_data==31, np.isin(cover_data, kind["wetland"]),
                       np.isin(cover_data, kind["built"])], [0, 1, 3, 4], default=2)
    color = tones[layer]
    if "aerial" in data:
        rgb = data["aerial"]
        photo = np.stack([(rgb >> 11)*8, ((rgb >> 5)&63)*4, (rgb&31)*8], axis=2)
        color = np.where(wet[...,None], color, color*.38 + photo*.62)
    shallow = np.clip(1 + height/10, 0, 1) * wet
    color += shallow[...,None] * [36,82,52]
    dy, dx = np.gradient(height)
    color *= np.clip(1 + (dx+dy) / 20, .4, 1.4)[..., None]
    return Image.fromarray(np.clip(color, 0, 255).astype(np.uint8))


class Catalog:
    def __init__(self, target=TARGET):
        self.target = target
        self.sources = {}
        self.grids = {}
        self.tiles = []
        self.previews = []
        self.target.mkdir(exist_ok=True, parents=True)

    def record(self, key, sources, rejected):
        names = []
        for path in sources:
            record = json.loads(path.with_suffix(path.suffix+".source").read_text())
            self.sources[record["file"]] = record
            names.append(record["file"])
        self.grids[key] = dict(inputs=names, excludedNoDatum=rejected)

    def write(self, name, kind, group, grid, data, raised_lakes=False, *, extension=None):
        rows, cols = data["height"].shape
        file = self.target / (name+".tile")
        blob = pack(data, grid)
        file.write_bytes(blob)
        depth = "" if raised_lakes else ", NOAA CUDEM"
        if kind == "region" and (group == name or extension) and not data["measured"].any():
            depth = ", no validated NOAA CUDEM depths used"
        sidecar(file, "USGS 3DEP, USGS Annual NLCD 2024" + depth +
                (", USDA NAIP" if "aerial" in data else "") +
                f" and original waterline design. Grid {group} in theaters/florida/manifest.json", "US-public-data",
                extension["date"] if extension else DATE)
        record = dict(id=name, ring=kind, grid=group, west=grid["west"], north=grid["north"],
                      cols=cols, rows=rows, step_m=grid["step_m"], bytes=len(blob),
                      sha256=digest(blob), crc32=zlib.crc32(blob[HEADER.size:]), aerial="aerial" in data,
                      waterSamples=int((data["height"]<0).sum()), soundingSamples=int(data["measured"].sum()))
        edges = dict(west=np.s_[:, 0], east=np.s_[:, -1], north=np.s_[0, :], south=np.s_[-1, :])
        bands = ["height", "cover", "distance"] + (["aerial"] if "aerial" in data else [])
        record["edges"] = {side:digest(b"".join(data[band][pos].tobytes() for band in bands))
                           for side,pos in edges.items()}
        self.tiles.append(record)
        if kind != "region":
            stride = 4 if kind == "base" else 1
            preview = quicklook({k:v[::stride,::stride] for k,v in data.items()})
            preview.save(RAW/(name+"-terrain.png"))
        else:
            preview = quicklook(data)
        preview.thumbnail((256,256))
        self.previews.append(preview)
        print(name, rows, cols, f"{len(blob):,} bytes", flush=True)

    def finish(self):
        index = self.target/"manifest.json"
        info = "EPSG 3086, NAVD88. USGS 3DEP, Annual NLCD 2024, NOAA CUDEM, USDA NAIP. Fictional waterline and fallback depths in data/world/stream.json."
        index.write_text(json.dumps(dict(_source=info, version=ENC["format_version"], tiles=self.tiles,
                                         grids=self.grids, inputs=[self.sources[k] for k in sorted(self.sources)]),
                                    indent=2)+"\n")
        sidecar(index, "Original index and checksums from the public data sources named in this file", "original",
                max((row["date"] for row in STREAM["regions"]["extensions"]), default=DATE))
        sheet = Image.new("RGB", (5*256, ((len(self.previews)+4)//5)*256))
        for i, image in enumerate(self.previews):
            sheet.paste(image, (256*(i%5),256*(i//5)))
        sheet.save(RAW/"contact.png")
        print("Payload", sum(t["bytes"] for t in self.tiles), "bytes")


def state(catalog):
    grid = CONFIG["state"]
    land, sources = cover(grid)
    config = dict(dem_resolution=1, dem_factor=ENC["dem_factor"], depth_factor=ENC["base_depth_factor"])
    data, more, skipped = classify(grid, land, config)
    key = STREAM["base"]
    catalog.record(key, sources + more, skipped)
    catalog.write(key, "base", key, grid, trim(data, grid))


def inland_bed(cut, guarded, margin):
    """Round the fictional bed beneath inland openings. Preserve the source mask.

    The 40 m terrain interpolates from elevated dry banks to a sea-level
    surface. A very shallow first wet cell makes a cove appear too small.
    Vary the extra submerged depth with surrounding mapped water coverage.
    """
    wet = (guarded == 11).astype(np.float32)
    support = ndimage.gaussian_filter(wet, margin["sigma_cells"], truncate=margin["truncate"])
    rows, cols = cut["height"].shape
    guard = (len(support)-rows)//2
    if (guard < round(margin["truncate"]*margin["sigma_cells"]) or
            support.shape != (rows+2*guard, cols+2*guard)):
        raise ValueError("Missing the adjacent cells for an inland shore")
    fraction = support[guard:guard+rows, guard:guard+cols]
    t = np.clip((fraction-margin["fraction_min"])/(margin["fraction_max"]-margin["fraction_min"]), 0, 1)
    blend = t*t*(3-2*t)
    grade = cut["height"].astype(np.float32)/ENC["height_scale"]
    change = np.clip(margin["blend"]*(ENC["inland_depth_m"]+grade), 0, margin["bound_m"])
    bed = np.rint((grade-blend*change)*ENC["height_scale"]).astype("<i2")
    keep = (grade >= 0) | cut["measured"] | (cut["cover"] != 11)
    return np.where(keep, cut["height"], bed)


def regions(catalog):
    group = STREAM["regions"]
    edge, step = group["edge_m"], group["step_m"]
    cells = edge // step
    # Keep the original WCS windows fixed. Changing their size or origin
    # changes resampling, even on a previously reviewed shore.
    tiles = [tuple(k) for k in group["tiles"]]
    north = max(y for _, y in tiles) + 1
    additions, extensions = [], {}
    for row in group["extensions"]:
        extra = [tuple(k) for k in row["tiles"]]
        reuse = [tuple(k) for k in row["reuse"]]
        tiles.extend(reuse)
        extensions.update((k, row) for k in extra + reuse)
        additions.append((row["id"], min(x for x, _ in extra), max(y for _, y in extra)+1, extra))
    blocks = []
    for left in sorted({x//4*4 for x, _ in tiles}):
        block = sorted((x, y) for x, y in tiles if left <= x < left+4)
        blocks.append((f"regions-{left*edge}", left, north, block))

    shared = {}
    done = set()
    edges = {(-1, 0): np.s_[:, 0], (1, 0): np.s_[:, -1], (0, -1): np.s_[-1, :], (0, 1): np.s_[0, :]}
    for key, left, top, block in blocks + additions:
        width = max(x for x, _ in block)-left+1
        height = top-min(y for _, y in block)
        grid = footprint(group, left*edge, top*edge, max(width,height)*edge)
        land, sources = cover_grid(grid, key)
        # WCS requests are square. Process only the needed rectangle.
        grid.update(rows=height*cells+1, cols=width*cells+1)
        rows, cols = lattice(grid)[0]
        data, more, skipped = classify(grid, land[:rows,:cols], group)
        catalog.record(key, sources + more, skipped)
        for x, y in block:
            if (x, y) in done:
                raise ValueError(f"Duplicate streaming region {x}, {y}")
            done.add((x, y))
            i, j = (x-left)*cells, (top-y-1)*cells
            cut = trim(data, grid, i, j, cells+1, cells+1)
            extension = extensions.get((x, y))
            if extension and "margin" in extension:
                span = cells + 1 + 2*grid["guard"]
                cut["height"] = inland_bed(cut, data["cover"][j:j+span, i:i+span], extension["margin"])
            # The first surveyed neighbor owns every shared sample. Copy
            # all encoded channels, including the signed shore distance.
            for band, layer in cut.items():
                for xy, index in edges.items():
                    inherited = shared.get((x, y, xy, band))
                    if inherited is not None:
                        layer[index] = inherited
                for (dx, dy), index in edges.items():
                    shared[x+dx, y+dy, (-dx, -dy), band] = layer[index].copy()
            tile = footprint(group, x*edge, (y+1)*edge)
            catalog.write(f"region-{x}-{y}", "region", key, tile, cut, extension=extension)
        del data, cut, layer


def coastal_regions(catalog):
    """The outlying Free Flight starts share the corridor's region format."""
    group = STREAM["regions"]
    edge = group["edge_m"]
    right, bottom = {}, {}
    # North and west own the shared edge, including its distance field.
    for tile in sorted(group["coasts"]["tiles"], key=lambda t: (-t["north"], t["west"])):
        key, x, y = tile["id"], tile["west"], tile["north"]
        grid = footprint(group, x, y)
        land, sources = cover_grid(grid, key)
        data, more, skipped = classify(grid, land, group, verify_sand=True)
        catalog.record(key, sources + more, skipped)
        cut = trim(data, grid)
        for field, layer in cut.items():
            if (x, y, field) in right:
                layer[:, 0] = right[x, y, field]
            if (x, y, field) in bottom:
                layer[0, :] = bottom[x, y, field]
            right[x+edge, y, field] = layer[:, -1].copy()
            bottom[x, y-edge, field] = layer[-1, :].copy()
        catalog.write(key, "region", key, grid, cut)


def theater(catalog, surveys=None):
    group = STREAM["theater"]
    right, top = {}, {}
    for tile in group["tiles"]:
        key = tile["id"]
        if surveys is not None and key not in surveys:
            continue
        raised_lakes = tile.get("raised_lakes", False)
        grid = footprint(group, tile["west"], tile["north"])
        land, sources = cover_grid(grid, key)
        photo, imagery = aerial(tile, grid)
        survey = None if surveys is None else surveys[key]
        data, more, skipped = classify(grid, land, group, photo, survey, raised_lakes)
        catalog.record(key, sources + more + imagery, skipped)
        # Grids are cut from the southwest, west and south neighbors first.
        # Use a single set of samples for every edge, including RGB565.
        cut = trim(data, grid)
        x, y, edge = tile["west"], tile["north"], group["edge_m"]
        for field, channel in cut.items():
            if (x, y, field) in right:
                channel[:,0] = right[x, y, field]
            if (x, y, field) in top:
                channel[-1,:] = top[x, y, field]
            right[x+edge, y, field] = channel[:,-1].copy()
            top[x, y+edge, field] = channel[0,:].copy()
        if key == "lake-eola":
            urban_relief(grid, cut, ROOT / "data/world/orlando.relief")
        catalog.write(key, "theater", key, grid, cut, raised_lakes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--chart", action="store_true", help="also rebuild the HUD navigation chart")
    args = parser.parse_args()
    catalog = Catalog()
    state(catalog)
    regions(catalog)
    theater(catalog)
    coastal_regions(catalog)
    catalog.finish()
    if args.chart:
        import runpy
        runpy.run_path(str(Path(__file__).with_name("chart.py")), run_name="__main__")


if __name__ == "__main__":
    main()
