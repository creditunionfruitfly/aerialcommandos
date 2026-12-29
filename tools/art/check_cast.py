"""Exercise the saved rigs including the pressed paw and the moving groom."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import bpy
import numpy as np
from mathutils import Vector
from cast import A, pivots
from head import H


def sample_pose(scene,rig,body):
    rig.animation_data.action=bpy.data.actions[rig.name+'.walk']
    contacts=[]
    for i in range(A['motion']['walk']+1):
        scene.frame_set(i+1)
        values=[]
        for key in (("foot","hand") if body=="Quad" else ("foot",)):
            for side in ("L","R"):
                bone=rig.pose.bones[key+"_"+side]
                values.append(bone.head.z-bone.bone.head_local.z)
        contacts.append(values)
    floor=np.min(contacts,axis=1)
    worst=max(abs(floor))
    assert worst<.004,(rig.name,'support error (m)',worst,floor)
    assert min(np.max(contacts,axis=0))>.06,rig.name+' dragging a paw'
    return worst


def check_actor(scene):
    character,body=scene.name.split(".")
    rig=bpy.data.objects[scene.name]
    assert rig.type=='ARMATURE' and rig.name in bpy.data.collections
    assert (rig.location-Vector()).length<1.e-5
    for key,(parent,point) in pivots(body,character).items():
        bone=rig.data.bones[key]
        assert (Vector(point)-bone.head_local).length<1.e-5,(key,'pivot moved')
        if parent:
            assert bone.parent.name==parent
    assert rig.animation_data.action.name==scene.name+'.idle'
    for key in ("idle","walk","soak" if body=="Quad" else "salute"):
        action=bpy.data.actions[scene.name+"."+key]
        assert action.frame_range[:]==(1,A["motion"][key]+1)
    face=bpy.data.objects[scene.name+".Face"]
    keys=face.data.shape_keys.key_blocks
    assert len(keys)==1+len(H['face'])+len(H['visemes'])+len(H['special'])
    reference=np.empty((len(face.data.vertices),3),np.float32)
    keys["Basis"].data.foreach_get("co",reference.ravel())
    for name in H['face']+["viseme_"+k for k in H['visemes']]+H['special']:
        assert keys[name].value==0
        test=np.empty_like(reference)
        keys[name].data.foreach_get("co",test.ravel())
        assert np.isfinite(test).all()
        assert np.max(abs(test-reference))>.0002,(scene.name,"empty shape",name)
    for mesh in scene.objects:
        if mesh.type!="MESH":
            continue
        assert mesh.parent==rig and mesh.data.uv_layers
        for v in mesh.data.vertices:
            assert abs(sum(w.weight for w in v.groups)-1)<.0001,(mesh.name,'unweighted',v.index)
    coats=[o for o in scene.objects if o.type=="CURVES"]
    assert len(coats)>=2
    for coat in coats:
        assert coat.modifiers.get("Follow the skin") and coat.data.attributes.get("radius")
    scene.frame_set(1)
    def groom():
        graph=bpy.context.evaluated_depsgraph_get()
        hair=bpy.data.objects[scene.name+".Fur.face.head"].evaluated_get(graph).data
        values=np.empty((len(hair.position_data),3),dtype=np.float32)
        hair.position_data.foreach_get("vector",values.ravel())
        return values
    before=groom()
    keys["cheeks_full"].value=1
    bpy.context.view_layer.update()
    after=groom()
    keys["cheeks_full"].value=0
    assert np.max(abs(after-before))>.02,scene.name+' detached groom'
    contact=sample_pose(scene,rig,body)
    print(rig.name, len(keys)-1, "morphs", sum(len(o.data.curves) for o in coats),
          "strands, worst foot contact",round(contact*1000,2),"mm")


assert len(bpy.data.scenes)==4
for scene in bpy.data.scenes:
    bpy.context.window.scene=scene
    check_actor(scene)
assert all(im.packed_file for im in bpy.data.images if im.name not in ("Render Result","Viewer Node"))
