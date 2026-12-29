"""Blender audit of contact at the towels and clearance between the bus rails."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
sys.path.insert(0,str(Path(__file__).resolve().parent))

from stage import *
import numpy as np
from mathutils.bvhtree import BVHTree


def vertices(obj,slots=None):
    mesh=obj.data
    xyz=np.empty(len(mesh.vertices)*3,dtype=np.float32)
    mesh.vertices.foreach_get("co",xyz)
    xyz=xyz.reshape(-1,3).astype(float)
    if slots is None:
        return xyz
    index={i for i,mat in enumerate(mesh.materials) if mat.name.split(".")[0] in slots}
    selected={j for p in mesh.polygons if p.material_index in index for j in p.vertices}
    return xyz[list(selected)]


def curves(obj):
    tracks={(c.data_path,c.array_index):c.evaluate for c in curve_points(obj)}
    def read(name,i,f):
        value=tracks.get((name,i))
        return value(f) if value else getattr(obj,name)[i]
    def xyz(name,f):
        return [read(name,i,f) for i in range(3)]
    def basis(f):
        p=np.array(xyz("location",f))
        q=np.array(Euler(xyz("rotation_euler",f)).to_matrix())
        return p,q*np.array(xyz("scale",f))
    return basis


def shirt(actor):
    return next(child for child in actor.children if child.name.startswith("Camp shirts"))


def touch(fruit,shirt,slots):
    points=vertices(fruit,{"Fruit"})
    cloth=vertices(shirt,slots)
    centers=(points.min(axis=0)+points.max(axis=0))*.5
    distance=np.linalg.norm(cloth[:,:2]-centers[:2],axis=1)
    center=cloth[distance<.034]
    if not len(center):
        raise AssertionError("Orange sits outside "+shirt.name)
    depth=center[:,2].max()-points[:,2].min()
    if not .004<depth<.052:
        raise AssertionError(f"Fruit overlaps {shirt.name} by {depth:.4f} m")
    return depth


def boundary():
    # Localized in the side-door opening. The near, central coach drives this check.
    coach=next(ob for ob in bpy.data.objects if ob.name.startswith("Citrus shuttle 1")
               and max(abs(x) for x in ob.location)<.01 and ob.get("from_frame")==1009)
    body=next(ob for ob in coach.children if ob.name.startswith("Orchard shuttle"))
    door=next(ob for ob in coach.children if ob.name.startswith("Concertina door"))
    steel=vertices(body,{"Rim"})
    x,y,z=steel.T
    rail=steel[(x>.812)&(y>2.158)&(y<3.473)&(z>.333)&(z<2.554)]
    folded=vertices(door)
    if len(rail)<10 or len(folded)<50:
        raise AssertionError("Expected two handrails and the folded door")
    # Bound the full X extents of each support, not just the sampled edge vertices.
    lower=rail[rail[:,1]<2.5]
    upper=rail[rail[:,1]>3.1]
    return (rail[:,0].min(),max(rail[:,0].max(),folded[:,0].max()),
            max(folded[:,1].max(),lower[:,1].max()),upper[:,1].min())


def distance(points,lo,hi,left,right):
    x,y,z=points.T
    dx=np.maximum(np.maximum(lo-x,x-hi),0)
    dy=np.minimum(y-left,right-y)
    # Negative clearance means intrusion into a side support.
    outside=np.hypot(dx,np.maximum(dy,0))
    return np.where(dx>0,outside,dy).min()


def verify():
    crew=[ob for ob in bpy.data.objects if ob.name.startswith("Student") and ob.parent is None
          and ob.get("from_frame")==1009]
    assert len(crew)==5,"Expected five students boarding"
    juice=next(ob for ob in bpy.data.objects if ob.name.startswith("One orange")
               and ob.get("from_frame")==1009)
    uniform=next(ob for ob in juice.parent.children if ob.name.startswith("Yuzu.Overalls"))
    overlaps=[touch(juice,uniform,{"Pale towel"})]
    clear=[]
    limits=boundary()
    for person in crew:
        body=shirt(person)
        overlaps.append(touch(body,body,{"Sun towel","Rose towel","Cotton","Pale towel"}))
        root=curves(person)
        pose=curves(body)
        paws=vertices(body,{"Nose","Soot"})
        hands=vertices(body)
        hands=hands[(hands[:,1]>.077)&(hands[:,2]<1.09)]
        parts=np.vstack([paws,hands])
        door_frames=0
        for f in range(1009,body["through_frame"]+1):
            t,m=root(f)
            if t[0]>1.86 or t[0]<.229:
                continue
            p,q=pose(f)
            world=(parts@q.T+p)@m.T+t
            gap=distance(world,*limits)
            clear.append((gap,person.name,f))
            door_frames+=1
        assert door_frames>20,person.name+" did not reach the door"
    mm,who,when=min(clear)
    print(f"Fruit rests {min(overlaps)*1000:.1f}–{max(overlaps)*1000:.1f} mm into six rolls")
    print(f"Closest coat or paw approach to door assembly: {mm*1000:.2f} mm at {who}, frame {when}")
    if mm<=0:
        raise AssertionError("Boarding clips the handrail or concertina door")


def grip(uniform):
    """Find four independent fingertip contacts during motion and at the reveal."""
    scene=bpy.context.scene
    first=uniform["from_frame"]
    frames=(1009,1251,1273,1392) if first==1009 else (1681,1861,1889,1903,1920)
    intersections=[]
    contacts=[]
    for f in frames:
        scene.frame_set(f)
        graph=bpy.context.evaluated_depsgraph_get()
        evaluated=uniform.evaluated_get(graph)
        mesh=evaluated.data
        materials={i for i,m in enumerate(mesh.materials) if m.name.split(".")[0] in {"Pale towel","Cotton"}}
        faces=[p.vertices[:] for p in mesh.polygons if p.material_index in materials]
        bv=BVHTree.FromPolygons([v.co for v in mesh.vertices],faces)
        fingers=[uniform.vertex_groups[f"finger_{i}_R"].index for i in range(1,5)]
        distances={k:[] for k in fingers}
        for v in mesh.vertices:
            finger=next((group.group for group in v.groups if group.group in fingers),None)
            if finger is not None:
                point,n,_,d=bv.find_nearest(v.co)
                distances[finger].append((-1 if (v.co-point).dot(n)<0 else 1)*d)
        closest=[min(abs(x) for x in values) for values in distances.values()]
        deepest=[min(values) for values in distances.values()]
        contacts.append(closest)
        intersections.append(deepest)
        print(f"Grip {f} closest mm",*(round(x*1000,2) for x in closest),
              "inside",*(round(x*1000,2) for x in deepest),flush=True)
    assert np.max(contacts)<.006,"A fingertip broke contact with the towel"


if __name__=="__main__":
    outfits=[ob for ob in bpy.data.objects if ob.name.startswith("Yuzu.Overalls")]
    if not outfits:
        raise RuntimeError("No dressed Yuzu in this scene")
    if any(ob.get("from_frame")==1009 for ob in outfits):
        verify()
    for outfit in outfits:
        grip(outfit)
