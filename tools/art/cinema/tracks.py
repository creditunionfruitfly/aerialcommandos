"""Bake the approved camera moves and the principal marks for engine playback."""
from pathlib import Path
import re
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
sys.path.insert(0,str(Path(__file__).resolve().parent))
from stage import *
import rails


def number(x):
    return round(float(x),6) or 0


def engine(vector):
    x,y,z=vector
    return [number(x),number(z),number(-y)]


def shot(cam):
    name=cam.name
    first,last,lens,stop=FILM["markers"][name]
    frames={first,last}
    curves={}
    for carrier in (cam,cam.data):
        for fc in curve_points(carrier):
            curves[fc.data_path,fc.array_index]=fc.evaluate
            frames.update(round(k.co.x) for k in fc.keyframe_points if first<=k.co.x<=last)
    def value(field,axis,f,base):
        read=curves.get((field,axis))
        return read(f) if read else base
    samples=[]
    for f in sorted(frames|set(range(first,last+1,6))):
        eye=V([value('location',i,f,cam.location[i]) for i in range(3)])
        rotation=Euler([value('rotation_euler',i,f,cam.rotation_euler[i]) for i in range(3)])
        ahead=rotation.to_matrix()@-Z
        up=rotation.to_matrix()@Y
        focus=value('dof.focus_distance',0,f,cam.data.dof.focus_distance)
        target=[a+b for a,b in zip(eye,ahead)]
        samples.append([f,*engine(eye),*engine(target),*engine(up),number(focus)])
    return dict(name=name,first=first,last=last,lensMm=lens,fStop=stop,keys=samples)


def anchor(name,origin,role,**properties):
    return dict(name=name,role=role,position=engine(origin),**properties)


def spring():
    a=FILM['spring']
    h=V(a["cadet"])+V((0,.344,.589))
    fruit=bpy.data.objects['The bath orange']
    keys={}
    for c in curve_points(fruit):
        if c.data_path=="location":
            keys[c.array_index]=c.evaluate
    motion=[]
    for f in (*range(1,925,8),*range(925,1009)):
        motion.append([f,*engine([keys[i](f) for i in range(3)])])
    return dict(first=1,last=1008,anchors=[
        anchor('Yuzu',a['cadet'],'cadet-quad',head=engine(h),yaw=0,scale=.78),
        anchor('Marmalade',a['colonel'],'colonel-biped',head=engine(V(a['colonel'])+V((0,-.023,1.295))),
               yaw=180,first=481),
        anchor('Orange',fruit.location,'orange',radius=a['orange_radius'],keys=motion),
        anchor('Paper light',a['lantern'],'lantern',radius=.109),
        anchor('Moon',a['moon'],'key-light'),
        anchor('Surface',(0,0,a['water']),'water'),
        anchor('Coping',a['coping'],'stone-step'),
        anchor('Impact',a['splash'],'splash',first=frame(CUES['orange']))
    ])


def grove():
    g=rails.GROVE
    crew=[anchor("Yuzu",g['cadet'],"cadet-biped",yaw=number(g["cadet_yaw"]*180/pi),
                 keys=[[f,*engine(rails.yuzu(f))] for f in (1009,1392)])]
    for i,p in enumerate(g["buses"]):
        crew.append(anchor(f"Bus {i+1}",p,"bus"))
    crew.append(anchor("Boarding",g["door"],"door"))
    return dict(first=1009,last=1392,anchors=crew)


def road():
    r=rails.ROAD
    marks=[anchor('Bay',(0,0,r['water']),'water'),anchor('Causeway',(0,0,0),'road')]
    for i,p in enumerate(r['buses']):
        marks.append(anchor(f"Bus {i+1}",p,"bus",keys=[[f,*engine(rails.lead(f)+V(p))] for f in (1393,1680)]))
    return dict(first=1393,last=1680,anchors=marks)


def camp():
    c=rails.CAMP
    marks=[anchor('Yuzu',c['cadet'],'cadet-biped',yaw=180),
           anchor('Marmalade',c['officer'],'colonel-biped',yaw=180)]
    for side in (-1,1):
        for i in range(c['bunk_count']):
            p=(side*c['bunk_x'],c['bunk_start']+i*c['bunk_pitch'],0)
            marks.append(anchor(f"Bunk {side:+d} {i+1}",p,"bunk"))
    return dict(first=1681,last=1920,anchors=marks)


def hangar():
    a=rails.APRON
    marks=[anchor('Sliding doors',a['doors'],'door',span=a['span'],open=a['open_frame'])]
    for i,p in enumerate(a["jets"]):
        marks.append(anchor(f"Tangent {i+1}",p[:3],"tangent",yaw=p[3]))
    return dict(first=1921,last=2160,anchors=marks)


def write_tracks(doc,path):
    text=json.dumps(doc,indent=2,allow_nan=False)
    text=re.sub(r'\[\s+[-\d.,\s]+\]',lambda m:json.dumps(json.loads(m[0]),separators=(",",":")),text)
    path.write_text(text+"\n")


def export(scene,path):
    markers=sorted(scene.timeline_markers,key=lambda m:m.frame)
    shots=[shot(m.camera) for m in markers]
    for s,m in zip(shots,markers):
        assert m.name==s['name'] and m.frame==s['first']
    doc=dict(_source="Blender 5.3.1 camera F-curves and physical positions in film/bath-times-over.blend. "
             "Engine metres X right, Y up, -Z ahead. One-based frames. Angles in degrees. "
             "Each camera target is one metre ahead. Multiply its direction by the focus distance for the focus point.",
             fps=RATE,end=FILM["end"],sensorMm=36,
             keyFields=["frame","eyeX","eyeY","eyeZ","targetX","targetY","targetZ","upX","upY","upZ","focusM"],
             shots=shots,sets={})
    for cam,name,fn in (("F01_Steam","spring",spring),("F05_Grove","grove",grove),
                        ("F06_Causeway","causeway",road),("F07_Barracks","barracks",camp),
                        ("F08_Hangar","hangar",hangar)):
        if cam in scene.objects:
            doc['sets'][name]=fn()
    doc["bus"]=dict(width=rails.BUS["width"],length=rails.BUS["length"],height=rails.BUS["roof"],
                    orange=engine(rails.BUS["dashboard"]))
    doc["hardCuts"]=[940,988]
    write_tracks(doc,path)
    print("Camera tracks",len(shots),"written to",path,flush=True)


if __name__=="__main__":
    if "--scout" in sys.argv:
        collection("05-08 camera scouting")
        rails.grove()
        rails.causeway()
        rails.barracks()
        rails.hangar()
    export(bpy.context.scene,ROOT/sys.argv[sys.argv.index("--")+1])
