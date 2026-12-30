"""Restartable frame batches. Each image is published only after its matching EXR."""
from time import perf_counter
from pathlib import Path
import hashlib
import json
import os
import shutil

import bpy

from stage import ROOT,FILM
import review
import post


STORAGE=ROOT/"film/frames"


def current_shot(f):
    return next(name for name,(a,b,*_) in FILM['markers'].items() if a<=f<=b)


def output(scene,args):
    first,last=args.span
    if first<1 or last>FILM["end"] or last<first or args.step<1:
        raise ValueError("Invalid frame interval")
    proof=args.proof
    if not proof:
        if args.width not in (FILM['delivery'][0],FILM['master'][0]):
            raise ValueError("Use a delivery or master plate width for production")
        if args.device=="eevee":
            raise ValueError("The production film uses Cycles")
    completed=STORAGE/("proof" if proof else "delivery")
    master=STORAGE/"master"
    staging=STORAGE/"working"/str(os.getpid())
    for directory in (completed,master,staging):
        directory.mkdir(parents=True,exist_ok=True)
    post.prepare(scene,staging,not proof)
    unit={}
    if args.load and not proof:
        path=Path(bpy.data.filepath)
        with path.open('rb') as data:
            unit=dict(unit=path.name,unitSha256=hashlib.file_digest(data,'sha256').hexdigest())
    for f in range(first,last+1,args.step):
        if (STORAGE/"pause").is_file() or (proof and (STORAGE/"pause-proof").is_file()):
            print("Paused before frame",f,flush=True)
            return
        filename=f"{f:05d}"
        picture=completed/(filename+".png")
        linear=master/(filename+".exr")
        if picture.exists() and (proof or linear.exists()) and not args.replace:
            continue
        if shutil.disk_usage(STORAGE).free<8*1024**3:
            raise OSError("Less than 8 GiB free disk. Stopped before frame "+str(f))
        scene.frame_set(f)
        camera=scene.camera.name
        if camera!=current_shot(f):
            raise RuntimeError(f"Camera {camera} out of sync at {f}")
        before=perf_counter()
        png=staging/(filename+".png")
        review.render(png)
        if not proof:
            exr=staging/"master"/(f"{f:04d}.exr")
            if exr.stat().st_size<16384:
                raise RuntimeError("Incomplete master "+str(f))
            exr.replace(linear)
        png.replace(picture)
        info=dict(frame=f,shot=camera,renderer=scene.render.engine,device=args.device,
                  width=args.width,samples=args.samples,version=bpy.app.version_string,
                  seconds=round(perf_counter()-before,3),**unit)
        with completed.with_suffix(".ndjson").open("a") as log:
            print(json.dumps(info),file=log)
        print("Timing",f,camera,info['seconds'],flush=True)
    print("Batch complete",first,last,flush=True)
