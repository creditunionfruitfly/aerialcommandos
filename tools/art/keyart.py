"""Photograph the same helmet and airframe as the game, with Cycles guard hairs."""
import argparse
import json
from math import sin, cos, pi, tau, radians
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import bpy
from mathutils import Euler
from mesh import ROOT, TEMP, Mesh, V, X,Y,Z, reset, rot, skeleton, sidecar, focus
import sunset
import build, groom, head, materials, pilot, review, tangent

ART=json.loads((ROOT/"data/art/key-art.json").read_text())
TITLE=ART["title"]


def output(name,publish):
    path=(ROOT/"art/review" if publish else TEMP)/f"{name}.png"
    path.parent.mkdir(parents=True,exist_ok=True)
    review.render(path)
    if publish:
        sidecar(path,"Original Cycles render from the Tangent and Commando sources via tools/art/keyart.py")
    return path


def icon(width,spp,publish):
    reset()
    materials.library()
    bones={"root":(None,(0,0,0)),"neck":("root",(0,0,-.21))}
    bones.update(head.head_bones((0,0,0)))
    rig=skeleton("Commando",bones)
    helmet=Mesh("Commando.Helmet")
    pilot.helmet(helmet,(0,0,0),hero=True,stowed=True)
    helmet.build(rig)
    face=head.add_face(rig,(0,0,0),helmet=True,dense=True,animate=False)
    groom.plant(rig,face,(0,0,0),density=1.7)
    face.data.shape_keys.key_blocks["mouthSmileRight"].value=.441
    face.data.shape_keys.key_blocks["mouthClose"].value=.29
    settings=ART["icon"]
    scene=review.settings(width,width,spp)
    scene.render.film_transparent=True
    scene.render.image_settings.color_mode="RGBA"
    camera=review.camera(*settings["camera"])
    bpy.context.view_layer.update()
    # Optical centring of the portrait includes the flexible hose and whiskers.
    graph=bpy.context.evaluated_depsgraph_get()
    inverse=camera.matrix_world.inverted()
    bounds=[]
    for ob in scene.objects:
        if ob.type!="MESH":
            continue
        placed=ob.evaluated_get(graph)
        matrix=inverse@placed.matrix_world
        for v in placed.data.vertices:
            p=matrix@v.co
            bounds.append((p.x/-p.z,p.y/-p.z))
    xs,ys=zip(*bounds)
    factor=.912/max(max(xs)-min(xs),max(ys)-min(ys))
    camera.data.lens=36*factor
    camera.data.shift_x=(min(xs)+max(xs))*.5*factor
    camera.data.shift_y=(min(ys)+max(ys))*.5*factor
    review.world(*settings["world"])
    for key,layout in settings["lamps"].items():
        light=review.area(key,*layout)
        if key=="edge":
            light.data.shape="RECTANGLE"
            light.data.size_y=.25
    output("commando-icon",publish)


def flight_camera(layout):
    origin,target,lens,bank=layout
    camera=review.camera(origin,target,lens)
    camera.rotation_euler.rotate_axis('Z',radians(bank))
    w,h=TITLE["format"]
    camera.data.shift_x=.5-TITLE["centre"][0]
    camera.data.shift_y=(TITLE["centre"][1]-.5)*h/w
    bpy.context.view_layer.update()
    return camera


def title(width,spp,views,publish):
    rig=build.aircraft(hero=True)
    scene=review.settings(width,round(width*9/16),spp)
    scene.cycles.use_adaptive_sampling=True
    scene.cycles.adaptive_threshold=.041
    rig.animation_data_clear()
    rig.pose.bones['gear'].scale=(.001,)*3
    rig.pose.bones['head'].rotation_euler=(.061,.192,.052)
    bpy.data.objects["Tangent.Face"].data.shape_keys.key_blocks["mouthSmileLeft"].value=.47
    bpy.data.objects["Tangent.Face"].data.shape_keys.key_blocks["eyeSquintLeft"].value=.13
    for key in views:
        camera=flight_camera(TITLE["cameras"][key])
        sunset.weather(camera)
        output("title" if publish else key,publish)
        bpy.data.objects.remove(camera,do_unlink=True)


def main(argv):
    p=argparse.ArgumentParser()
    p.add_argument("--icon",action="store_true")
    p.add_argument("--width",type=int,default=800)
    p.add_argument("--spp",type=int,default=8)
    p.add_argument("--publish",action="store_true")
    p.add_argument("--title",action="store_true")
    args=p.parse_args(argv)
    if args.icon:
        icon(1024 if args.publish else args.width,args.spp,args.publish)
    if args.title:
        title(TITLE["format"][0] if args.publish else args.width,TITLE["samples"] if args.publish else args.spp,["afterglow"],args.publish)


if __name__=='__main__':
    main(sys.argv[sys.argv.index("--")+1:])
