"""Expose the moving aisle from the original scene-linear Cycles passes.

The vector field comes from the same EXR as the moving surface. Its shutter
is applied before the production glow and view transform. Never sample
another shot, alter the scene file, or overwrite the camera negatives.
"""
import argparse
import json
from pathlib import Path
import shutil
import sys

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent)]

import bpy
from manifest import PLAN,STORE,LENSES,plate,digest,require,png,exposure_for,negative_print
import post
import produce
import review


def expose(name,replace):
    shutter=LENSES[name]["motion"]
    first,last=PLAN["markers"][name][:2]
    width=PLAN["delivery"][0]
    output=STORE/"shutter"/name
    output.mkdir(parents=True,exist_ok=True)
    scene=produce.settings(width,1,"cpu")
    scene.cycles.use_denoising=False
    scene.cycles.max_bounces=0
    scene.render.compositor_device="CPU"
    scene.world=None
    for ob in list(scene.objects):
        if ob.type!="CAMERA":
            bpy.data.objects.remove(ob,do_unlink=True)
    post.prepare(scene,output)
    tree=scene.compositing_node_group
    source=tree.nodes.new("CompositorNodeImage")
    glow=next(n for n in tree.nodes if n.type=="GLARE")
    blur=tree.nodes.new("CompositorNodeVecBlur")
    blur.inputs["Samples"].default_value=shutter["samples"]
    blur.inputs["Shutter"].default_value=shutter["shutter"]
    blur.inputs["Depth"].default_value=1.0
    add=tree.links.new
    for frame in range(first,last+1):
        if (STORE/"pause").is_file():
            print("Paused before frame",frame,flush=True)
            return
        master,print_file=plate(frame)
        dest=output/print_file.name
        report=dest.with_suffix(".json")
        receipt=dict(frame=frame,camera=name,source=digest(master),motion=exposure_for(name,frame))
        if report.exists() and dest.exists() and not replace:
            require(json.loads(report.read_text())==dict(**receipt,delivery=digest(dest)),
                    "Stale exposure at "+str(frame))
            continue
        pending=output/"exposing.png"
        if not receipt["motion"]["shutter"]:
            # The outgoing vector can point into a different Blender set.
            # Preserve the exact denoised, AgX-exposed still for this frame.
            shutil.copyfile(negative_print(frame),pending)
        else:
            scene.frame_set(frame)
            require(scene.camera.name==name,"Camera changed at "+str(frame))
            old=source.image
            source.image=bpy.data.images.load(str(master))
            if old:
                bpy.data.images.remove(old)
            else:
                add(source.outputs["Beauty"],blur.inputs["Image"])
                add(source.outputs["Motion"],blur.inputs["Speed"])
                add(blur.outputs[0],glow.inputs[0])
            require(source.outputs["Motion"].is_linked,"No motion pass")
            review.render(pending)
        png(pending)
        pending.replace(dest)
        receipt["delivery"]=digest(dest)
        temp=report.with_suffix(".tmp")
        temp.write_text(json.dumps(receipt)+"\n")
        temp.replace(report)
        print("Exposed",frame,name,flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--cut",choices=[k for k,v in LENSES.items() if "motion" in v],required=True)
    parser.add_argument("--replace",action="store_true")
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    expose(args.cut,args.replace)
