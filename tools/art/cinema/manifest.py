"""Read the paired camera plates without Blender. A partial audit never publishes a manifest."""
from __future__ import annotations

import argparse
import hashlib
import io
import json
from pathlib import Path
import statistics
import struct
import zlib


ROOT=Path(__file__).resolve().parents[3]
FILM=ROOT/"film"
STORE=FILM/"frames"
PLAN=json.loads((ROOT/"data/art/opening.json").read_text())
PASSES={"Beauty":("ABGR",1),"Albedo":("ABGR",1),"Normal":("XYZ",2),"Motion":("WXYZ",2)}
PRECISION={1:"half",2:"float"}
CODECS={3:"ZIP",8:"DWAA"}


def require(ok,message):
    if not ok:
        raise ValueError(message)


def digest(path):
    result=hashlib.sha256()
    with path.open("rb") as f:
        while data:=f.read(1<<20):
            result.update(data)
    return result.hexdigest()


def read_label(stream):
    label=bytearray()
    while True:
        c=stream.read(1)
        if c==b"\0":
            return label.decode("ascii")
        require(c and len(label)<255,"Invalid EXR attribute name")
        label.extend(c)


def unpack(stream,pattern):
    length=struct.calcsize(pattern)
    buf=stream.read(length)
    require(len(buf)==length,"Truncated image")
    return struct.unpack(pattern,buf)


def attributes(stream):
    attrs={}
    while key:=read_label(stream):
        kind=read_label(stream)
        size,=unpack(stream,"<I")
        require(size<1<<20,"Unexpectedly large "+kind+" attribute")
        attrs[key]=stream.read(size)
    return attrs


