"""Photograph the artist's models at marks sampled from the interactive briefing."""
from pathlib import Path
import argparse
import json
from math import radians, tan, sin
import sys

sys.dont_write_bytecode=True
ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
sys.path.insert(0,str(ART/"cinema"))

import bpy
from mathutils import Matrix, Quaternion
from mesh import TEMP, ROOT, DESIGN, V, X,Y,Z, Mesh, rot
import materials
import review

LOOK=json.loads((ROOT/"data/art/looks.json").read_text())
STAGE=json.loads((ROOT/"data/art/previs.json").read_text())["briefing"]
FIT=json.loads((ROOT/"data/art/fit.json").read_text())["aircraft"]
R=LOOK["rig"]


def position(vector):
    return V((vector[0],-vector[2],vector[1]))


def shoot(eye,aim,fov):
    w,h=LOOK["size"]
    lens=LOOK["sensor"]*h/(2*w*tan(radians(fov)*.5))
    cam=review.camera(position(eye),position(aim),lens)
    cam.data.sensor_width=LOOK["sensor"]
    cam.data.clip_start=LOOK["near"]
    return cam


def briefing_camera(mark):
    shot=STAGE["shots"][mark["camera"]]
    t=mark.get("gesture",mark)["seconds"]*STAGE["fps"]+1
    keys=shot["keys"]
    a=max(row for row in keys if row[0]<=t)
    b=min(row for row in keys if row[0]>=t)
    alpha=0 if a==b else (t-a[0])/(b[0]-a[0])
    row=[p+(q-p)*alpha for p,q in zip(a,b)]
    return shoot(row[1:4],row[4:7],shot["fovYDeg"])


def lighting(scheme):
    config=LOOK["lights"][scheme]
    review.world(*config["sky"])
    direction,power,spread=config["sun"]
    sun=review.area("Loofah",position(direction),max(power),"ffffff",spread,sun=True)
    sun.data.color=[v/max(power) for v in power]
    return sun


def apply(bone,rotation):
    bone.rotation_mode="QUATERNION"
    bone.rotation_quaternion=rotation


def speech(face,jaw,aa,cheeks=0,smile=0):
    apply(jaw,rot(X,-radians(R["jaw_speech_deg"])*aa))
    keys=face.data.shape_keys.key_blocks
    keys["viseme_aa"].value=aa
    keys["cheeks_full"].value=cheeks
    for side in ("Left","Right"):
        keys["mouthSmile"+side].value=smile


def gesture(rig,mark,action):
    """Apply the game's sampled two-link solution and local head, jaw and grip."""
    scene=bpy.context.scene
    g=mark.get("gesture")
    t=g["seconds"] if g else 0
    for bone in rig.pose.bones:
        bone.matrix_basis=Matrix.Identity(4)
    rig.pose.bones["head"].rotation_mode="XYZ"
    rig.animation_data_create()
    rig.animation_data.action=action
    f=1+t*STAGE["fps"]%R["idle_frames"]
    scene.frame_set(int(f),subframe=f%1)
    bpy.context.view_layer.update()
    bones=rig.pose.bones
    pitch=bones["head"].matrix_basis.to_quaternion()
    spine=bones["spine"].location.copy()
    rig.animation_data_clear()
    for bone in bones:
        bone.matrix_basis=Matrix.Identity(4)
    bones["spine"].location=spine
    apply(bones["head"],pitch)
    face=bpy.data.objects["Tangent.Face"]
    speech(face,bones["jaw"],0)
    if not g:
        return
    for name in ("bottle","upperarm_L","forearm_L","hand_L"):
        apply(bones[name],Quaternion(g[name]))
    bones["bottle"].location=V(g["at"])-V(FIT["bottle"])
    hinge=V(R["hinge"])
    swing=rot(X,radians(R["flip_deg"])*g["cap"])
    apply(bones["cap"],swing)
    bones["cap"].location=hinge-swing@hinge
    bones["fill"].scale.y=g["fill"]
    free=1-g["strength"]
    pitch=pitch@Quaternion(g["head"])
    pitch=pitch@rot(X,radians(R["nod_deg"])*sin(t*R["breaths_rad_s"])*free)
    pitch=pitch@rot(Y,radians(R["scan_deg"])*sin(t*R["scan_rad_s"])*free)
    apply(bones["head"],pitch)
    speech(face,bones["jaw"],mark["aa"],g["cheeks"],g["smile"])
    apply(bones["jaw"],rot(X,-max(g["jaw"],radians(R["jaw_speech_deg"])*mark["aa"])))
    if not g["pellets"]:
        return
    r=DESIGN["characters"]["pellet_diameter"]*.5
    bead=Mesh("Pellets")
    for p in g["pellets"]:
        bead.oval("Pill",position(p),(r,r,r),16,10)
    return bead.build()


