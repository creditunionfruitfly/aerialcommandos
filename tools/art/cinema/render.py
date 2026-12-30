"""Render the approved opening in order, loading only one stage per process."""
from __future__ import annotations

import argparse
from pathlib import Path
import json
import os
import shutil
import subprocess
import sys

sys.dont_write_bytecode=True
from manifest import ROOT,STORE,PLAN,plate,require,png,shot

ART=ROOT/"tools/art/cinema"
SHEET=json.loads((ROOT/"data/art/opening-tracks.json").read_text())
CONFIG=json.loads((ROOT/"data/art/screening.json").read_text())


def check_proof(first,last,log):
    # All proofs are numbered from frame one, even where a cut falls
    # partway through the ten-frame interval.
    for frame in range(first+(1-first)%10,last+1,10):
        name=STORE/"proof"/f"{frame:05d}.png"
        require(name.is_file(),"No proof found at "+str(name.relative_to(ROOT)))
        entry=log.get(frame)
        require(entry and entry["shot"]==shot(frame),f"Missing or mismatched proof log for {frame}")
        width=entry["width"]
        png(name,[width,round(width*PLAN["delivery"][1]/PLAN["delivery"][0])])


def plan(args):
    require(SHEET["end"]==PLAN["end"],"Wrong cut")
    proof=STORE/"proof.ndjson"
    require(proof.is_file(),"Render and review the proofs before the full run")
    log={}
    for line in proof.read_text().splitlines():
        entry=json.loads(line)
        log[entry["frame"]]=entry
    last=0
    for key,stage in SHEET["sets"].items():
        first=stage["first"]
        require(last+1==first,"Gap or overlap before "+key)
        last=stage["last"]
        check_proof(first,last,log)
        missing=next((f for f in range(first,last+1) if not all(p.is_file() for p in plate(f))),None)
        if missing is None:
            yield key,None,first,last
            continue
        cmd=[args.blender,"-b"]
        if args.staged:
            scene=args.staged.resolve()/("opening-"+key+".blend")
            require(scene.is_file(),"Missing approved stage "+str(scene))
            cmd+= [str(scene)]
        else:
            scene=ROOT/"film/bath-times-over.blend"
            require(scene.is_file(),"Missing approved master "+str(scene))
            cmd+=[str(scene)]
        cmd+= ["-t",str(args.threads),"--python-exit-code","1","-P",str(ART/"produce.py"),"--"]
        cmd+= ["--load"]
        if not args.staged:
            cmd+=["--isolate","--stage",key]
        cmd+= ["--width",str(PLAN["delivery"][0]),"--samples",str(PLAN["render"]["samples"]),
              "--device",args.device,"--span",str(missing),str(last)]
        yield key,cmd,missing,last
    require(last==PLAN["end"],"Missing final shot")


def run(args):
    require(args.threads>0,"A positive thread limit is required")
    batches=list(plan(args))
    for key,cmd,first,last in batches:
        if cmd is None:
            print("Completed",key,first,last,flush=True)
            continue
        if args.dry_run:
            print("Pending",key,first,last,flush=True)
            continue
        if (STORE/"pause").exists():
            print("Paused before",key,first,flush=True)
            return
        require(shutil.which(args.blender),"Set BLENDER to the executable")
        free=shutil.disk_usage(STORE).free
        print(f"Production {key} {first} through {last}, {free/2**30:.2f} GiB free",flush=True)
        subprocess.run(cmd,check=True,cwd=ROOT,env=dict(os.environ,PYTHONDONTWRITEBYTECODE="1"))
        if (STORE/"pause").exists():
            print("Paused on",key,flush=True)
            return
        for f in range(first,last+1):
            require(all(p.is_file() for p in plate(f)),f"Frame {f} is missing")
        print("Stage complete",key,flush=True)
    if not args.dry_run:
        print("All camera pairs are ready for review. Run manifest.py --write after approval.",flush=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--blender",default=os.getenv("BLENDER","blender"))
    parser.add_argument("--staged",type=Path,help="Directory of reviewed opening-<set>.blend scenes")
    parser.add_argument("--threads",type=int,default=CONFIG["threads"])
    parser.add_argument("--device",choices=("cpu","metal"),default="metal")
    parser.add_argument("--dry-run",action="store_true")
    run(parser.parse_args())
