"""Exercise the extra flight bodies at the game controller's angular stops."""
from collections import defaultdict
from itertools import combinations,product
from math import radians
from pathlib import Path
import sys
import json

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import bpy
from mathutils.bvhtree import BVHTree
import numpy as np
from mesh import ROOT,X,Y,rot
from airframes import DESIGNS,stations

read=lambda path:json.loads((ROOT/"data"/path).read_text())
STOPS=read("flight/handling.json")
RIG=read("art/rig.json")
FIT=read("art/fit.json")["limits"]
plane=bpy.data.objects["Tangent"]
shell=bpy.data.objects["Tangent.Airframe"]
plan=next(d for d in DESIGNS.values() if isinstance(d,dict) and d["name"]==plane["airframe"])
plane.animation_data_clear()
bones=plane.pose.bones
pylons=[name for name,_,_ in stations(plan)]
controls=["airbrake","nozzle"]+[f"{name}_{side}" for name in ("elevon","flap","rudder") for side in ("L","R")]
if len(plan["engines"])==2:
    controls.append("nozzle_R")


def sections():
    """Read each triangle's exported actuator from the actual rigid vertex groups."""
    material=defaultdict(list)
    shell.data.calc_loop_triangles()
    assignment=[shell.vertex_groups[v.groups[0].group].name for v in shell.data.vertices]
    for triangle in shell.data.loop_triangles:
        a,b,c=triangle.vertices
        key=assignment[a]
        assert key==assignment[b]==assignment[c],("Split binding",triangle.index)
        material[key].append((a,b,c))
    result={}
    for name in [*controls,*pylons,"gear"]:
        assert name in material,("Unweighted actuator",name)
        ids,local=np.unique(material[name],return_inverse=True)
        result[name]=ids,local.reshape(-1,3)
    return result


def pose(roll,pitch,yaw):
    def turn(name,axis,angle):
        bone=bones[name]
        bone.rotation_mode="QUATERNION"
        bone.rotation_quaternion=rot(axis,radians(angle))
    for sign,s in ((1,"L"),(-1,"R")):
        turn("elevon_"+s,X,pitch*STOPS["elevator_deg"]+sign*roll*STOPS["aileron_deg"])
        turn("rudder_"+s,Y,yaw*STOPS["rudder_deg"])
        turn("flap_"+s,X,RIG["flap_deg"] if yaw>0 else 0)
    turn("airbrake",X,-RIG["brake_deg"] if yaw>0 else 0)
    for key in ("nozzle","nozzle_R"):
        if key in bones:
            bones[key].scale=(RIG["nozzle_min"] if yaw>0 else 1,)*3
    bpy.context.view_layer.update()
    obj=shell.evaluated_get(bpy.context.evaluated_depsgraph_get())
    points=np.empty((len(obj.data.vertices),3),dtype=np.float32)
    obj.data.vertices.foreach_get("co",points.ravel())
    return points


def inspect():
    ranges=sections()
    home=pose(0,0,0)
    floor=plan["gear_ground"]
    assert abs(np.min(home[:,2])-floor)<FIT["bind_m"],"Wheel contact changed"
    assert abs(np.min(home[ranges["gear"][0],2])-floor)<FIT["bind_m"],"Wheels off the ground"
    moved=set()
    for command in [(0,0,0),*product((-1,1),repeat=3)]:
        points=pose(*command)
        assert len(points)==len(home) and np.isfinite(points).all()
        trees={}
        for name in controls+pylons:
            ids,tris=ranges[name]
            data=points[ids]
            moved_here=np.max(np.abs(data-home[ids]))>FIT["bind_m"]
            if moved_here:
                moved.add(name)
            assert not moved_here or name in controls,("Store drift",name,command)
            assert np.min(data[:,2])>floor,("Ground contact",name,command)
            trees[name]=BVHTree.FromPolygons(data,tris,all_triangles=True)
        for a,b in combinations(trees,2):
            hits=trees[a].overlap(trees[b])
            assert not hits,("Collision",command,a,b,hits[:4])
    assert moved==set(controls),("Stationary surfaces",set(controls)-moved)
    print(plan["name"],len(moved),"actuators and",len(pylons),"loaded stations clear at nine poses")


if __name__=="__main__":
    inspect()
