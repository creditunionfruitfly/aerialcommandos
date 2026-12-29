"""Sample the production scene into a gray stage and separate metre-space movers."""
from pathlib import Path
import sys
import math
import argparse
import re
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
sys.path.insert(0,str(Path(__file__).resolve().parent))

import numpy as np
from stage import *
import tracks
from clay import Clay

PLAN=json.loads((ROOT/"data/art/clay.json").read_text())
BRIEF=json.loads((ROOT/"data/art/briefing.json").read_text())
BASIS=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))
PREFIX="film-"
REVIEW=TEMP/"previs"
STATIONS=PLAN["samples"]


def short(name):
    return re.sub(r"\.\d{3}$","",name)


def filename(name):
    return PREFIX+name+".glb"


def tint(mat):
    name=short(mat.name)
    if name in PLAN["mutedMaterials"]:
        return -1
    if name in PLAN["ink"]:
        return 0
    if name in PLAN["light"]:
        return len(PLAN["palette"])-1
    shader=mat.node_tree.nodes.get("Principled BSDF") if mat.node_tree else None
    color=shader.inputs["Base Color"].default_value[:3] if shader else mat.diffuse_color[:3]
    # Perceived brightness controls which clay is used, independent of the lamp.
    value=math.sqrt(sum(float(c)**2 for c in color)/3)
    return min(range(len(PLAN["palette"])),key=lambda i:abs(value-PLAN["palette"][i]))


def source_for(ob):
    """Find a mover via its actual armature, prop or vehicle hierarchy."""
    root=ob
    while root.parent:
        root=root.parent
    who=root.get("shot_library")
    if who=="Commando.Quad":
        return "bath"
    if who=="Commando.Biped":
        return "yuzu"
    if who=="Marmalade.Biped":
        return "colonel"
    label=short(root.name)
    if label=="The bath orange":
        return "orange"
    if label.startswith("Citrus shuttle"):
        return "convoy"
    if label=="Bi-parting door":
        return "port" if root.location.x<0 else "starboard"
    return None


def origin(ob):
    if not ob:
        return Matrix.Identity(4)
    assert ob.parent is None and ob.rotation_mode=="XYZ",ob.name
    return Matrix.Translation(ob.location)@Matrix.Rotation(ob.rotation_euler.z,4,"Z")


def gather(scene,unit,frame):
    scene.frame_set(frame)
    sample=STATIONS[unit]
    pieces={k:[] for k in (unit,*sample["movers"])}
    origins={}
    for ob in scene.objects:
        if ob.type not in {"MESH","ARMATURE","EMPTY"} or ob.hide_render:
            continue
        label=short(ob.name)
        if any(label.startswith(prefix) for prefix in PLAN["omit"]):
            continue
        owner=source_for(ob)
        if owner not in sample["movers"]:
            owner=unit
        if owner!=unit and ob.parent is None:
            if owner!="convoy" or label.endswith(" 1"):
                assert owner not in origins,(owner,origins[owner],ob.name)
                origins[owner]=ob
        if ob.type=="MESH":
            pieces[owner].append(ob)
    return pieces,origins


def triangles(ob,tag,graph,transform,clay):
    evaluated=ob.evaluated_get(graph)
    mesh=evaluated.data
    name=short(ob.name)
    point_count=len(mesh.vertices)
    if not point_count:
        return
    if name=="Bay":
        # Preserve the authored horizon plate. Its ripples are subpixel detail.
        points=np.array([v.co[:] for v in mesh.vertices[:4]],dtype=np.float64)
        faces=np.array([[0,1,2],[2,3,0]],np.int32)
        labels=np.array([1,1],np.int32)
    else:
        mesh.calc_loop_triangles()
        points=np.empty((point_count,3),np.float32)
        mesh.vertices.foreach_get("co",points.ravel())
        count=len(mesh.loop_triangles)
        faces=np.empty((count,3),np.int32)
        mesh.loop_triangles.foreach_get("vertices",faces.ravel())
        labels=np.empty(count,np.int32)
        mesh.loop_triangles.foreach_get("material_index",labels)
        shade=np.array([tint(m) if m else 2 for m in mesh.materials] or [2],np.int32)
        labels=shade[labels]
        mask=labels>=0
        faces,labels=faces[mask],labels[mask]
    matrix=np.array(transform@evaluated.matrix_world,dtype=np.float64)
    points=points@matrix[:3,:3].T+matrix[:3,3]
    if np.linalg.det(matrix[:3,:3])<0:
        faces=faces[:,::-1]
    pitch=PLAN["pitchM"].get(name,PLAN["pitchM"][tag])
    clay.add(name,points,faces,labels,pitch)


def mover(ob,unit,name):
    """Bake only root tracks. The clay actors keep one recognizable body pose."""
    first,last=STATIONS[unit]["movers"][name]
    curves={}
    stamps={first,last}
    for fc in curve_points(ob):
        if fc.data_path not in ("location","rotation_euler"):
            continue
        curves[fc.data_path,fc.array_index]=fc.evaluate
        stamps.update(round(k.co.x) for k in fc.keyframe_points if first<=k.co.x<=last)
    if name in ("port","starboard"):
        stamps.update(range(first,tracks.rails.APRON["open_frame"],4))
    if name in ("orange","yuzu"):
        stamps.update(range(first,last+1,4))
    if name=="orange":
        stamps.update(range(frame(38.5),last))
    def read(f,field,i):
        curve=curves.get((field,i))
        return curve(f) if curve else getattr(ob,field)[i]
    keys=[]
    for f in sorted(stamps):
        p=[read(f,"location",axis) for axis in range(3)]
        yaw=tracks.number(math.degrees(read(f,"rotation_euler",2)))
        keys.append([f,*tracks.engine(p),yaw])
    return dict(name=unit+"-"+name,model=filename(name),first=first,last=last,keys=keys)


