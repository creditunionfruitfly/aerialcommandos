"""Exercise the plate checks without opening Blender or a frame cache."""
from contextlib import ExitStack
import io
import json
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import zlib

sys.dont_write_bytecode=True
import gallery
import manifest
from manifest import attributes,exr,png,unpack


class Sample(bytes):
    def open(self,mode):
        assert mode=="rb"
        return io.BytesIO(self)

    def stat(self):
        return self

    @property
    def st_size(self):
        return len(self)


def chunk(tag,data=b""):
    return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))


def image(pixel=b"\0\0\0"):
    header=chunk(b"IHDR",struct.pack(">IIBBBBB",1,1,8,2,0,0,0))
    data=chunk(b"IDAT",zlib.compress(b"\0"+pixel))
    return Sample(b"\x89PNG\r\n\x1a\n"+header+data+chunk(b"IEND"))


def passes():
    """A scanline header and offset fixture. Payload decoding belongs to Blender."""
    def attr(key,kind,data):
        return key+b"\0"+kind+b"\0"+struct.pack("<I",len(data))+data
    layers=[(b"Beauty","ABGR",1),(b"Albedo","ABGR",1),(b"Normal","XYZ",2),(b"Motion","WXYZ",2)]
    header=struct.pack("<II",20000630,4098)
    for name,fields,precision in layers:
        header+=attr(b"name",b"string",name)
        header+=attr(b"type",b"string",b"scanlineimage")
        channels=b"".join(name+b"."+c.encode("ascii")+b"\0"+struct.pack("<I4xII",precision,1,1) for c in fields)
        header+=attr(b"channels",b"chlist",channels+b"\0")
        header+=attr(b"compression",b"compression",b"\x08" if precision==1 else b"\x03")
        for key in (b"dataWindow",b"displayWindow"):
            header+=attr(key,b"box2i",bytes(16))
        header+=attr(b"chunkCount",b"int",struct.pack("<I",1))+b"\0"
    header+=b"\0"
    offsets=b""
    payload=b""
    for i in range(len(layers)):
        offsets+=struct.pack("<Q",len(header)+8*len(layers)+len(payload))
        payload+=struct.pack("<III",i,0,1)+b"\0"
    return Sample(header+offsets+payload)


