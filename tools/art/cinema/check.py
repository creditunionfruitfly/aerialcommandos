"""Validate the opening tracks without Blender or a graphics device."""
import json
from math import atan, degrees, dist, isclose, isfinite
from pathlib import Path


root=Path(__file__).resolve().parents[3]
film=json.loads((root/"data/art/opening.json").read_text())
tracks=json.loads((root/"data/art/opening-tracks.json").read_text())


def pose(keys):
    for row in keys:
        assert len(row)==len(tracks["keyFields"]) and all(isfinite(n) for n in row)
        eye,aim,up=row[1:4],row[4:7],row[7:10]
        assert row[-1]>0
        assert isclose(dist(eye,aim),1,abs_tol=2e-6)
        assert isclose(dist(up,(0,0,0)),1,abs_tol=2e-6)
        assert abs(sum((b-a)*u for a,b,u in zip(eye,aim,up)))<3e-6


def fallback():
    proxy=json.loads((root/"data/art/previs.json").read_text())
    early=json.loads((root/"data/art/briefing.json").read_text())
    clay=json.loads((root/"data/art/clay.json").read_text())
    assert len(proxy["cameras"])==len(tracks["shots"])
    assets=set()
    for camera,shot in zip(proxy["cameras"],tracks["shots"]):
        for key in ("name","first","last"):
            assert camera[key]==shot[key]
        assert len(camera["background"])==3
        assert all(0<=c<=1 for c in camera["background"])
        kind=next(name for name,group in tracks["sets"].items()
                  if group["first"]<=camera["first"]<=group["last"])
        assert camera["model"]=="film-"+kind+".glb"
        assets.add(camera["model"])
    movers={part["name"]:part for part in proxy["movers"]}
    expected={unit+"-"+name:(name,bounds) for unit,group in clay["samples"].items()
              for name,bounds in group["movers"].items()}
    assert set(movers)==set(expected) and len(movers)==len(proxy["movers"])
    for k,m in movers.items():
        model,bounds=expected[k]
        assert m["model"]=="film-"+model+".glb"
        assets.add(m["model"])
        assert [m["first"],m["last"]]==bounds
        rows=m["keys"]
        assert [rows[0][0],rows[-1][0]]==bounds
        assert all(a[0]<b[0] for a,b in zip(rows,rows[1:]))
        assert all(len(r)==5 and all(isfinite(v) for v in r) for r in rows)
    for k,unit,label in (("spring-bath","spring","Yuzu"),("grove-yuzu","grove","Yuzu"),
                         ("barracks-yuzu","barracks","Yuzu"),("barracks-colonel","barracks","Marmalade"),
                         ("causeway-convoy","causeway","Bus 1")):
        mark=next(m for m in tracks["sets"][unit]["anchors"] if m["name"]==label)
        assert dist(movers[k]["keys"][0][1:4],mark["position"])<1.e-4
    fruit={v[0]:v[1:4] for v in movers["spring-orange"]["keys"]}
    orange=next(m for m in tracks["sets"]["spring"]["anchors"] if m["name"]=="Orange")
    for frame,*v in orange["keys"]:
        assert dist(fruit[frame],v)<1.e-4
    for frame in (0,-1):
        port=movers["hangar-port"]["keys"][frame]
        starboard=movers["hangar-starboard"]["keys"][frame]
        assert port[1]<0<starboard[1] and abs(port[1]+starboard[1])<1.e-5
    assert abs(movers["hangar-port"]["keys"][-1][1])>abs(movers["hangar-port"]["keys"][0][1])
    assert sum((root/"models"/a).stat().st_size for a in assets)<=early["proxy_bytes"]
    briefing=proxy["briefing"]
    for key in ("actor","stairs","fps","end"):
        assert briefing[key]==early[key]
    assert list(early["markers"])==[c["name"] for c in briefing["shots"]]
    for shot in briefing["shots"]:
        assert early["markers"][shot["name"]][:2]==[shot["first"],shot["last"]]
        pose(shot["keys"])
        fov=degrees(2*atan(early["sensor"]*9/(32*shot["lensMm"])))
        assert abs(shot["fovYDeg"]-fov)<1.e-5
    cockpit=briefing["shots"][1]
    assert cockpit["fovYDeg"]==early["pilot_fov"]
    assert all(k[1:]==cockpit["keys"][0][1:] for k in cockpit["keys"])
    print(f"Verified {len(assets)} gray models, {len(movers)} mover tracks and all three briefing cameras")


def check():
    assert film["end"]==tracks["end"]==2160
    assert film["fps"]==tracks["fps"]==24
    assert [s["name"] for s in tracks["shots"]]==list(film["markers"])
    last=0
    for shot in tracks["shots"]:
        name=shot["name"]
        start,end,lens,stop=film["markers"][name]
        assert start==last+1 and [start,end]==[shot["first"],shot["last"]],name
        assert shot["lensMm"]==lens and shot["fStop"]==stop
        keys=shot["keys"]
        assert keys[0][0]==start and keys[-1][0]==end
        assert all(a[0]<b[0]<=a[0]+6 for a,b in zip(keys,keys[1:]))
        pose(keys)
        if name=="F04_Two":
            frames={k[0] for k in keys}
            assert all(i in frames and i-1 in frames for i in tracks["hardCuts"])
        if name=="F05_Grove":
            assert isclose(keys[0][2]-keys[-1][2],6,abs_tol=1e-5)
        if name=="F08_Title":
            assert all(k[1:]==keys[0][1:] for k in keys)
            assert keys[0][1:]==tracks["shots"][-2]["keys"][-1][1:]
        last=end
    assert last==film["end"]
    covered=[0]*last
    for group in tracks["sets"].values():
        assert group['anchors']
        for f in range(group['first']-1,group['last']):
            covered[f]+=1
    assert all(c==1 for c in covered)
    record=json.loads((root/"film/record.json").read_text())
    assert record["fps"]==film["fps"]
    steps=record["steps"][0]["steps"]
    assert steps[0]["press"]=="digit6" and sum(s.get("frames",1) for s in steps)==last
    print(f"Verified {len(tracks['shots'])} camera tracks and {last} frames")


if __name__=="__main__":
    check()
    fallback()
