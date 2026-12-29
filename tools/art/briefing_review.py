"""Inspect the runtime cages at the three briefing camera marks."""
from pathlib import Path
import argparse
from math import radians
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import bpy
import mesh,review
import officer
from mesh import V,X,Y,Z,rot

SETUP=officer.BRIEF


def local(position):
    x,y,z=position
    return V((x,-z,y))


def actor_shot(name,when):
    p=SETUP["actor"]
    turn=rot(Z,-radians(p["yawDeg"]))
    at=local(p["position"])
    _,eye,look=SETUP["cameras"][name][when]
    return turn@(local(eye)-at),turn@(local(look)-at),SETUP["markers"][name][2]


def lights(scene):
    review.world("bdc8de",.731)
    scene.cycles.max_bounces=3
    review.area("Ramp",(15,18,23),3.763,"ffebc6",.079,sun=True)
    review.area("Reflected apron",(.36,5.731,-.132),175,"ffceae",4,(0,0,1.1))
    review.area("Horizon",(-6.133,-3.441,5.261),746,"afd7ff",3.37,(0,0,1.1))


def pose(rig,face,pilot,jaw=0,head=0,aa=0,cheek=0,smile=0):
    # Runtime adds pitch first and then yaw in the moving head's frame.
    jaw_bone=rig.pose.bones["jaw"]
    jaw_bone.rotation_mode="QUATERNION"
    jaw_bone.rotation_quaternion=rot(X,-radians(jaw))
    if pilot:
        yaw=SETUP["stress"]["look_degrees"]*head/SETUP["stress"]["poses"]["snap"][1]
        skull=rig.pose.bones["head"]
        skull.rotation_mode="QUATERNION"
        skull.rotation_quaternion=rot(X,radians(head))@rot(Y,radians(yaw))
    blocks=face.data.shape_keys.key_blocks
    blocks["viseme_aa"].value=aa
    blocks["cheeks_full"].value=cheek
    for side in ("Left","Right"):
        blocks["mouthSmile"+side].value=smile
    bpy.context.view_layer.update()


def inspect(args):
    officer_view=args.subject=="officer"
    if officer_view:
        rig=officer.build()
        face=bpy.data.objects["Marmalade.Face"]
    else:
        import build
        rig=build.aircraft()
        face=bpy.data.objects["Tangent.Face"]
    scene=review.settings(args.width,round(args.width*9/16),args.samples)
    lights(scene)
    scene.frame_set(1)
    folder=mesh.TEMP/args.folder
    folder.mkdir(exist_ok=True,parents=True)
    def picture(name,params,jaw=0,head=0,aa=0,cheek=0,smile=0):
        if args.only and name not in args.only:
            return
        camera=review.camera(*params)
        pose(rig,face,not officer_view,jaw,head,aa,cheek,smile)
        print(name,"jaw",jaw,"head",head,"aa",aa,"cheeks",cheek,flush=True)
        bpy.context.view_layer.update()
        review.render(folder/(name+".png"))
        bpy.data.objects.remove(camera,do_unlink=True)
    if officer_view:
        picture("question",actor_shot("B01_Step",-1))
        rig.animation_data.action=bpy.data.actions["salute"]
        for f in (10,15,18,22,33,57):
            scene.frame_set(f)
            print("Salute",f,*(name+str(tuple(round(v,3) for v in rig.pose.bones[name].head))
                               for name in ("hand_R","finger_2_R","eye_R")),flush=True)
            if f in (15,18,33):
                picture("salute"+str(f),actor_shot("B03_Name",-1),8,0,.817)
    else:
        _,eye,aim=SETUP["cameras"]["B02_Call"][0]
        params=(local(eye),local(aim),SETUP["markers"]["B02_Call"][2])
        rig.animation_data_clear()
        picture("neutral",params)
        for name,offsets in SETUP["stress"]["poses"].items():
            picture(name,params,*offsets)
        picture("profile",((1.021,2.677,1.18),(0,2.424,1.109),46),
                *SETUP["stress"]["poses"]["speak"])


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("subject",choices=("officer","pilot"))
    parser.add_argument("--folder",default="briefing-review")
    parser.add_argument("--width",type=int,default=640)
    parser.add_argument("--samples",type=int,default=4)
    parser.add_argument("--only",nargs="*")
    inspect(parser.parse_args(sys.argv[sys.argv.index("--")+1:]))
