"""Export the same Marmalade pose and face controls with a lighter runtime cage."""
from pathlib import Path
import argparse
import json
import sys
from math import sin,cos,tau,sqrt,pi
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import bpy
import numpy as np
import cast
import materials
import mesh
import head
import review
import share_views
from mesh import V,X,Y,Z,rot
from mathutils import Matrix

BRIEF=json.loads((mesh.ROOT/"data/art/briefing.json").read_text())
SIZE=BRIEF["marmalade"]


class Uniform(mesh.Mesh):
    """Retain each ribbon, boot lace and insignia, sampling round hardware more sparsely."""
    def box(self,mat,center,size,bevel=0,**args):
        rounded=bevel if min(size)>SIZE["bevel_cutoff"] else 0
        return super().box(mat,center,size,bevel=rounded,**args)

    def rows(self,mat,rows,**args):
        if "bones" in args and len(rows[0])==22:
            rows=[row[::2] for row in rows]
        return super().rows(mat,rows,**args)

    def oval(self,mat,center,radii,n=14,m=9,**args):
        if self.name.endswith(".Neck"):
            # Keep the ruff tucked inside the back of the collar. A curved,
            # fur-mapped surface here blends into the head's moving dewlap.
            profile=[]
            for h,width,r in mesh.samples(SIZE["ruff"],2):
                ring=[]
                for i in range(24):
                    a=i*tau/24
                    t=.011*cos(7*a+h*21)+.019*sin(3*a-h*16)
                    ring.append((width*cos(a)*(1+t),r*sin(a)*(1+t)-.016,
                                 h+.0021*sin(6*a+h*41)))
                profile.append(ring)
            return self.rows("Scruff",profile,caps=True)
        if self.bone.startswith("hand_") and mat=="Soot":
            mat="Scruff"
        quality=SIZE["boots"] if max(radii)>=.081 else SIZE["limbs"]
        return super().oval(mat,center,radii,min(n,quality),min(m,max(5,quality//2)),**args)

    def ring(self,mat,center,axis,r,wire,n=20,k=6):
        return super().ring(mat,center,axis,r,wire,min(n,SIZE["hardware"]),min(k,5))

    def tube(self,mat,start,end,r,n=10,**args):
        return super().tube(mat,start,end,r,min(n,SIZE["hardware"]),**args)

    def line(self,mat,points,radius,n=6,steps=1,**args):
        if self.bone.startswith("finger_") and mat=="Tanned":
            mat="Scruff"
        if self.bone.startswith("hand_") and mat=="Soot":
            mat="Scruff"
            self.oval(mat,points[-1],(.017,.017,.018),10,6)
            self.oval("Nose",points[-1]+V((0,.007,-.007)),(.011,.012,.014),9,5)
        return super().line(mat,points,radius,min(n,6),steps=min(steps,2),**args)


def salute(rig,frame,t):
    """Solve the elbow from a wrist arc. Keep the palm flat on the rising beat."""
    joints=[rig.pose.bones[n+"_R"] for n in ("upperarm","forearm","hand")]
    start,base,end=[b.bone.head_local for b in joints]
    a=(base-start).length
    b=(end-base).length
    wrist=end.lerp(V(SIZE["forehead"]),t)+V(SIZE["reach"])*sin(pi*t)
    delta=wrist-start
    d=min(delta.length,a+b-.001)
    axis=delta.normalized()
    depth=(a*a-b*b+d*d)/(2*d)
    pole=base.lerp(V(SIZE["shoulder_guide"]),min(t*2,1))-start
    elbow=start+axis*depth+(pole-axis*pole.dot(axis)).normalized()*sqrt(max(0,a*a-depth**2))
    z=-V(SIZE["hand_axis"]).normalized()
    x=V(SIZE["hand_flat"]).cross(z).normalized()
    palm=Matrix((x,z.cross(x),z)).transposed().to_quaternion()
    goals=[(base-start).rotation_difference(elbow-start),
           (end-base).rotation_difference(wrist-elbow),rot(X,0).slerp(palm,t)]
    world=rot(X,0)
    for joint,desired in zip(joints,goals):
        basis=joint.bone.matrix_local.to_quaternion()
        q=basis.inverted()@world.inverted()@desired@basis
        joint.rotation_mode="XYZ"
        joint.rotation_euler=q.to_euler("XYZ",joint.rotation_euler.copy())
        joint.keyframe_insert("rotation_euler",frame=frame)
        world=desired


def build():
    mesh.reset()
    mesh.Mesh.tip_spacing=head.H["flight"]["tip_spacing"]
    head.H["flight"].update(sections=SIZE["head_sections"],stations=SIZE["head_stations"],
                            whiskers=SIZE["whiskers"])
    head.H["maps"]["flight"]=SIZE["camera_maps"]
    # Small fittings use the same measured colour and roughness as the
    # aircraft hardware. Keep maps only for the coat and printed fatigues.
    for name,parameters in mesh.DESIGN["palette"].items():
        if len(parameters)>3 and parameters[3] in ("skin","forged","hide","cloth","pelt"):
            del parameters[3:]
    mesh.DESIGN["palette"]["Scruff"][2]=SIZE["ruff_roughness"]
    materials.library()
    name="Marmalade"
    body="Biped"
    rig=mesh.skeleton(name,cast.pivots(body,name))
    cast.uniform(rig,name,Uniform)
    dims=cast.A[body]
    face=head.add_face(rig,dims["head"],name,helmet=False,scale=dims["scale"],dense=False,
                       animate=False,flight_cage=True)
    # Quantise imperceptible deltas to the exact basis value.
    # Different float32 rounding before / after the body offset otherwise
    # marks every stationary vertex as part of a sparse expression.
    basis=np.empty((len(face.data.vertices),3),dtype=np.float32)
    keys=face.data.shape_keys.key_blocks
    keys["Basis"].data.foreach_get("co",basis.ravel())
    coords=np.empty_like(basis)
    for shape in list(keys)[1:]:
        shape.data.foreach_get("co",coords.ravel())
        stationary=np.max(np.abs(coords-basis),axis=1)<SIZE["minimum_shape_m"]
        coords[stationary]=basis[stationary]
        shape.data.foreach_set("co",coords.ravel())
    face.name=name+".Face"
    face.data.name=face.name
    for clip in ("walk","salute","idle"):
        action=cast.motion(rig,clip,body,salute)
        action.name=clip
        # Blender sources start at one. A runtime clip must begin at t=0.
        for layer in action.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for curve in bag.fcurves:
                        for key in curve.keyframe_points:
                            key.co_ui.x-=1
    bpy.context.scene.frame_start=0
    bpy.context.scene.frame_end=cast.A["motion"]["idle"]
    bpy.context.scene.frame_set(0)
    return rig


def inspect():
    scene=review.settings(768,624,6)
    review.world("9ebac9",.63)
    for key,layout in review.LOOK["stage"].items():
        review.area(key,*layout)
    lens=review.camera((.913,1.821,1.134),(0,.083,1.035),58)
    review.render(mesh.TEMP/"colonel.png")
    bpy.data.objects.remove(lens,do_unlink=True)


def main(args):
    rig=build()
    path=mesh.TEMP/"marmalade.glb"
    mesh.export_glb(path,start=0)
    share_views.pack(path)
    print("Marmalade",len(rig.data.bones),"controls",path.stat().st_size,"bytes",flush=True)
    if args.preview:
        inspect()
    if args.publish:
        if path.stat().st_size>SIZE["transfer_bytes"]:
            raise ValueError("Marmalade is above the transfer target")
        target="art/export/marmalade.glb"
        (mesh.ROOT/target).write_bytes(path.read_bytes())
        mesh.sidecar(target,"Original upright Colonel from tools/art/officer.py using the cast.blend design cage")


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--publish",action="store_true")
    parser.add_argument("--preview",action="store_true")
    main(parser.parse_args(sys.argv[sys.argv.index("--")+1:]))
