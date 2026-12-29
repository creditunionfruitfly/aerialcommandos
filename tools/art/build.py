"""Build the rigged flight asset and the Cycles cast with Blender's own Python."""
import argparse
from pathlib import Path
import shutil
import sys

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import bpy
import head
import groom
import materials
import mesh
import pilot
import review
import tangent
import share_views


def aircraft(hero=False):
    mesh.reset()
    mesh.Mesh.tip_spacing=.002 if hero else head.H["flight"]["tip_spacing"]
    bpy.context.scene.collection.children.link(bpy.data.collections.new("Tangent"))
    bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection.children["Tangent"]
    finish=None
    if hero:
        materials.library()
    else:
        import flight_finish as finish
        mesh.DESIGN["palette"]["Tongue"]=head.H["flight"]["tongue"]
        finish.library()
    bones = tangent.airframe_bones()
    bones.update(pilot.rider_bones())
    rig=mesh.skeleton("Tangent",bones)
    jet=tangent.airframe(finish).build(rig)
    body=pilot.pilot(bones,hero,finish).build(rig)
    mask=head.add_face(rig,pilot.HEAD,dense=hero,animate=False)
    mask.name="Tangent.Face"
    if hero:
        groom.plant(rig,mask,pilot.HEAD)
    else:
        mask["groom"]="Card field baked into the continuous muzzle, cheek and throat surfaces"
    rig['notes']="World metres. Nose +Y. The game drives controls in pose space, which coincides with exported axes."
    bpy.context.scene.frame_end=121
    for frame, pitch, yaw, tilt, lean in ((1,0,0,0,0),(21,.012,.033,.01,.003),
                                          (52,.04,-.074,-.02,.007),(81,-.012,-.036,.023,.003),
                                          (108,.013,.005,.009,.001),(121,0,0,0,0)):
        mesh.pose(rig,"head",frame,(pitch,yaw,tilt))
        mesh.pose(rig,"spine",frame,offset=(0,lean,0))
    rig.animation_data.action.name="idle"
    bpy.context.scene.frame_set(1)
    return rig


def publish(first=False):
    glb = mesh.TEMP/"tangent.glb"
    mesh.export_glb(glb)
    share_views.pack(glb)
    print("Flight geometry",sum(len(o.data.vertices) for o in bpy.data.objects if o.type=="MESH"))
    if first:
        mesh.save("art/jets/tangent.blend")
        mesh.sidecar("art/jets/tangent.blend","Original flight assembly from tools/art/build.py. See data/art/design.json")
        shutil.copyfile(glb,mesh.ROOT/'art/export/tangent.glb')
        mesh.sidecar("art/export/tangent.glb","Original export from art/jets/tangent.blend via tools/art/build.py")


def main(argv):
    parser=argparse.ArgumentParser()
    parser.add_argument("--publish",action="store_true",help="Write the source and the GLB for pnpm art")
    parser.add_argument("--hero",action="store_true",help="Use the high-detail render mesh")
    parser.add_argument("--preview",nargs="*",default=[])
    parser.add_argument("--width",type=int,default=920)
    parser.add_argument("--spp",type=int,default=8)
    args=parser.parse_args(argv)
    aircraft(args.hero)
    if not args.hero:
        publish(args.publish)
    if args.preview:
        review.previews(args.preview,width=args.width,spp=args.spp)


if __name__=="__main__":
    main(sys.argv[sys.argv.index("--")+1:])
