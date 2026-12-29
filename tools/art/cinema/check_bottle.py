"""Project the orange capitals through the posed lens, then check for intervening surfaces."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
sys.path.insert(0,str(Path(__file__).resolve().parent))

from stage import *


def audit(scene,shirt,first,last,step):
    rig=shirt.parent
    blockers=[obj for obj in rig.children if obj.type=="MESH"]
    face=next(o for o in blockers if o.data.shape_keys)
    smallest=1
    worst=0
    clipped=[]
    area=[]
    misses=[]
    pixels=FILM["delivery"]
    for f in range(first,last+1,step):
        scene.frame_set(f)
        graph=bpy.context.evaluated_depsgraph_get()
        current=shirt.evaluated_get(graph)
        mesh=current.data
        stamp=next(i for i,m in enumerate(mesh.materials) if m.name.split(".")[0]=="Ink")
        cam=scene.camera
        target=current.matrix_world
        eye=target.inverted()@cam.matrix_world.translation
        projection=cam.calc_matrix_camera(graph,x=pixels[0],y=pixels[1])
        to_clip=projection@cam.matrix_world.inverted()@target
        def project(p):
            c=to_clip@V((*p,1))
            return V(((1+c.x/c.w)*pixels[0]/2,(1+c.y/c.w)*pixels[1]/2))
        strokes=[p for p in mesh.polygons if p.material_index==stamp]
        if not strokes:
            raise RuntimeError("Missing printed orange capitals")
        directions=[(eye-p.center).normalized() for p in strokes]
        ratio=min(p.normal.dot(d) for p,d in zip(strokes,directions))
        smallest=min(smallest,ratio)
        # The tall downstroke of I gives an apparent cap height in pixels.
        size=max(max((project(mesh.vertices[a].co)-project(mesh.vertices[b].co)).length
                     for a,b in p.edge_keys) for p in strokes)
        area.append(size)
        if size<5:
            continue
        if ratio<=0:
            clipped.append((f,round(ratio,3)))
        invisible=[]
        for stroke,d in zip(strokes,directions):
            destination=stroke.center
            for ob in blockers:
                # Same-space siblings include the bottle, palms, sleeves and citrus.
                obj=ob.evaluated_get(graph)
                transform=obj.matrix_world.inverted()@target
                origin=transform@eye
                ray=transform@destination-origin
                hit,point,_,poly=obj.ray_cast(origin,ray.normalized(),distance=ray.length-.00024)
                if not hit:
                    continue
                mat=obj.data.materials[obj.data.polygons[poly].material_index].name.split(".")[0]
                if mat!="Ink":
                    invisible.append(mat)
                    break
        worst=max(worst,len(invisible))
        if invisible:
            misses.append((f,len(invisible),sorted(set(invisible))))
    print(f"{first}–{last}, {len(area)} poses, cap height {min(area):.1f}–{max(area):.1f} px, "
          f"minimum facing {smallest:.3f}, maximum hidden strokes {worst}")
    if clipped or misses:
        raise AssertionError(f"Reverse strokes at {clipped[:8]}, occlusion at {misses[:8]}")


def main():
    scene=bpy.context.scene
    step=1
    if "--" in sys.argv:
        step=int(sys.argv[sys.argv.index("--")+1])
    units=0
    for ob in bpy.data.objects:
        if not ob.name.startswith("Yuzu.Overalls"):
            continue
        if ob["from_frame"]==1009:
            audit(scene,ob,1201,1392,step)
        else:
            audit(scene,ob,1774,1920,step)
        units+=1
    assert units,"Expected a dressed Yuzu in this scene"


if __name__=="__main__":
    main()
