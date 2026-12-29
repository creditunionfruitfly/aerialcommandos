"""Check the pilot and the officer's lower jaws for detached layers and coplanar faces."""
from collections import defaultdict
from pathlib import Path
import json
import sys

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import bpy
from mathutils.bvhtree import BVHTree
import numpy as np
import briefing_review

LIMITS=json.loads((Path(__file__).resolve().parents[2]/"data/art/fit.json").read_text())["limits"]


def shells(face):
    mesh=face.data
    mesh.calc_loop_triangles()
    triangles=np.array([t.vertices[:] for t in mesh.loop_triangles])
    jaw=face.vertex_groups["jaw"].index
    owned=np.array([v.groups[0].group==jaw for v in mesh.vertices])[triangles]
    inside=owned.all(axis=1)
    assert np.array_equal(inside,owned.any(axis=1)),"A triangle splits across the jaw joint"
    assert all(len(v.groups)==1 and v.groups[0].weight==1 for v in mesh.vertices)
    # Every edge is shared by two oppositely wound triangles. Recover each
    # connected component and check both the Euler characteristic and volume.
    edges=defaultdict(list)
    for i in np.where(inside)[0]:
        a,b,c=triangles[i]
        for x,y in ((a,b),(b,c),(c,a)):
            edges[min(x,y),max(x,y)].append((i,x<y))
    adjacent=defaultdict(set)
    for key,links in edges.items():
        assert len(links)==2,(key,links,"open or non-manifold")
        (i,forward),(j,reverse)=links
        assert forward!=reverse,(key,"inverted edge")
        adjacent[i].add(j)
        adjacent[j].add(i)
    islands=[]
    while adjacent:
        todo=[next(iter(adjacent))]
        block=set()
        while todo:
            i=todo.pop()
            if i in block:
                continue
            block.add(i)
            todo.extend(adjacent.pop(i)-block)
        vertices=triangles[list(block)]
        assert len(set(vertices.ravel()))-len(vertices)//2==2,"Unexpected hole in jaw component"
        inks={mesh.materials[mesh.loop_triangles[i].material_index].name for i in block}
        part="chin" if "Flyaway" in inks else "+".join(sorted(inks))
        islands.append((part,list(block)))
    assert sorted(name for name,_ in islands)==["Lid","Tongue","chin"],"Unexpected jaw layer"
    return triangles,inside,islands


def check(rig,face,pilot):
    triangles,jaw,islands=shells(face)
    rig.animation_data_clear()
    keys=briefing_review.SETUP["stress"]["poses"]
    poses={"neutral":[0]*5,"speech":[8,0,1,0,0]}
    if pilot:
        poses.update(keys)
    for name,pose in poses.items():
        briefing_review.pose(rig,face,pilot,*pose)
        mesh=face.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
        positions=np.array([v.co[:] for v in mesh.vertices])
        a,b,c=positions[triangles].transpose(1,0,2)
        normals=np.cross(b-a,c-a)
        areas=np.linalg.norm(normals,axis=1)
        assert areas.min()>LIMITS["minimum_double_area_m2"],(face.name,name,"collapsed face")
        for part,group in islands:
            local=a[group]-a[group].mean(axis=0)
            signed=np.einsum("ij,ij->",local,normals[group])/6
            assert signed>0,(part,name,"inside out",signed)
        normals/=areas[:,None]
        tree=BVHTree.FromPolygons(positions,triangles,all_triangles=True)
        near=LIMITS["near_layer_m"]
        parallel=LIMITS["parallel_faces"]
        collisions=[]
        # Include jaw-to-head, gum, tongue and folded surfaces of the chin.
        # Ignore a shared vertex but retain distinct overlaid faces.
        for i,j in tree.overlap(tree):
            if i>=j or not (jaw[i] or jaw[j]) or not set(triangles[i]).isdisjoint(triangles[j]):
                continue
            if abs(normals[i]@normals[j])>parallel:
                collisions.append((i,j,"parallel intersection"))
        for i in np.where(jaw)[0]:
            middle=(a[i]+b[i]+c[i])/3
            for _,_,j,d in tree.find_nearest_range(middle,near):
                if not set(triangles[i]).isdisjoint(triangles[j]):
                    continue
                if abs(normals[i]@normals[j])>parallel:
                    collisions.append((i,j,d))
        print(face.name,name,int(jaw.sum()),"jaw triangles",len(islands),
              "sealed volumes",len(collisions),"coplanar or near-parallel contacts",flush=True)
        if collisions:
            mesh.calc_loop_triangles()
            for i,j,_ in collisions[:4]:
                for k in (i,j):
                    material=mesh.materials[mesh.loop_triangles[k].material_index].name
                    print("Contact",k,material,np.round((a[k]+b[k]+c[k])/3,5),flush=True)
            raise AssertionError(collisions[:10])


if __name__=="__main__":
    check(bpy.data.objects["Tangent"],bpy.data.objects["Tangent.Face"],True)
    import officer
    actor=officer.build()
    check(actor,bpy.data.objects["Marmalade.Face"],False)