def exr(path,beauty=None):
    """Validate all parts. Optionally copy the compressed Beauty to a single-part work plate."""
    parts={}
    offsets=[]
    dimensions=set()
    sizes=[]
    with path.open("rb") as f:
        magic,flags=unpack(f,"<II")
        require(magic==20000630 and flags&4096,"Expected multipart OpenEXR")
        start=f.tell()
        while a:=attributes(f):
            name=a["name"].decode("ascii")
            require(a["type"]==b"scanlineimage","Unexpected EXR storage")
            require(name in PASSES and name not in parts,"Unexpected render pass "+name)
            chars,precision=PASSES[name]
            fields=io.BytesIO(a["channels"])
            channels=[]
            while channel:=read_label(fields):
                kind,sx,sy=unpack(fields,"<I4xII")
                require((kind,sx,sy)==(precision,1,1),"Incorrect channel type or sampling")
                require(channel.startswith(name+"."),"Missing channel prefix on "+channel)
                channels.append(channel.split(".")[-1])
            require("".join(sorted(channels))=="".join(sorted(chars)),"Channel mismatch in "+name)
            codec=CODECS[a["compression"][0]]
            parts[name]={"channels":"".join(channels),"precision":PRECISION[precision],"codec":codec}
            x0,y0,x1,y1=struct.unpack("<iiii",a["dataWindow"])
            require((x0,y0)==(0,0) and a["dataWindow"]==a["displayWindow"],"Crop or overscan found")
            dimensions.add((x1+1,y1+1))
            count,=struct.unpack("<I",a["chunkCount"])
            lines=32 if codec=="DWAA" else 16
            require(count==(y1+lines)//lines,"Incorrect number of EXR chunks")
            if beauty is not None and name=="Beauty":
                end=f.tell()
                f.seek(start)
                beauty.write(struct.pack("<II",magic,flags)+f.read(end-start)+b"\0")
                table=beauty.tell()
                beauty.write(bytes(8*count))
                selected=len(sizes)
            sizes.append((count,lines))
            start=f.tell()
        require(set(parts)==set(PASSES),"Incomplete render passes")
        require(len(dimensions)==1,"Pass dimensions differ")
        for index,(count,lines) in enumerate(sizes):
            for chunk in range(count):
                offset,=unpack(f,"<Q")
                offsets.append((offset,index,chunk*lines))
        current=f.tell()
        for start,index,y in sorted(offsets):
            require(start==current,"EXR payload contains a gap")
            f.seek(start)
            part,row,length=unpack(f,"<III")
            require((index,y)==(part,row) and length>0,"Invalid scanline payload")
            current=f.tell()+length
            if beauty is not None and index==selected:
                # Rebase the part index and scanline offsets, preserving the camera samples.
                target=beauty.tell()
                beauty.seek(table+8*(y//sizes[index][1]))
                beauty.write(struct.pack("<Q",target))
                beauty.seek(target)
                beauty.write(struct.pack("<III",0,y,length))
                beauty.write(f.read(length))
        require(current==path.stat().st_size,"Truncated EXR payload")
    return list(dimensions.pop()),parts


def png(path,expected=PLAN['delivery']):
    with path.open("rb") as f:
        require(f.read(8)==b"\x89PNG\r\n\x1a\n","Incorrect PNG signature")
        payloads=0
        header=False
        while True:
            length,kind=unpack(f,">I4s")
            require(length<1<<26,"Unexpected PNG chunk size")
            data=f.read(length)
            checksum,=unpack(f,">I")
            require(zlib.crc32(data,zlib.crc32(kind))==checksum,"Invalid PNG chunk checksum")
            require(header or kind==b"IHDR","Image starts without a PNG header")
            if kind==b"IHDR":
                require(not header,"Duplicate PNG header")
                header=True
                w,h,bits,color,_,_,_=struct.unpack(">IIBBBBB",data)
                require([w,h]==expected and bits==8 and color==2,f"Expected {expected} RGB8")
            elif kind==b"IDAT":
                payloads+=1
            elif kind==b"IEND":
                require(payloads and not length and not f.read(1),"Incomplete PNG or trailing bytes")
                break


def plate(f):
    name=f"{f:05d}"
    return STORE/"master"/(name+".exr"),STORE/"delivery"/(name+".png")


def shot(f):
    return next(name for name,(a,b,*_) in PLAN["markers"].items() if a<=f<=b)


LENSES=json.loads((ROOT/"data/art/lenses.json").read_text())["cuts"]
GALLERY=PLAN["render"]["gallery"]
FINISH_FIRST=GALLERY["blink"]["from"]
FINISH_LAST=PLAN["markers"][GALLERY["shot"]][1]
DELIVERY=PLAN["delivery"]
GRADES=STORE/"finish"/str(DELIVERY[0])


def lens_span(camera):
    zones=LENSES[camera]["zones"]
    a=min(z["light"][0] for z in zones)
    b=max(z["light"][-1] for z in zones)
    first,last=PLAN["markers"][camera][:2]
    require(first<=a<=b<=last,"Optical pass crosses a camera cut")
    if "motion" in LENSES[camera]:
        require((a,b)==(first,last),"Moving exposure must cover the whole camera")
    require(b<FINISH_FIRST or a>FINISH_LAST,"Optical pass overlaps the gallery")
    return range(a,b+1)


def lens(frame):
    name=shot(frame)
    return name in LENSES and frame in lens_span(name)


def exposure_for(name,frame):
    settings=LENSES[name]
    motion=settings["motion"]
    if settings.get("closeAtCut") and frame==PLAN["markers"][name][1]:
        return dict(motion,shutter=0)
    return motion


def negative_print(frame):
    _,current=plate(frame)
    backup=STORE/"before-lens"/current.name
    return backup if backup.exists() else current


def prints(frame):
    name=shot(frame)
    first,last=PLAN["markers"][name][:2]
    for i in (max(first,frame-1),frame,min(last,frame+1)):
        _,current=plate(i)
        if "motion" in LENSES[name]:
            yield digest(STORE/"shutter"/name/current.name)
        else:
            yield digest(negative_print(i))


def profile(frame):
    if lens(frame):
        return LENSES[shot(frame)]
    grade=PLAN["render"]
    keys=("view","look","exposure","glow")
    optical=GALLERY["blink"] if frame<PLAN["markers"][GALLERY["shot"]][0] else GALLERY
    return {**{k:grade[k] for k in keys},"optics":optical}


def post_record(frame,output):
    master,_=plate(frame)
    record=dict(frame=frame,camera=shot(frame),source=digest(master),
                grade=profile(frame),delivery=digest(output))
    if lens(frame):
        record["prints"]=list(prints(frame))
        if "matte" in record["grade"]:
            record["matte"]=digest(STORE/"masks"/shot(frame)/f"{frame:05d}.png")
    return record


def read_post(frame):
    path=GRADES/f"{frame:05d}.json"
    record=json.loads(path.read_text())
    require(record["frame"]==frame and record["camera"]==shot(frame),"Unexpected camera")
    require(record["grade"]==profile(frame),"The grade changed after post")
    if lens(frame):
        require(record["prints"]==list(prints(frame)),"The camera prints changed after post")
        if "motion" in record["grade"]:
            path=STORE/"shutter"/shot(frame)/f"{frame:05d}.json"
            exposure=dict(frame=frame,camera=shot(frame),source=record["source"],
                          motion=exposure_for(shot(frame),frame),delivery=record["prints"][1])
            if not exposure["motion"]["shutter"]:
                require(digest(negative_print(frame))==exposure["delivery"],"Outgoing frame must use its original print")
            require(json.loads(path.read_text())==exposure,"The shutter or its source changed after post")
        if "matte" in record["grade"]:
            require(record["matte"]==digest(STORE/"masks"/shot(frame)/f"{frame:05d}.png"),
                    "The foreground mask changed after post")
    return record


def validate_post(frame,master,picture):
    if FINISH_FIRST<=frame<=FINISH_LAST or lens(frame):
        record=read_post(frame)
        require((record["source"],record["delivery"])==(master,picture),
                "Delivery differs from the approved camera or focus pass")


def render_units(records,sets,staged,retakes):
    """Keep the exact source per interval, including mid-shot replacements.

    The first run predates per-plate receipts. Only that original, verified
    staging directory can supply its missing hashes. Replacements carry
    the file identity recorded in Blender before the frame loop.
    """
    result=[]
    through=0
    for name,bounds in sets.items():
        first,last=bounds["first"],bounds["last"]
        require(first==through+1 and last>=first,"Gap or overlap in "+name)
        through=last
        filename="opening-"+name+".blend"
        primary=staged/filename
        require(primary.is_file(),"Missing isolated scene for "+name)
        original=digest(primary)
        known={original}
        for folder in retakes:
            unit=folder/filename
            if unit.is_file():
                known.add(digest(unit))
        for frame in range(first,last+1):
            receipt=records[frame]
            require(("unit" in receipt)==("unitSha256" in receipt),"Incomplete scene receipt")
            require(receipt.get("unit",filename)==filename,f"Wrong isolated scene at {frame}")
            checksum=receipt.get("unitSha256",original)
            require(checksum in known,f"Unknown isolated scene revision at {frame}")
            if frame==first or result[-1]["sha256"]!=checksum:
                result.append(dict(scene=filename,first=frame,last=frame,sha256=checksum))
            else:
                result[-1]["last"]=frame
    return result


def collect(last,write=False,staged=None,retakes=()):
    total=PLAN["end"]
    require(staged or not retakes,"Provide the first production directory with --staged")
    require(1<=last<=total,"Invalid last frame")
    records={}
    for line in (STORE/"delivery.ndjson").read_text().splitlines():
        record=json.loads(line)
        records[record["frame"]]=record
    settings=set()
    frames=[]
    storage=0
    size=render_passes=None
    for i in range(1,last+1):
        try:
            entry=records[i]
            require(entry["shot"]==shot(i),"Wrong camera")
            settings.add(tuple(entry[k] for k in ("version","renderer","device","samples","width")))
            linear,picture=plate(i)
            resolution,channels=exr(linear)
            if i==1:
                size,render_passes=resolution,channels
                require(size in (PLAN["delivery"],PLAN["master"]),"Unexpected master dimensions")
            require(resolution==size and channels==render_passes,"Frame profile changed")
            png(picture)
            storage+=linear.stat().st_size+picture.stat().st_size
            if write:
                master_hash,delivery_hash=digest(linear),digest(picture)
                validate_post(i,master_hash,delivery_hash)
                frames.append([i,master_hash,delivery_hash])
                if i%120==0:
                    print("Hashed through",i,flush=True)
        except Exception as error:
            raise ValueError(f"Frame {i}: {error}") from error
    require(len(settings)==1,"Mixed renderer settings")
    version,renderer,device,samples,width=settings.pop()
    require(width==size[0],"Resolution differs from render log")
    require(renderer==PLAN["render"]["engine"]=="CYCLES","The finished opening requires Cycles")
    require(samples>=PLAN["render"]["samples"],"Proof samples found in production")
    for key,part in render_passes.items():
        codec=PLAN["render"]["master_codec" if key in {"Beauty","Albedo"} else "vector_codec"]
        require(part["codec"]==codec,"Unexpected EXR compression for "+key)
    durations=[records[i]["seconds"] for i in range(1,last+1)]
    rate=statistics.mean(durations)
    print(f"{last} pairs, {storage/last/2**20:.2f} MiB/pair, {rate:.2f} s/frame, "
          f"projected {total*storage/last/2**30:.2f} GiB and {(total-last)*rate/3600:.2f} h remaining")
    if not write:
        return
    require(last==total,"Incomplete film cannot be published")
    filename="bath-times-over.blend"
    document=dict(_source="Camera plates from the original Blender opening film. "
                  "Source-relative storage paths are local and excluded from Git. "
                  "One-based frames in cut order. Integrity checks produced by tools/art/cinema/manifest.py.",
                  scene=filename,sceneSha256=digest(FILM/filename),blender=version,
                  fps=PLAN["fps"],frameCount=total,
                  render={**PLAN["render"],"engine":renderer,"device":device,
                          "samples":samples,"denoise":True},
                  master=dict(path="frames/master/%05d.exr",size=size,passes=render_passes,
                              target=PLAN["master"],preliminary=size!=PLAN["master"]),
                  delivery=dict(path="frames/delivery/%05d.png",size=PLAN["delivery"],format="RGB8"),
                  shots=PLAN["markers"],lenses=LENSES,plateBytes=storage,
                  columns=["frame","masterSha256","deliverySha256"])
    if staged:
        sets=json.loads((ROOT/"data/art/opening-tracks.json").read_text())["sets"]
        document["renderUnits"]=render_units(records,sets,staged,retakes)
        require(document["renderUnits"][-1]["last"]==total,"Production interval is incomplete")
    head=json.dumps(document,indent=2,allow_nan=False)[:-2]
    body=",\n".join("    "+json.dumps(f,separators=(",",":")) for f in frames)
    output=FILM/"manifest.json"
    temp=output.with_suffix(".json.tmp")
    temp.write_text(head+',\n  "frames": [\n'+body+"\n  ]\n}\n")
    require(len(json.loads(temp.read_text())["frames"])==total,"Manifest is incomplete")
    temp.replace(output)
    print("Published",output.relative_to(ROOT))


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--through",type=int,default=PLAN["end"])
    parser.add_argument("--write",action="store_true")
    parser.add_argument("--staged",type=Path,help="Record checksums of the actual isolated production scenes")
    parser.add_argument("--retakes",type=Path,action="append",default=[],help="Additional directories of verified replacement scenes")
    args=parser.parse_args()
    collect(args.through,args.write,args.staged,args.retakes)