class PlateChecks(unittest.TestCase):
    def test_proof(self):
        data=image()
        png(data,[1,1])
        self.assertRaisesRegex(ValueError,"RGB8",png,data)
        self.assertRaisesRegex(ValueError,"checksum",png,Sample(data.replace(b"IDAT",b"FAIL")),[1,1])
        self.assertRaisesRegex(ValueError,"Truncated",png,Sample(data[:-1]),[1,1])
        self.assertRaisesRegex(ValueError,"trailing",png,Sample(data+b"\0"),[1,1])

    def test_camera_extract(self):
        plate=io.BytesIO()
        original=passes()
        exr(original,plate)
        plate.seek(8)
        self.assertEqual(attributes(plate)["name"],b"Beauty")
        self.assertFalse(attributes(plate))
        offset,=unpack(plate,"<Q")
        self.assertEqual(offset,plate.tell())
        self.assertEqual(plate.read(),original[-52:-39])
        self.assertRaisesRegex(ValueError,"Truncated",exr,Sample(original[:-1]),io.BytesIO())

    def test_approval(self):
        with ExitStack() as stack:
            store=Path(stack.enter_context(TemporaryDirectory()))
            grades=store/"finish"
            start=manifest.FINISH_FIRST
            for folder in (store/"master",store/"delivery",grades):
                folder.mkdir()
            for lib in (manifest,gallery):
                stack.enter_context(patch.multiple(lib,STORE=store,GRADES=grades,FINISH_LAST=start+1))
            stack.enter_context(patch.object(gallery,"png",lambda path:png(path,[1,1])))

            def stage(f):
                master,current=manifest.plate(f)
                master.write_bytes(passes())
                current.write_bytes(image())
                output=grades/current.name
                output.write_bytes(image(b"abc"))
                record=manifest.post_record(f,output)
                output.with_suffix(".json").write_text(json.dumps(record))
                return current,record

            leading,r=stage(start)
            self.assertRaises(FileNotFoundError,gallery.inspect,True)
            self.assertEqual(leading.read_bytes(),image())
            last,_=stage(start+1)
            self.assertRaisesRegex(ValueError,"differs",manifest.validate_post,
                                   start,r["source"],manifest.digest(leading))
            gallery.inspect(True)
            gallery.inspect(True)
            self.assertEqual((store/"before-gallery"/leading.name).read_bytes(),image())
            self.assertEqual(last.read_bytes(),image(b"abc"))
            manifest.validate_post(start,r["source"],manifest.digest(leading))
            self.assertRaisesRegex(ValueError,"differs",manifest.validate_post,
                                   start,"new master",manifest.digest(leading))

    def test_optics_and_mask(self):
        with ExitStack() as stack:
            store=Path(stack.enter_context(TemporaryDirectory()))
            grades=store/"finish"
            camera="F05_Grove"
            masks=store/"masks"/camera
            for folder in (store/"master",store/"delivery",grades,masks):
                folder.mkdir(parents=True)
            for lib in (manifest,gallery):
                stack.enter_context(patch.multiple(lib,STORE=store,GRADES=grades))
            stack.enter_context(patch.object(gallery,"png",lambda path:png(path,[1,1])))
            start=manifest.lens_span(camera).start
            zone={"matte":{},"zones":[{"light":[start,start,start+1,start+1]}]}
            stack.enter_context(patch.dict(manifest.LENSES,{camera:zone}))
            for f in range(start-1,start+3):
                master,print_file=manifest.plate(f)
                master.write_bytes(passes())
                print_file.write_bytes(image())
            for f in manifest.lens_span(camera):
                path=grades/manifest.plate(f)[1].name
                (masks/path.name).write_bytes(image())
                path.write_bytes(image(b"xyz"))
                path.with_suffix(".json").write_text(json.dumps(manifest.post_record(f,path)))
            adjacent=manifest.plate(start-1)[1]
            adjacent.write_bytes(image(b"new"))
            self.assertRaisesRegex(ValueError,"prints changed",gallery.inspect,True,camera)
            adjacent.write_bytes(image())
            last=manifest.plate(start+1)[1]
            mask=masks/last.name
            mask.write_bytes(image(b"new"))
            self.assertRaisesRegex(ValueError,"mask changed",gallery.inspect,True,camera)
            self.assertEqual(manifest.plate(start)[1].read_bytes(),image())
            mask.write_bytes(image())
            gallery.inspect(True,camera)
            gallery.inspect(True,camera)
            self.assertEqual(last.read_bytes(),image(b"xyz"))
            self.assertEqual((store/"before-lens"/last.name).read_bytes(),image())
            self.assertEqual(adjacent.read_bytes(),image())

    def test_replacement_unit(self):
        with TemporaryDirectory() as folder:
            original=Path(folder)
            patch_dir=original/"retakes"
            patch_dir.mkdir()
            name="opening-spring.blend"
            (original/name).write_bytes(b"first")
            path=patch_dir/name
            path.write_bytes(b"second")
            sets={"spring":{"first":1,"last":4}}
            take=dict(unit=name,unitSha256=manifest.digest(path))
            records={1:{},2:take,3:take,4:{}}
            units=manifest.render_units(records,sets,original,[patch_dir])
            self.assertEqual([(u["first"],u["last"]) for u in units],[(1,1),(2,3),(4,4)])
            self.assertEqual(units[0]["sha256"],manifest.digest(original/name))
            self.assertEqual(units[1]["sha256"],take["unitSha256"])
            self.assertEqual(units[2]["sha256"],units[0]["sha256"])
            self.assertRaisesRegex(ValueError,"Unknown isolated",manifest.render_units,records,sets,original,[])
            path.write_bytes(b"changed")
            self.assertRaisesRegex(ValueError,"Unknown isolated",manifest.render_units,
                                   records,sets,original,[patch_dir])
            take.pop("unitSha256")
            self.assertRaisesRegex(ValueError,"Incomplete scene",manifest.render_units,
                                   records,sets,original,[patch_dir])

    def test_scene_motion(self):
        with ExitStack() as stack:
            store=Path(stack.enter_context(TemporaryDirectory()))
            camera="F07_Barracks"
            f=manifest.PLAN["markers"][camera][0]
            grades=store/"finish"
            shutter=store/"shutter"/camera
            for folder in (store/"master",shutter,grades):
                folder.mkdir(parents=True)
            stack.enter_context(patch.multiple(manifest,STORE=store,GRADES=grades))
            master,original=manifest.plate(f)
            master.write_bytes(passes())
            path=shutter/original.name
            path.write_bytes(image(b"vec"))
            (shutter/manifest.plate(f+1)[1].name).write_bytes(image(b"two"))
            final=grades/original.name
            final.write_bytes(image(b"end"))
            grade=manifest.post_record(f,final)
            self.assertEqual(grade["prints"][:2],[manifest.digest(path)]*2)
            final.with_suffix(".json").write_text(json.dumps(grade))
            receipt=dict(frame=f,camera=camera,source=grade["source"],
                         motion=grade["grade"]["motion"],delivery=manifest.digest(path))
            path.with_suffix(".json").write_text(json.dumps(receipt))
            self.assertEqual(manifest.read_post(f),grade)
            receipt["motion"]={}
            path.with_suffix(".json").write_text(json.dumps(receipt))
            self.assertRaisesRegex(ValueError,"shutter",manifest.read_post,f)

    def test_no_vectors_across_cut(self):
        camera="F07_Barracks"
        end=manifest.PLAN["markers"][camera][1]
        self.assertGreater(manifest.exposure_for(camera,end-1)["shutter"],0)
        self.assertEqual(manifest.exposure_for(camera,end)["shutter"],0)
        with ExitStack() as stack:
            store=Path(stack.enter_context(TemporaryDirectory()))
            grades=store/"finish"
            shutter=store/"shutter"/camera
            for folder in (store/"master",store/"delivery",shutter,grades):
                folder.mkdir(parents=True)
            stack.enter_context(patch.multiple(manifest,STORE=store,GRADES=grades))
            master,original=manifest.plate(end)
            master.write_bytes(passes())
            original.write_bytes(image(b"raw"))
            path=shutter/original.name
            path.write_bytes(original.read_bytes())
            (shutter/manifest.plate(end-1)[1].name).write_bytes(image(b"vec"))
            final=grades/original.name
            final.write_bytes(image(b"end"))
            grade=manifest.post_record(end,final)
            self.assertEqual(grade["prints"][1:],[manifest.digest(path)]*2)
            final.with_suffix(".json").write_text(json.dumps(grade))
            receipt=dict(frame=end,camera=camera,source=grade["source"],
                         motion=manifest.exposure_for(camera,end),delivery=manifest.digest(path))
            path.with_suffix(".json").write_text(json.dumps(receipt))
            self.assertEqual(manifest.read_post(end),grade)
            backup=store/"before-lens"/original.name
            backup.parent.mkdir()
            original.replace(backup)
            original.write_bytes(final.read_bytes())
            self.assertEqual(manifest.read_post(end),grade)
            backup.write_bytes(image(b"bad"))
            self.assertRaisesRegex(ValueError,"original print",manifest.read_post,end)

    def test_passes(self):
        data=passes()
        dimensions,layers=exr(data)
        self.assertEqual(dimensions,[1,1])
        self.assertEqual(layers["Motion"],dict(channels="WXYZ",precision="float",codec="ZIP"))
        self.assertRaisesRegex(ValueError,"Channel mismatch",exr,Sample(data.replace(b"Motion.W",b"Motion.Z")))
        self.assertRaisesRegex(ValueError,"Truncated",exr,Sample(data[:-1]))
        self.assertRaisesRegex(ValueError,"scanline",exr,Sample(data[:-5]+bytes(5)))


if __name__=="__main__":
    unittest.main()
