"""Reproduce only Tampa Bay, without fetching or changing the approved index."""
import json
import os
from pathlib import Path
import tempfile

from sources import ROOT, RAW
import harbor
import tiles


def rebuild():
    os.environ["CAPY_MAP_CACHE_ONLY"] = "1"
    target = ROOT / "theaters/florida"
    manifest = json.loads((target / "manifest.json").read_text())
    names = [tile["id"] for tile in tiles.STREAM["theater"]["tiles"] if tile["theater"] == "tampa-bay"]
    expected = [tile for tile in manifest["tiles"] if tile["id"] in names]
    if [row["id"] for row in expected] != names or any(Path(name).name != name for name in names):
        raise ValueError("Check Tampa Bay tile identities and order before rebuilding")
    surveys = {key: manifest["grids"][key] for key in names}
    inputs = {entry["file"]: entry for entry in manifest["inputs"]}

    # Regenerate the entire group together. Northern and eastern tiles
    # inherit common samples, including tint and coast distance.
    RAW.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=RAW) as temp:
        stage = Path(temp)
        city = stage / "tampa.tint"
        city.write_bytes(harbor.bake())
        catalog = tiles.Catalog(stage)
        tiles.theater(catalog, surveys)
        if catalog.grids != surveys or any(inputs.get(key) != source for key, source in catalog.sources.items()):
            raise ValueError("Cached inputs differ from the approved surveys. No tiles replaced.")
        if catalog.tiles != expected:
            raise ValueError("Baked samples or compression differ from the map index. No tiles replaced.")

        # A failed source check must leave every playable file untouched.
        outputs = [(stage / (key + ".tile"), target / (key + ".tile")) for key in names]
        outputs.append((city, ROOT / "data/world/tampa.tint"))
        for source, output in outputs:
            if not output.is_file() or source.read_bytes() != output.read_bytes():
                source.replace(output)
                print("Restored", output.relative_to(ROOT))
    print("Tampa Bay reproduced from cached public inputs. Index and other tiles unchanged.")


if __name__ == "__main__":
    try:
        rebuild()
    except FileNotFoundError as error:
        raise SystemExit(str(error)) from error
