"""Export the game's static district batches into a local, textured Blender review."""
import argparse
from io import BytesIO
import json
from pathlib import Path
import struct
import subprocess
import tempfile
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
RAW = ROOT / "art/map/raw"
GLOW = "KHR_materials_emissive_strength"


def pack(stream, output):
    # glTF 2.0 binary layout and PBR factors, linked from docs/references/approaches.md.
    blob = bytearray()
    data = dict(asset=dict(version="2.0"), scene=0, scenes=[dict(nodes=[])])
    triangles = 0

    def unpack(types):
        fmt = struct.Struct("<" + types)
        return fmt.unpack(stream.read(fmt.size))

    def count():
        return unpack("I")[0]

    def label():
        return stream.read(count()).decode("utf8")

    def add(table, **row):
        items = data.setdefault(table, [])
        items.append(row)
        return len(items) - 1

    def view(payload, **options):
        offset = len(blob)
        blob.extend(payload)
        blob.extend(bytes(-len(blob) % 4))
        return add("bufferViews", buffer=0, byteOffset=offset, byteLength=len(payload), **options)

    while title := label():
        delta = unpack("3f")
        textures = []
        for _ in range(count()):
            name = label()
            width, height = unpack("II")
            image = Image.frombytes("RGBA", (width, height), stream.read(width * height * 4))
            png = BytesIO()
            image.save(png, "PNG")
            index = add("images", name=name, mimeType="image/png", bufferView=view(png.getvalue()))
            textures.append(add("textures", source=index))

        primitives = []
        for _ in range(count()):
            name = label()
            base, emit = unpack("4f"), unpack("3f")
            metal, rough, scale, cutoff = unpack("4f")
            albedo, normal, orm, blend, double = unpack("iiiII")
            pbr = dict(baseColorFactor=base, metallicFactor=metal, roughnessFactor=rough)
            finish = dict(name=name, doubleSided=bool(double), pbrMetallicRoughness=pbr)
            if albedo >= 0:
                pbr["baseColorTexture"] = dict(index=textures[albedo])
            if normal >= 0:
                finish["normalTexture"] = dict(index=textures[normal], scale=scale)
            if orm >= 0:
                pbr["metallicRoughnessTexture"] = finish["occlusionTexture"] = dict(index=textures[orm])
            if blend:
                finish["alphaMode"] = "BLEND"
            elif cutoff > 0:
                finish.update(alphaMode="MASK", alphaCutoff=cutoff)
            strength = max(1, *emit)
            finish["emissiveFactor"] = [c / strength for c in emit]
            if strength > 1:
                data["extensionsUsed"] = [GLOW]
                finish["extensions"] = {GLOW: dict(emissiveStrength=strength)}

            low, high = unpack("3f"), unpack("3f")
            vertices = count()
            block = view(stream.read(vertices * 64), byteStride=64, target=34962)
            attributes = {}
            # engine/render/scene.hpp packs one 64-byte vertex in this order.
            for key, offset, kind in (("POSITION", 0, "VEC3"), ("NORMAL", 12, "VEC3"),
                                      ("TEXCOORD_0", 24, "VEC2"), ("TANGENT", 32, "VEC4"),
                                      ("COLOR_0", 48, "VEC4")):
                bounds = dict(min=low, max=high) if key == "POSITION" else {}
                attributes[key] = add("accessors", bufferView=block, byteOffset=offset, type=kind,
                                      componentType=5126, count=vertices, **bounds)
            n = count()
            triangles += n // 3
            indices = add("accessors", bufferView=view(stream.read(n * 4), target=34963),
                          type="SCALAR", componentType=5125, count=n)
            primitives.append(dict(attributes=attributes, indices=indices, material=add("materials", **finish)))

        mesh = add("meshes", name=title, primitives=primitives)
        data["scenes"][0]["nodes"].append(add("nodes", name=title, translation=delta, mesh=mesh))

    data["buffers"] = [dict(byteLength=len(blob))]
    header = json.dumps(data, separators=(",", ":"), allow_nan=False).encode()
    header += b" " * (-len(header) % 4)
    with output.open("wb") as file:
        file.write(struct.pack("<4sIII4s", b"glTF", 2, 28 + len(header) + len(blob), len(header), b"JSON"))
        file.write(header)
        file.write(struct.pack("<I4s", len(blob), b"BIN\0"))
        file.write(blob)
    print(output, f"{triangles:,} triangles in {len(data['nodes'])} static groups")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("district", choices=["fort", "skyway", "tampa", "eola"])
    parser.add_argument("--tool", type=Path, default=RAW / "review-build/world-review")
    parser.add_argument("--levels", action="store_true", help="Check all levels on the CPU stage without exporting")
    args = parser.parse_args()
    if args.levels:
        subprocess.run([args.tool, args.district, "--levels", ROOT / "theaters/florida"], check=True)
        raise SystemExit
    RAW.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=RAW) as folder:
        handoff = Path(folder) / "batches"
        subprocess.run([args.tool, args.district, handoff, ROOT / "theaters/florida"], check=True)
        with handoff.open("rb") as source:
            pack(source, RAW / (args.district + ".glb"))
