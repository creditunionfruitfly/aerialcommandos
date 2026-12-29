"""Intersect posed cockpit triangles with the default and wide near frusta."""
from pathlib import Path
import sys
from math import radians, sin, tan

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mesh import X,Y,Z,rot
import lookbook

LOOK=lookbook.LOOK
R=LOOK["rig"]
TEST=LOOK["coverage"]
RIG=bpy.data.objects["Tangent"]
VIEW=bpy.context.scene
ACTION=RIG.animation_data.action
ACTION.use_fake_user=True


class Frustum:
    """In camera metres, intersect against all six boundaries of the near volume."""
    def __init__(self,key,wide=False,lean=0,eye=None,depth=None):
        base,aim,vertical=LOOK[key]
        eye=list(eye or base)
        eye[1]+=lean
        self.name=key+(" wide" if wide else "")+(f" {lean:+.3f}" if lean else "")
        self.origin=lookbook.position(eye)
        z=(lookbook.position(aim)-self.origin).normalized()
        x=z.cross(Z).normalized()
        y=x.cross(z)
        self.axes=np.array([x,y,z],np.float32).T
        self.origin=np.array(self.origin,np.float32)
        self.d=depth or LOOK["near"]+TEST["guard_m"]
        v=tan(radians(TEST["widest_deg"] if wide else vertical)/2)
        u=v*LOOK["size"][0]/LOOK["size"][1]
        self.planes=np.array([[0,0,-1],[1,0,u],[-1,0,u],[0,1,v],[0,-1,v],[0,0,1]],np.float32).T
        self.bias=np.array([self.d,0,0,0,0,0],np.float32)
        self.bad=0
        self.part=None
        self.worst=self.d

    @staticmethod
    def intersect(values):
        # Clip the triangle in signed-distance space. All six fields are
        # linear, so endpoints suffice to classify each successive edge.
        for i in range(6):
            keep=values[:,i]>=0
            if keep.all():
                continue
            if not keep.any():
                return None
            result=[]
            for j,b in enumerate(values):
                if keep[j-1] != keep[j]:
                    a=values[j-1]
                    result.append(a+(b-a)*(a[i]/(a[i]-b[i])))
                if keep[j]:
                    result.append(b)
            values=np.array(result)
        return values[:,5].min()

    def inspect(self,mark,points,mesh):
        rays=(points-self.origin)@self.axes
        d=rays@self.planes+self.bias
        keep=mesh.triangles[np.any(d[:,0][mesh.triangles]>=0,axis=1)]
        if not len(keep):
            return
        # A trivial reject on each side removes most of the chair, helmet
        # and coaming before clipping the few triangles crossing a corner.
        distances=d[keep]
        keep_mask=(distances.max(axis=1)>=0).all(axis=1)
        for tri,ds in zip(keep[keep_mask],distances[keep_mask]):
            content=self.intersect(ds)
            if content is None:
                continue
            self.bad+=1
            if content<self.worst:
                self.worst=content
                self.part=f"{mesh.ob.name} {mark}"


class Body:
    def __init__(self,name):
        self.ob=bpy.data.objects[name]
        data=self.ob.data
        data.calc_loop_triangles()
        self.triangles=np.array([t.vertices[:] for t in data.loop_triangles],np.int32)
        self.glass=None
        if name=="Tangent.Airframe":
            # The engine draws only the outward side. Observe its inside
            # through the glass, but check all opaque bars and instrument caps.
            glass=next(i for i,m in enumerate(data.materials) if m.name=="Canopy")
            transparent=np.array([t.material_index==glass for t in data.loop_triangles])
            self.glass=self.triangles[transparent]
            self.triangles=self.triangles[~transparent]
        self.points=np.empty((len(data.vertices),3),np.float32)

    def inspect(self,mark,graph,lenses):
        posed=self.ob.evaluated_get(graph)
        posed.data.vertices.foreach_get("co",self.points.ravel())
        assert np.isfinite(self.points).all(),self.ob.name
        if self.glass is not None:
            canopy=BVHTree.FromPolygons(self.points,self.glass,all_triangles=True)
            for lens in lenses:
                position=Vector(lens.origin)
                hit,normal,_,margin=canopy.find_nearest(position)
                print(lens.name,'canopy margin',round(margin,5))
                assert (position-hit).dot(normal)<0 and margin>TEST['canopy_margin_m']
        for lens in lenses:
            lens.inspect(mark,self.points,self)


def reset():
    for bone in RIG.pose.bones:
        bone.matrix_basis=Matrix.Identity(4)
    RIG.pose.bones["head"].rotation_mode="XYZ"
    RIG.animation_data_create()
    RIG.animation_data.action=ACTION


def main():
    lenses=[Frustum("pilot"),Frustum("shoulder")]
    for sign in (0,-1,1):
        lenses.append(Frustum("shoulder",True,sign*TEST["lean_m"]))
    Body("Tangent.Airframe").inspect("fixed",bpy.context.evaluated_depsgraph_get(),lenses)
    parts=[Body("Tangent.Commando"),Body("Tangent.Face")]
    def check(mark):
        graph=bpy.context.evaluated_depsgraph_get()
        for part in parts:
            part.inspect(mark,graph,lenses)
    total=0
    for f in range(1,R["idle_frames"]+1,TEST["idle_step"]):
        reset()
        VIEW.frame_set(f)
        skull=RIG.pose.bones["head"]
        pitch=skull.matrix_basis.to_quaternion()
        RIG.animation_data_clear()
        t=(f-1)/lookbook.STAGE["fps"]
        pitch=pitch@rot(X,radians(R["nod_deg"])*sin(t*R["breaths_rad_s"]))
        pitch=pitch@rot(Y,radians(R["scan_deg"])*sin(t*R["scan_rad_s"]))
        for bank in range(-180,181,TEST["bank_step_deg"]):
            lookbook.apply(skull,pitch@rot(Z,radians(bank)*TEST["look_bank"]))
            check((f,bank))
            total+=1
    # Idle and scan clocks have different periods. Cover both directions
    # of travel at either pitch extreme even if a single idle cycle misses them.
    for f in (1,31,61,91):
        reset()
        VIEW.frame_set(f)
        skull=RIG.pose.bones["head"]
        idle=skull.matrix_basis.to_quaternion()
        RIG.animation_data_clear()
        for pitch in (-R["nod_deg"],R["nod_deg"]):
            for yaw in (-R["scan_deg"],R["scan_deg"]):
                pose=idle@rot(X,radians(pitch))@rot(Y,radians(yaw))
                for bank in (-180,-90,0,90,180):
                    lookbook.apply(skull,pose@rot(Z,radians(bank)*TEST["look_bank"]))
                    check((f,pitch,yaw,bank))
                    total+=1
    for name,mark in LOOK["positions"].items():
        if not mark.get("gesture"):
            continue
        props=lookbook.gesture(RIG,mark,ACTION)
        check(name)
        total+=1
        if props:
            bpy.data.objects.remove(props,do_unlink=True)
    print(total,"poses checked")
    for lens in lenses:
        print(lens.name,lens.bad,"near-plane intersections, minimum clipped depth",lens.worst,lens.part)
    assert not any(l.bad for l in lenses), "Part of the flight rig enters the camera near volume"


if __name__=="__main__":
    main()
