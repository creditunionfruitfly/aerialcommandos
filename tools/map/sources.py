"""Read public terrain, land cover and imagery. Keep raw data outside Git."""
from pathlib import Path
import hashlib
import json
import os
import xml.etree.ElementTree as XML
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import rasterio
from rasterio.enums import Resampling
from rasterio.transform import from_origin
from rasterio.warp import reproject
import pyproj
import requests
from requests.adapters import HTTPAdapter
from urllib3.util.retry import Retry
import tifffile


ROOT = Path(__file__).resolve().parents[2]
RAW = ROOT / "art/map/raw"
CONFIG = json.loads((ROOT / "data/world/map.json").read_text())
PROJECT = pyproj.Transformer.from_crs(CONFIG["crs"], 4269, always_xy=True)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read(url, name, through=None):
    """Consume a local download if present, otherwise cache a public GET and its address."""
    path = RAW / name
    path.parent.mkdir(exist_ok=True, parents=True)
    meta = path.with_suffix(path.suffix + ".source")
    if path.is_file() and meta.is_file():
        record = json.loads(meta.read_text())
        if record["url"] == url and record.get("prefix_bytes") == through:
            if digest(path.read_bytes()) == record["sha256"]:
                return path
    if os.environ.get("CAPY_MAP_CACHE_ONLY") == "1":
        raise FileNotFoundError(f"Missing or stale cached map input {name} and its .source record. "
                                "See docs/references/tampa-bay.md for the local rebuild.")
    headers = {"Range": f"bytes=0-{through-1}"} if through else {}
    with requests.Session() as session:
        session.mount("https://", HTTPAdapter(max_retries=Retry(total=3, backoff_factor=1,
                                                               status_forcelist=[429,500,502,503,504])))
        with session.get(url, headers=headers, stream=True, timeout=(20, 125)) as response:
            response.raise_for_status()
            if through and response.status_code != 206:
                raise RuntimeError(f"Server did not deliver the requested COG range for {name}")
            body = response.content
            if through and len(body) != through:
                raise ValueError(f"Truncated COG range for {name}")
            if name.endswith(".tif") and body[:2] not in (b"II", b"MM"):
                raise ValueError(f"Expected GeoTIFF for {name}. Received {body[:160]!r}")
            path.write_bytes(body)
            meta.write_text(json.dumps(dict(file=name, url=url, prefix_bytes=through, sha256=digest(body)),
                                       indent=2) + "\n")
            print(f"Received {name} ({len(body):,} bytes)", flush=True)
    return path


def lattice(grid):
    """Target pixel centers coincide with shared mesh vertices."""
    spacing = grid["step_m"]
    guard = grid.get("guard", 0)
    return ((grid["rows"] + 2*guard, grid["cols"] + 2*guard),
            from_origin(grid["west"] - (guard+.5)*spacing,
                        grid["north"] + (guard+.5)*spacing, spacing, spacing))


def warp(path, grid, output=None, *, interpolation=Resampling.bilinear, fill=-9999, band=1):
    shape, transform = lattice(grid)
    if output is None:
        output = np.full(shape, fill, dtype=np.float32)
    with rasterio.open(path) as source:
        reproject(source=rasterio.band(source, band), destination=output,
                  dst_transform=transform, dst_crs=f"EPSG:{CONFIG['crs']}", dst_nodata=fill,
                  resampling=interpolation, init_dest_nodata=False)
    return output


def cover(grid, *, extent=None, pixels=None, name="state"):
    """Re-warp the WCS return. Its advertised extent can differ from the request."""
    source = CONFIG["cover"]
    query = "service=WCS&version=1.0.0&request=GetCoverage"
    query += f"&coverage={source['layer']}&crs=EPSG:{CONFIG['crs']}"
    envelope = ",".join(map(str, extent or source["envelope"]))
    px = pixels or source["pixels"]
    query += f"&bbox={envelope}&width={px}&height={px}&format=GeoTIFF"
    path = read(source["url"] + "?" + query, f"nlcd/{name}.tif")
    shape, _ = lattice(grid)
    land = warp(path, grid, np.full(shape, 255, np.uint8), interpolation=Resampling.nearest, fill=255)
    known = sum(source["classes"].values(), [])
    if not np.isin(land, known).all() or not np.isin(land, [21, 22, 23, 24]).any():
        raise ValueError("Unexpected Annual NLCD class values")
    return land, [path]


