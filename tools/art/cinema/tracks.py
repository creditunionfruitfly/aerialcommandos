"""Bake the approved camera moves and the principal marks for engine playback."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
sys.path.insert(0,str(Path(__file__).resolve().parent))
from stage import *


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
        samples.append([f,*engine(eye),*engine(eye+ahead),*engine(up),number(focus)])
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
    if 'F01_Steam' in scene.objects:
        doc['sets']['spring']=spring()
    path.write_text(json.dumps(doc,separators=(",",":"),allow_nan=False)+"\n")
    print("Camera tracks",len(shots),"written to",path,flush=True)


if __name__=="__main__":
    export(bpy.context.scene,ROOT/sys.argv[sys.argv.index("--")+1])