def stamp_visibility(name,cam):
    """Look along each ink stroke's ray through the actual posed flight meshes."""
    bpy.context.view_layer.update()
    graph=bpy.context.evaluated_depsgraph_get()
    meshes=[ob.evaluated_get(graph) for ob in bpy.data.objects["Tangent"].children if ob.type=="MESH"]
    ob=bpy.data.objects['Tangent.Commando'].evaluated_get(graph)
    data=ob.data
    stamp=next(i for i,mat in enumerate(data.materials) if mat.name.split(".")[0]=="Ink")
    strokes=[p for p in data.polygons if p.material_index==stamp]
    if not strokes:
        raise ValueError("No vitamin lettering")
    check=LOOK["print"]
    w,h=LOOK["size"]
    proj=cam.calc_matrix_camera(graph,x=w,y=h)@cam.matrix_world.inverted()@ob.matrix_world
    eye=cam.location
    def screen(p):
        clip=proj@V((*p,1))
        return V(((1+clip.x/clip.w)*w/2,(1+clip.y/clip.w)*h/2))
    size=0
    facing=1
    blocked=[]
    for stroke in strokes:
        facing=min(facing,stroke.normal.dot((eye-stroke.center).normalized()))
        for a,b in stroke.edge_keys:
            size=max(size,(screen(data.vertices[a].co)-screen(data.vertices[b].co)).length)
        for other in meshes:
            origin=other.matrix_world.inverted()@eye
            direction=other.matrix_world.inverted()@ob.matrix_world@stroke.center-origin
            hit,_,_,p=other.ray_cast(origin,direction.normalized(),
                                      distance=direction.length-check["near_tolerance"])
            if not hit:
                continue
            material=other.data.materials[other.data.polygons[p].material_index].name
            if material.split(".")[0]!="Ink":
                blocked.append((stroke.index,material))
                break
    print(f"{name} has {len(strokes)} strokes, minimum facing {facing:.3f}, "
          f"letter height {size:.1f} px, occluded strokes {blocked}",flush=True)
    return facing>0 and size>check["minimum_height_px"] and not blocked


def line_up(colonel,mark):
    t=mark["seconds"]
    clip="salute" if t>=R["salute"] else "idle"
    f=(t-R["salute"] if clip=="salute" else t)*STAGE["fps"]
    for bone in colonel.pose.bones:
        bone.matrix_basis=Matrix.Identity(4)
        bone.rotation_mode="XYZ"
    colonel.animation_data_create()
    colonel.animation_data.action=bpy.data.actions[clip]
    bpy.context.scene.frame_set(int(f),subframe=f%1)
    head=colonel.pose.bones["head"]
    motion=head.matrix_basis.to_quaternion()
    colonel.animation_data_clear()
    apply(head,motion@rot(Y,radians(R["head_shift_deg"])*sin(t)))
    speech(bpy.data.objects["Marmalade.Face"],colonel.pose.bones["jaw"],mark["aa"])


def set_dressing(officer):
    from briefing import steelwork
    stairs=steelwork()
    stairs.location=position(STAGE["stairs"]["position"])
    if officer:
        officer.location=position(STAGE["actor"]["position"])
        officer.rotation_euler.z=radians(STAGE["actor"]["yawDeg"])
    ground=Mesh("Apron")
    floor=STAGE["stairs"]["position"][1]
    ground.box("Paving",(0,0,floor-.5),(200,230,1))
    for sign in (-1,1):
        ground.box("Orange stripe",(sign*3.5,0,floor+.002),(.073,42,.003))
    return stairs,ground.build()


