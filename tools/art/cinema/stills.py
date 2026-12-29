"""Copy one approved, unaltered grade per camera into the local storyboard."""
from __future__ import annotations

import argparse
from datetime import datetime,timezone
import json
from pathlib import Path
import shutil
import sys

sys.dont_write_bytecode=True
from manifest import ROOT,FILM,PLAN,plate,require,png,digest,shot

STILLS=json.loads((ROOT/"data/art/screening.json").read_text())["stills"]


def copy(check):
    require(list(STILLS)==list(PLAN["markers"]),"Expected one still per bound camera")
    record=json.loads((FILM/"manifest.json").read_text())
    require(record["sceneSha256"]==digest(FILM/record["scene"]),"Wrong scene for these camera stills")
    output=FILM/"storyboard"
    if not check:
        output.mkdir(exist_ok=True)
    for name,f in STILLS.items():
        require(shot(f)==name,"Frame outside "+name)
        png_file=output/(name+".png")
        prov=png_file.with_suffix(".png.prov.yaml")
        i,_,expected=record["frames"][f-1]
        require(i==f,"Frame index differs from manifest")
        source=f"Original {name} graded plate {f} of {record['scene']}. See film/manifest.json."
        if not check:
            _,path=plate(f)
            require(digest(path)==expected,"Unreviewed image at "+str(path))
            date=datetime.fromtimestamp(path.stat().st_mtime,timezone.utc).date()
            shutil.copyfile(path,png_file)
            prov.write_text(f'source: "{source}"\ntool: "Blender {record["blender"]}"\n'
                            f'date: "{date}"\nlicense: original\nrole: cinematics\n')
        require(source in prov.read_text(),"Wrong provenance for "+name)
        png(png_file)
        require(digest(png_file)==expected,"Storyboard differs from delivery plate "+str(f))
        print(name,f,expected[:12])


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--check",action="store_true",help="Run without access to the local frame cache")
    copy(parser.parse_args().check)
