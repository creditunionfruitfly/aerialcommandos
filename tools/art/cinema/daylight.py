"""Fit the barracks heroes' upper lids to each head, keeping blink deltas intact."""
import json
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

from stage import ROOT
import head
import groom

D=json.loads((ROOT/"data/art/daylight.json").read_text())


def lids(face,scale):
    """Fit only the two hidden return rows. Leave the aperture and its rim alone."""
    cfg=D["brow"]
    data=face.data
    raw,parts=head.face("Commando",False,True)
    assert len(data.vertices)==len(raw.verts)
    points=np.empty((len(raw.verts),3),dtype=np.float32)
    keys=data.shape_keys.key_blocks
    keys["Basis"].data.foreach_get("co",points.ravel())
    lo,hi=parts["skull"]
    data.calc_loop_triangles()
    tris=[tuple(t.vertices) for t in data.loop_triangles if all(lo<=i<hi for i in t.vertices)]
    shell=BVHTree.FromPolygons(points,tris,all_triangles=True)
    shift=np.zeros_like(points)
    for sign,s in ((1,"R"),(-1,"L")):
        out=Vector(cfg["direction"])
        out.x*=sign
        out.normalize()
        for field in ("upper_","lower_"):
            start,end=parts[field+s]
            assert end>=start+4*19
            for i in range(19):
                a=i/9-1
                target=cfg["crest"]+(cfg["corner"]-cfg["crest"])*a*a
                for j,rise in ((2,target),(3,cfg["outer"])):
                    idx=start+i*4+j
                    p=Vector(points[idx])
                    q,_,_,_=shell.ray_cast(p+out*cfg["ray"],-out,2*cfg["ray"])
                    if q is None:
                        continue
                    offset=(q-p).dot(out)/scale+rise
                    offset=max(-cfg["maximum"],min(offset,cfg["maximum"]))
                    shift[idx]=out*(scale*offset)
    for shape in keys:
        shape.data.foreach_get("co",points.ravel())
        points+=shift
        shape.data.foreach_set("co",points.ravel())
    keys["Basis"].data.foreach_get("co",points.ravel())
    data.vertices.foreach_set("co",points.ravel())
    data.update()
    print("Barracks brow",face.name,int(np.any(shift,axis=1).sum()),"vertices adjusted, max m",
          float(np.linalg.norm(shift,axis=1).max()),flush=True)


def plant(rig,face,offset,scale,who,portrait):
    """Use independent dry-hair materials so the damp night performances stay unchanged."""
    lids(face,scale)
    spec=D[who]
    options={**portrait,"radius_factor":D["radius_factor"],"clumps":D["clumps"]}
    groom.plant(rig,face,offset,scale,who,density=spec["density"],portrait=options)
    source=groom.strand_material(who)
    mat=source.copy()
    mat.name="Morning coat "+who
    node=next(n for n in mat.node_tree.nodes if n.bl_idname=="ShaderNodeBsdfHairPrincipled")
    for field,value in (("Melanin",spec["melanin"]),("Melanin Redness",spec["redness"]),
                        ("Roughness",spec["roughness"]),("Radial Roughness",spec["across"]),
                        ("Random Color",spec["variation"]),("Coat",D["coat"]),
                        ("Random Roughness",D["lobe_variation"])):
        node.inputs[field].default_value=value
    for ob in rig.children:
        if ob.type=="CURVES" and ".Fur.face." in ob.name and ob.data.materials[0]==source:
            ob.data.materials[0]=mat