def one_sided_glass():
    """The renderer culls canopy backs. Make inside rays identical in Cycles."""
    for mat in bpy.data.materials:
        if mat.name.split(".")[0]!="Canopy":
            continue
        tree=mat.node_tree
        output=tree.nodes.get("Material Output")
        outer=output.inputs["Surface"].links[0].from_socket
        side=tree.nodes.new("ShaderNodeNewGeometry").outputs["Backfacing"]
        clear=tree.nodes.new("ShaderNodeBsdfTransparent").outputs[0]
        mix=tree.nodes.new("ShaderNodeMixShader")
        tree.links.new(side,mix.inputs[0])
        tree.links.new(outer,mix.inputs[1])
        tree.links.new(clear,mix.inputs[2])
        tree.links.new(mix.outputs[0],output.inputs["Surface"])


def cover():
    mat=materials.studio_material("Cadet","1d3140")
    mat.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value=(*R["patch_tint"],1)
    patch=Mesh("Blank tape")
    patch.box("Cadet",position(R["cover"]),tuple(abs(v) for v in position(R["patch_size"])))
    return patch.build()


def photo(name,folder,scheme,frame):
    lamp=lighting(scheme)
    path=folder/f"{scheme}-{name}.png"
    if frame:
        sc=bpy.context.scene
        sc.render.use_border=True
        sc.render.use_crop_to_border=True
        (sc.render.border_min_x,sc.render.border_min_y,sc.render.border_max_x,
         sc.render.border_max_y)=frame
    review.render(path)
    bpy.data.objects.remove(lamp,do_unlink=True)


def setup(args):
    officer=None
    if any(n in ("steps","salute") for n in args.only):
        import officer as artist
        officer=artist.build()
        with bpy.data.libraries.load(str(ROOT/"art/jets/tangent.blend"),link=False) as (_,chosen):
            chosen.collections=["Tangent"]
        bpy.context.scene.collection.children.link(chosen.collections[0])
    elif args.build:
        import build
        build.aircraft()
    rig=bpy.data.objects["Tangent"]
    scene=review.settings(args.width,round(args.width*9/16),args.samples)
    one_sided_glass()
    action=rig.animation_data.action
    action.use_fake_user=True
    stage=set_dressing(officer)
    tape=cover()
    folder=TEMP/args.folder
    folder.mkdir(exist_ok=True,parents=True)
    passed=True
    for name in args.only:
        mark=LOOK["positions"].get(name)
        for ob in stage:
            ob.hide_render=not mark
        if officer:
            for ob in [officer,*officer.children]:
                ob.hide_render=not mark
        tape.hide_render=not mark
        props=gesture(rig,mark or {},action)
        if mark:
            if "gesture" not in mark:
                line_up(officer,mark)
            cam=briefing_camera(mark)
        elif name in ("pilot","shoulder"):
            cam=shoot(*LOOK[name])
        else:
            cam=review.camera(*review.LOOK["views"][name])
        if name in ("label","bottle"):
            passed=stamp_visibility(name,cam) and passed
        if not args.check:
            for scheme in args.lights:
                photo(name,folder,scheme,args.crop)
        if props:
            bpy.data.objects.remove(props,do_unlink=True)
        bpy.data.objects.remove(cam,do_unlink=True)
    if not passed:
        raise ValueError("Review the lettering and grip against the reference marks")


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--only",nargs="+",default=list(LOOK["positions"]))
    parser.add_argument("--lights",nargs="+",default=list(LOOK["lights"]),choices=LOOK["lights"].keys())
    parser.add_argument("--width",type=int,default=LOOK["size"][0])
    parser.add_argument("--samples",type=int,default=LOOK["samples"])
    parser.add_argument("--folder",default="lookbook")
    parser.add_argument("--crop",type=float,nargs=4)
    parser.add_argument("--build",action="store_true")
    parser.add_argument("--check",action="store_true")
    setup(parser.parse_args(sys.argv[sys.argv.index("--")+1:]))