def download_overview(url, folder, factor, datum=None):
    """Choose one overview and fetch only the required leading COG byte range.

    The first 64 KiB contain TIFF directories, locations and GeoKeys. No samples
    are synthesized by this step. A clean derivative is written solely to allow
    GDAL to warp these pixels without fetching a finer, unused MIP level.
    """
    name = url.rsplit("/", 1)[-1]
    prefix = f"{folder}/{factor}x/{name}"
    target = RAW / (prefix + ".grid.tif")
    if factor == 1:
        path = read(url, prefix)
        if datum:
            with tifffile.TiffFile(path) as file:
                if datum not in file.pages[0].description:
                    raise ValueError(f"Expected {datum} in {name} TIFF description")
        return path, path
    header = read(url, f"{folder}/headers/{name}", 65536)
    with tifffile.TiffFile(header) as file:
        if datum and datum not in file.pages[0].description:
            raise ValueError(f"Expected {datum} in {name} TIFF description")
        level = int(np.log2(factor))
        page = file.pages[level]
        limit = max(o+n for o, n in zip(page.dataoffsets, page.databytecounts))
        if limit > min(file.pages[0].dataoffsets):
            raise ValueError(f"{name} is not laid out as a COG")
    path = read(url, prefix, limit)
    if not target.exists() or target.stat().st_mtime < path.stat().st_mtime:
        with tifffile.TiffFile(path) as source:
            data = source.pages[level].asarray(maxworkers=1)
        with rasterio.open(header) as hdr:
            scale = rasterio.Affine.scale(hdr.width / data.shape[1], hdr.height / data.shape[0])
            with rasterio.open(target, "w", driver="GTiff", width=data.shape[1], height=data.shape[0],
                               count=1, dtype=data.dtype, crs=hdr.crs, transform=hdr.transform * scale,
                               nodata=hdr.nodata, compress="deflate") as out:
                out.write(data, 1)
    return target, path


def dem_tile(task):
    north, west, resolution, factor = task
    address = f"n{north:02d}w{west:03d}"
    root = f"{CONFIG['elevation']['root']}/{resolution}/TIFF/current/{address}/USGS_{resolution}_{address}"
    folder = f"3dep/{resolution}"
    meta = read(root + ".xml", f"{folder}/USGS_{resolution}_{address}.xml")
    datum = XML.parse(meta).findtext(".//altdatum")
    if datum != CONFIG["elevation"]["datum"]:
        raise ValueError(f"Wrong elevation reference for {address}, got {datum}")
    grid, path = download_overview(root + ".tif", folder, factor)
    return grid, [path, meta]


def coordinates(grid, water_mask):
    _, transform = lattice(grid)
    # Process thin rows to keep artist laptop memory bounded.
    addresses = set()
    for first in range(0, water_mask.shape[0], 128):
        rows, cols = np.where(~water_mask[first:first+128])
        if not rows.size:
            continue
        easting, northing = transform * (cols+.5, first+rows+.5)
        lon, lat = PROJECT.transform(easting, northing)
        stamps = np.ceil(lat).astype(int) * 1000 + np.ceil(-lon).astype(int)
        addresses.update(divmod(int(key), 1000) for key in np.unique(stamps))
    return sorted(addresses)


def elevations(grid, land, resolution=1, factor=4):
    water = np.isin(land, CONFIG["cover"]["classes"]["water"])
    jobs = [(n, w, resolution, factor) for n, w in coordinates(grid, water)]
    print(f"Collecting {len(jobs)} 3DEP tiles", flush=True)
    values = np.full(land.shape, -9999, np.float32)
    inputs = []
    workers = 1 if os.environ.get("CAPY_MAP_CACHE_ONLY") == "1" else 4
    with ThreadPoolExecutor(max_workers=workers) as executor:
        for path, sources in executor.map(dem_tile, jobs):
            warp(path, grid, values)
            inputs.extend(sources)
    return values, inputs


if __name__ == "__main__":
    state = CONFIG["state"]
    land, sources = cover(state)
    height, elevation_sources = elevations(state, land)
    np.savez(RAW/"state.npz", land=land, height=height)
    print("land heights",np.percentile(height[height>-9999], [0, 5, 50, 95, 100]))
