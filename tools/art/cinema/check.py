"""Validate the opening tracks without Blender or a graphics device."""
import json
from math import dist, isclose
from pathlib import Path


root=Path(__file__).resolve().parents[3]
film=json.loads((root/"data/art/opening.json").read_text())
tracks=json.loads((root/"data/art/opening-tracks.json").read_text())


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
        for k in keys:
            eye,aim,up=k[1:4],k[4:7],k[7:10]
            assert len(k)==len(tracks["keyFields"]) and k[-1]>0
            assert isclose(dist(eye,aim),1,abs_tol=2e-6)
            assert isclose(dist(up,(0,0,0)),1,abs_tol=2e-6)
            assert abs(sum((b-a)*u for a,b,u in zip(eye,aim,up)))<3e-6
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