def unit_mesh(scene,unit,name,frame):
    parts,origins=gather(scene,unit,frame)
    data=Clay(name,PLAN["palette"],PLAN["roughness"])
    graph=bpy.context.evaluated_depsgraph_get()
    to_local=BASIS@origin(origins.get(name)).inverted()
    for obj in parts[name]:
        triangles(obj,name,graph,to_local,data)
    path=REVIEW/filename(name)
    path.write_bytes(data.glb())
    print("Mesh",name,len(parts[name]),"objects",len(data.draws),"draws",
          sum(n[2] for n in data.report.values()),"triangles",path.stat().st_size,"bytes",flush=True)
    details=sorted(data.report.items(),key=lambda k:-k[1][2])
    (REVIEW/(name+"-costs.json")).write_text(json.dumps(dict(details),indent=2)+"\n")


def unit_sheet(scene,unit):
    at=max([STATIONS[unit]["frame"]]+[pair[0] for pair in STATIONS[unit]["movers"].values()])
    _,origins=gather(scene,unit,at)
    expected=set(STATIONS[unit]["movers"])
    assert set(origins)==expected,(unit,set(origins),expected)
    world=scene.world.node_tree.nodes["Background"]
    energy=world.inputs["Strength"].default_value
    background=[tracks.number(c*energy) for c in world.inputs["Color"].default_value[:3]]
    cameras=[]
    first=FILM["markers"][scene.camera.name][0]
    marks={m.name for m in scene.timeline_markers}
    for name,(a,b,*_) in FILM["markers"].items():
        if name in marks:
            # A camera's set is the collection that owns the camera under this frame.
            cam=scene.objects[name]
            groups=[g for g in cam.users_collection if unit.lower() in g.name.lower()]
            if not groups:
                continue
            cameras.append(dict(name=name,first=a,last=b,model=filename(unit),background=background))
    if not cameras or not any(c["first"]==first for c in cameras):
        raise RuntimeError("No matching shot for "+unit)
    movers=[mover(origins[name],unit,name) for name in STATIONS[unit]["movers"]]
    tracks.write_tracks(dict(cameras=cameras,movers=movers),REVIEW/(unit+".json"))


def publish():
    paths=[REVIEW/filename(name) for name in (*STATIONS,*PLAN["figures"])]
    size=sum(p.stat().st_size for p in paths)
    if size>BRIEF["proxy_bytes"]:
        raise ValueError("Set downloads exceed budget: "+str(size))
    doc=dict(_source="Raw engine metres and linear backgrounds sampled from the linked briefing and "
             "Bath Time's Over camera sets by tools/art/cinema/previs.py. One-based inclusive frame "
             "numbers. Mover samples hold frame, X, Y, Z, and yaw degrees about positive Y. "
             "Actors are posed. Their root transforms follow the production marks.",
             cameras=[],movers=[],briefing=json.loads((TEMP/"briefing-tracks.json").read_text()))
    for unit in STATIONS:
        part=json.loads((REVIEW/(unit+".json")).read_text())
        for key in ("cameras","movers"):
            doc[key].extend(part[key])
    assert [shot["name"] for shot in doc["cameras"]]==list(FILM["markers"])
    refs={entry["model"] for entry in doc["cameras"]+doc["movers"]}
    assert refs=={p.name for p in paths}
    for p in paths:
        target=ROOT/"art/export"/p.name
        target.write_bytes(p.read_bytes())
        target.with_name(target.name+".prov.yaml").write_text(
            'source: "Original gray stage from film/bath-times-over.blend by tools/art/cinema/previs.py"\n'
            f'tool: "Blender {bpy.app.version_string}"\ndate: "2026-12-29"\nlicense: original\nrole: cinematics\n')
    tracks.write_tracks(doc,ROOT/"data/art/previs.json")
    print("Published",len(paths),"meshes,",len(doc["cameras"]),"cameras,",len(doc["movers"]),
          "movers,",size,"bytes",flush=True)


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--set",choices=("all",*STATIONS),help="A single set study or the entire master")
    parser.add_argument("--publish",action="store_true")
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    REVIEW.mkdir(exist_ok=True,parents=True)
    scene=bpy.context.scene
    units=STATIONS if args.set=="all" else ([args.set] if args.set else [])
    for unit in units:
        unit_sheet(scene,unit)
        unit_mesh(scene,unit,unit,STATIONS[unit]["frame"])
        for tag,at in PLAN["figures"].items():
            if tag not in STATIONS[unit]["movers"]:
                continue
            start,end=STATIONS[unit]["movers"][tag]
            if start<=at<=end:
                unit_mesh(scene,unit,tag,at)
    if args.publish:
        publish()


if __name__=="__main__":
    main()
