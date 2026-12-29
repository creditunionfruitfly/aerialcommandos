"""Save a single marked unit of the complete, packed opening for lighter batches."""
from pathlib import Path
import argparse
import json
import sys

import bpy

ROOT=Path(__file__).resolve().parents[3]
CUT=json.loads((ROOT/"data/art/opening-tracks.json").read_text())


def isolate(scene,name):
    unit=CUT["sets"][name]
    first,last=unit["first"],unit["last"]
    marks=list(scene.timeline_markers)
    start=next(m.camera for m in marks if m.frame==first)
    group=next(c for c in scene.collection.children if start.name in c.objects)
    keep=set(group.all_objects)
    for m in marks:
        if not first<=m.frame<=last:
            scene.timeline_markers.remove(m)
    scene.camera=start
    for c in list(scene.collection.children):
        if c!=group:
            scene.collection.children.unlink(c)
    bpy.data.batch_remove(ids=[ob for ob in bpy.data.objects if ob not in keep])
    bpy.data.orphans_purge(do_recursive=True)
    scene.frame_set(first)
    if scene.camera!=start or set(scene.objects)!=keep:
        raise ValueError("Unexpected stage membership for "+name)


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--set",required=True,choices=list(CUT["sets"]))
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    if Path(bpy.data.filepath).resolve()!=ROOT/"film/bath-times-over.blend":
        raise ValueError("Open film/bath-times-over.blend before isolating a set")
    isolate(bpy.context.scene,args.set)
    path=ROOT/"out/art/isolated"/("opening-"+args.set+".blend")
    path.parent.mkdir(parents=True,exist_ok=True)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True,check_existing=False)
