"""Photograph the foreground leaves or the moving hangar doors through the camera.

Run inside Blender on the isolated set. No object, material or setting on disk
is modified. The white-on-black silhouettes contain no delivery imagery.
"""
from pathlib import Path
import argparse
import json
import sys

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent)]
import bpy
from finish import flat
from manifest import LENSES,ROOT,STORE,lens_span,require
import produce
import review


def main(camera):
    profile=LENSES[camera]["matte"]
    width=json.loads((ROOT/"data/art/screening.json").read_text())["frame"][0]
    scene=produce.settings(width*profile["supersample"],1,"cpu")
    scene.render.use_compositing=False
    scene.cycles.use_denoising=False
    scene.cycles.max_bounces=0
    scene.world=None
    white=flat("Moving foreground",(1,1,1))
    foreground=[]
    for obj in list(scene.objects):
        if obj.type=="CAMERA":
            obj.data.dof.use_dof=False
        elif obj.type=="MESH" and obj.name.startswith(profile["prefix"]):
            foreground.append(obj)
            for slot in obj.material_slots:
                slot.material=white
        else:
            bpy.data.objects.remove(obj,do_unlink=True)
    require(foreground,"No foreground matching "+profile["prefix"])
    scene.view_settings.view_transform="Raw"
    scene.view_settings.look="None"
    scene.view_settings.exposure=0
    folder=STORE/"masks"/camera
    folder.mkdir(parents=True,exist_ok=True)
    for f in lens_span(camera):
        scene.frame_set(f)
        require(scene.camera.name==camera,"Mask changed camera")
        review.render(folder/f"{f:05d}.png")


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--cut",choices=[k for k,v in LENSES.items() if "matte" in v],default="F05_Grove")
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else [])
    main(args.cut)
