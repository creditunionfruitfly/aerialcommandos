"""Re-import the shipped stage and replay baked marks without loading production scenes."""
from pathlib import Path
import argparse
import json
import math
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))

import bpy
from mathutils import Matrix,Vector as V
import mesh,review

ROOT=mesh.ROOT
FILM=json.loads((ROOT/"data/art/opening-tracks.json").read_text())
SETS=json.loads((ROOT/"data/art/previs.json").read_text())


def local(p):
    x,y,z=p
    return V((x,-z,y))


def interpolate(keys,f):
    for a,b in zip(keys,keys[1:]):
        if a[0]<=f<=b[0]:
            k=(f-a[0])/(b[0]-a[0])
            return [u+(v-u)*k for u,v in zip(a[1:],b[1:])]
    raise ValueError("No pose at frame "+str(f))


def main(args):
    mesh.reset()
    scene=review.settings(args.width,round(args.width*9/16),args.samples)
    candidates={entry["model"] for group in ("cameras","movers") for entry in SETS[group]}
    models={}
    for path in sorted(candidates):
        result=bpy.ops.import_scene.gltf(filepath=str(ROOT/"models"/path),merge_vertices=False)
        if "FINISHED" not in result:
            raise RuntimeError("Blender did not import "+path)
        ob=bpy.data.objects[path[5:-4]]
        assert ob.type=="MESH" and ob.parent is None
        models[path]=ob
    camera=review.camera((1,2,3),(0,0,0),50)
    camera.data.sensor_width=FILM["sensorMm"]
    sky=review.world("efefef",1)
    broad=sky.node_tree.nodes["Background"]
    review.area("Test sun",(6,3,13),2.217,"ffffff",.056,sun=True)
    face=review.area("Test fill",(0,0,1),18,"ffffff",.347)
    out=mesh.TEMP/"staged"
    out.mkdir(exist_ok=True)
    for f in args.frames:
        places={}
        for m in SETS["movers"]:
            if m["first"]<=f<=m["last"]:
                *xyz,yaw=interpolate(m["keys"],f)
                places[m["model"]]=Matrix.Translation(local(xyz))@Matrix.Rotation(math.radians(yaw),4,"Z")
        cut=next(c for c in SETS["cameras"] if c["first"]<=f<=c["last"])
        places[cut["model"]]=Matrix.Identity(4)
        for name,ob in models.items():
            ob.hide_render=name not in places
            ob.matrix_world=places.get(name,Matrix.Identity(4))
        shot=next(s for s in FILM["shots"] if s["name"]==cut["name"])
        values=interpolate(shot["keys"],f)
        eye,target,up=local(values[:3]),local(values[3:6]),local(values[6:9])
        back=(eye-target).normalized()
        right=up.cross(back).normalized()
        matrix=Matrix((right,back.cross(right),back)).transposed().to_4x4()
        matrix.translation=eye
        camera.matrix_world=matrix
        camera.data.lens=shot["lensMm"]
        face.matrix_world=matrix@Matrix.Translation((-.153,.214,.1))
        face.data.energy=max(.14,min(values[-1]**2*7.691,671))
        broad.inputs["Color"].default_value=(*cut["background"],1)
        print(f,cut["name"],sorted(places),flush=True)
        review.render(out/f"{f:04d}.png")


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--samples",type=int,default=3)
    parser.add_argument("--width",type=int,default=384)
    parser.add_argument("--frames",nargs="+",type=int,default=[248,353,641,834,968,1141,1273,1558,1891,1921,2089])
    main(parser.parse_args(sys.argv[sys.argv.index("--")+1:]))
