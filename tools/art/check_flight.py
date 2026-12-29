"""Exercise the seated rig in Blender, including motion and all facial extremes."""
from pathlib import Path
import json
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import briefing_review
import lookbook


ROOT=Path(__file__).resolve().parents[2]
FIT=json.loads((ROOT/"data/art/fit.json").read_text())
SCENE=bpy.context.scene
PILOT=bpy.data.objects['Tangent.Commando']
MASK=bpy.data.objects['Tangent.Face']
RIG=bpy.data.objects['Tangent']


def coordinates(vertices):
    positions=np.empty((len(vertices),3),np.float32)
    vertices.foreach_get("co",positions.ravel())
    return positions


def triangles(data):
    data.calc_loop_triangles()
    return np.array([triangle.vertices[:] for triangle in data.loop_triangles],dtype=np.int32)


def check_poses():
    tris=triangles(MASK.data)
    keys=MASK.data.shape_keys.key_blocks
    basis=coordinates(keys["Basis"].data)
    minimum=1
    def normals(vertices):
        p,q,r=vertices[tris].transpose((1,0,2))
        return np.cross(q-p,r-p)
    for k in keys:
        goal=coordinates(k.data)
        assert np.isfinite(goal).all()
        for weight in (.25,.5,.75,1):
            points=basis+(goal-basis)*weight
            n=normals(points)
            area=np.linalg.norm(n,axis=-1)
            assert area.min()>FIT["limits"]["minimum_double_area_m2"],(k.name,weight,float(area.min()))
            minimum=min(float(area.min()),minimum)
    print(len(keys)-1,"expressions, minimum nonzero double area",minimum)


def check_weights():
    for ob in SCENE.objects:
        if ob.type!="MESH": continue
        assert ob.parent==RIG
        assert "Groom" not in ob.name
        for v in ob.data.vertices:
            assert len(v.groups)==1 and v.groups[0].weight==1,(ob.name,v.index)
            assert ob.vertex_groups[v.groups[0].group].name in RIG.data.bones
    print("All flight vertices rigidly weighted to valid joints")


def check_liner():
    # Look from below the visor through the gap between brow and helmet.
    # The first hit must be the visible side of the closed leather liner.
    data=PILOT.data
    geom=BVHTree.FromPolygons([v.co for v in data.vertices],triangles(data),all_triangles=True)
    pivot=RIG.data.bones['head'].head_local
    rays=0
    for side in (-1,0,1):
        origin=pivot+Vector((.175*side,.839,-.172))
        for x in np.linspace(-.092,.092,17):
            for z in (.141,.15,.158):
                target=pivot+Vector((x,.108,z))
                direction=(target-origin).normalized()
                hit,normal,_,depth=geom.ray_cast(origin,direction,1.135)
                assert hit is not None,(side,x,z,"hole above the brow")
                assert normal.dot(direction)<0,(side,x,z,"culled interior")
                rays+=1
    print(rays,"visor rays hit outward-facing surfaces")


def check_idle():
    sample=range(1,122,3)
    ages=[]
    for f in sample:
        SCENE.frame_set(f)
        graph=bpy.context.evaluated_depsgraph_get()
        for obj in (PILOT,MASK):
            posed=obj.evaluated_get(graph)
            points=coordinates(posed.data.vertices)
            assert np.isfinite(points).all()
            ages.append(abs(points).max())
    assert max(ages)<4
    print(len(sample),"finite idle poses")


def check_print():
    action=RIG.animation_data.action
    action.use_fake_user=True
    pivot=Vector(lookbook.R["hinge"])
    seen=[]
    for name,mark in lookbook.LOOK["positions"].items():
        g=mark.get("gesture")
        if not g or g["seconds"] not in lookbook.LOOK["print"]["audit"]:
            continue
        props=lookbook.gesture(RIG,mark,action)
        cam=lookbook.briefing_camera(mark)
        assert lookbook.stamp_visibility(name,cam),name
        center=RIG.pose.bones["cap"].matrix_basis@pivot
        assert (center-pivot).length<FIT["limits"]["bind_m"],(name,"floating lid")
        seen.append(g["seconds"])
        if props:
            bpy.data.objects.remove(props,do_unlink=True)
        bpy.data.objects.remove(cam,do_unlink=True)
    assert seen==lookbook.LOOK["print"]["audit"]


def check_jaw():
    """Ensure the moving hinge is opaque from both sides throughout each take."""
    stress=briefing_review.SETUP["stress"]
    test=stress["hinge_rays"]
    tris=triangles(MASK.data)
    SCENE.frame_set(1)
    RIG.animation_data_clear()
    head=RIG.pose.bones["head"]
    x=test["outer_x"]
    rays=0
    for name,pose in stress["poses"].items():
        for t in (0,.25,.5,.75,1):
            briefing_review.pose(RIG,MASK,True,*(v*t for v in pose))
            mesh=MASK.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
            points=coordinates(mesh.vertices)
            assert np.isfinite(points).all()
            p,q,r=points[tris].transpose((1,0,2))
            areas=np.linalg.norm(np.cross(q-p,r-p),axis=-1)
            assert areas.min()>FIT["limits"]["minimum_double_area_m2"],(name,t,float(areas.min()))
            geom=BVHTree.FromPolygons(points,tris,all_triangles=True)
            posed=head.matrix@head.bone.matrix_local.inverted()
            for side in (-1,1):
                direction=posed.to_3x3()@Vector((-side,0,0))
                for y in test["advance"]:
                    for z in np.linspace(*test["height"]):
                        origin=posed@(head.bone.head_local+Vector((side*x,y,z)))
                        hit,normal,_,_=geom.ray_cast(origin,direction,x)
                        assert hit is not None,(name,t,side,y,z,"hole at hinge")
                        assert normal.dot(direction)<0,(name,t,side,y,z,"culled hinge")
                        rays+=1
    print(rays,"jaw rays hit outward-facing surfaces across all briefing poses")


check_weights()
check_poses()
check_liner()
check_idle()
check_print()
check_jaw()
