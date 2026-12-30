"""Review a focused travelling shot in context before promoting the grade.

Keep unmodified camera deliveries for comparison. Never touch the four
scene-linear passes, the frame numbers, the timing or other cameras.
"""
from __future__ import annotations

import argparse
import shutil
import sys

sys.dont_write_bytecode=True
from manifest import FINISH_FIRST,FINISH_LAST,GRADES,STORE,plate,png,post_record,read_post,require,lens_span,LENSES


def copy(src,dst):
    temp=dst.with_name(dst.name+".tmp")
    shutil.copyfile(src,temp)
    temp.replace(dst)


def inspect(publish,camera=None):
    """Validate every frame before replacing any image. Interrupted work resumes."""
    pending=[]
    frames=lens_span(camera) if camera else range(FINISH_FIRST,FINISH_LAST+1)
    for f in frames:
        _,current=plate(f)
        source=GRADES/current.name
        png(source)
        require(read_post(f)==post_record(f,source),f"Focus pass is stale at {f}")
        png(current)
        pending.append((source,current))
    if not publish:
        print("Verified",len(pending),"post frames. Screen the cut before applying.")
        return
    backup=STORE/("before-lens" if camera else "before-gallery")
    backup.mkdir(exist_ok=True)
    for source,current in pending:
        original=backup/current.name
        if not original.exists():
            copy(current,original)
        copy(source,current)
    print("Applied",camera or "gallery","finish. Original PNGs in",backup)


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--apply",action="store_true",help="Promote the reviewed results into delivery")
    parser.add_argument("--lens",choices=list(LENSES),help="Review one camera's final optical pass")
    args=parser.parse_args()
    inspect(args.apply,args.lens)
