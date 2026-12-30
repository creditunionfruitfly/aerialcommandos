"""Inspect the editable animation and each isolated production set in Blender.

Track what is actually connected to each shader output. Check motion in frame
space, without counting visibility keys or camera moves as character acting.
"""
from collections import Counter
from functools import lru_cache
from hashlib import sha256
import argparse
import json
import re
from pathlib import Path
import sys

import bpy
import numpy as np

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
sys.path.insert(0,str(Path(__file__).resolve().parent))
from stage import ROOT, FILM
from manifest import require,digest

CUT=json.loads((ROOT/"data/art/opening-tracks.json").read_text())
ROUTES=json.loads((ROOT/"data/art/routes.json").read_text())
SCRATCH=ROOT/"out/art"
PROXY=re.compile(r"(?:^|[ ._-])(clay|proxy|previs|placeholder|standin|default)(?:$|[ ._-])",re.I)


def clean(name):
    return re.sub(r"\.\d{3}(?=\.|$)","",name)


def signature(value):
    return sha256(json.dumps(value,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()


def number(value):
    if isinstance(value,float):
        return round(value,6) or 0
    if isinstance(value,(int,bool,str)) or value is None:
        return value
    return [number(v) for v in value]


def column(items,field,width=1,dtype=np.float32):
    values=np.empty(len(items)*width,dtype=dtype)
    items.foreach_get(field,values)
    return sha256(values.tobytes()).hexdigest()


@lru_cache(None)
def pixels(image):
    require(image is not None,"Disconnected image texture")
    require(image.packed_file and min(image.size)>0,"Missing packed image "+image.name)
    return sha256(image.packed_file.data).hexdigest(),tuple(image.size),image.colorspace_settings.name


def inputs(node):
    for socket in node.inputs:
        if socket.is_linked:
            for link in socket.links:
                require(link.is_valid,"Broken link to "+node.name)
                yield socket.identifier,link.from_socket.identifier,link.from_node
        else:
            yield socket.identifier,number(getattr(socket,"default_value",None)),None


@lru_cache(None)
def shader(material):
    require(material is not None,"Empty material slot")
    name=clean(material.name)
    require(not PROXY.search(name),"Temporary material "+name)
    tree=material.node_tree
    require(tree,"No shader on "+name)
    output=next((n for n in tree.nodes if n.type=="OUTPUT_MATERIAL" and n.is_active_output),None)
    require(output,"No active shader on "+name)
    used=set()
    images=set()
    @lru_cache(None)
    def visit(n):
        require(not n.mute,"Muted shader branch on "+name)
        used.add(n.type)
        options=[n.type]
        if n.type=="TEX_IMAGE":
            image=pixels(n.image)
            images.add(image[0])
            options.append(image)
        for attr in ("operation","noise_dimensions","blend_type","interpolation","parametrization"):
            if hasattr(n,attr):
                options.append([attr,getattr(n,attr)])
        if hasattr(n,"color_ramp"):
            options.append([(number(s.position),number(s.color)) for s in n.color_ramp.elements])
        if n.type=="VALUE":
            options.append(number(n.outputs[0].default_value))
        options.extend([key,value,visit(src) if src else None] for key,value,src in inputs(n))
        return signature(options)
    graph=visit(output)
    if "BSDF_HAIR_PRINCIPLED" in used:
        category="fur"
    elif "VOLUME_SCATTER" in used or "PRINCIPLED_VOLUME" in used:
        category="volume"
    else:
        require("BSDF_PRINCIPLED" in used or "EMISSION" in used,"Unlit or disconnected surface "+name)
        if images:
            category="mapped"
        elif any(t.startswith("TEX_") and t!="TEX_COORD" for t in used):
            category="procedural"
        else:
            require("BSDF_PRINCIPLED" in used,"Untextured emission "+name)
            category="solid"
    return name,category,graph,sorted(images)


@lru_cache(None)
def mesh(data):
    """Fingerprint authoring positions, loop indices, material assignments and UVs."""
    if hasattr(data,"vertices"):
        slots=len(data.materials)
        indices=np.empty(len(data.polygons),dtype=np.int32)
        data.polygons.foreach_get("material_index",indices)
        require(len(indices) and indices.min()>=0 and indices.max()<slots,"Unassigned face on "+data.name)
        fields=[column(data.vertices,"co",3),column(data.loops,"vertex_index",1,np.int32),
                sha256(indices.tobytes()).hexdigest()]
        fields.extend(column(uv.data,"uv",2) for uv in data.uv_layers)
        return signature(fields)
    position=data.attributes["position"].data
    require(len(position),"Empty groom "+data.name)
    return column(position,"vector",3)


@lru_cache(None)
def tracks(asset):
    if not asset:
        return ()
    anim=asset.animation_data
    if not anim or not anim.action:
        return ()
    # Blender can share one Action across an object and its shape keys.
    # Read only this data block's slot. Otherwise the pose is counted twice.
    return tuple(curve for layer in anim.action.layers for strip in layer.strips
                 for bag in strip.channelbags if bag.slot_handle==anim.action_slot_handle
                 for curve in bag.fcurves if not curve.mute and curve.data_path not in ("hide_render","hide_viewport"))


def carriers(o,slots):
    yield o
    if o.data:
        yield o.data
        if getattr(o.data,"shape_keys",None):
            yield o.data.shape_keys
    for material in slots:
        yield material.node_tree


@lru_cache(None)
def animation(asset):
    curves=[]
    for c in tracks(asset):
        marks=[(number(p.co),p.interpolation,number(p.handle_left),number(p.handle_right))
               for p in c.keyframe_points]
        curves.append((c.data_path,c.array_index,marks))
    return signature(sorted(curves)) if curves else None


def fingerprint(o,first,last):
    require(not PROXY.search(o.name),"Temporary object "+o.name)
    materials=[slot.material for slot in o.material_slots]
    data=dict(kind=o.type,start=int(o.get("from_frame",first)),end=int(o.get("through_frame",last)),
              local=number(o.matrix_basis),parent=clean(o.parent.name) if o.parent else None,
              tracks=[v for a in carriers(o,materials) if (v:=animation(a))])
    if o.type=="CAMERA":
        data.update(start=FILM["markers"][o.name][0],end=FILM["markers"][o.name][1])
    if o.type in ("MESH","CURVES"):
        require(materials,"Missing material on "+o.name)
        data.update(surface=[shader(m) for m in materials],shape=mesh(o.data))
    elif o.type=="LIGHT":
        data.update(light=o.data.type,color=number(o.data.color),energy=number(o.data.energy))
    elif o.type=="CAMERA":
        data.update(lens=number(o.data.lens),stop=number(o.data.dof.aperture_fstop))
    elif o.type=="ARMATURE":
        data.update(bones=[b.name for b in o.data.bones])
    else:
        require(o.type=="EMPTY","Unknown stage object "+o.type)
    return signature(data),data


def motion(active,cam,first,last):
    changes={name:np.zeros(last-first,dtype=bool) for name in ("camera","body","face","prop","lighting")}
    members={name:set() for name in changes}
    bones=set()
    expressions=set()
    handled=set()
    for obj in [*active,cam]:
        lo=max(int(obj.get("from_frame",first)),first)
        hi=min(int(obj.get("through_frame",last)),last)
        for asset in carriers(obj,[s.material for s in obj.material_slots]):
            if (asset,lo,hi) in handled:
                continue
            handled.add((asset,lo,hi))
            for path in tracks(asset):
                if not path.keyframe_points:
                    continue
                if path.keyframe_points[-1].co.x<lo or path.keyframe_points[0].co.x>hi:
                    continue
                samples=np.asarray([path.evaluate(f) for f in range(lo,hi+1)])
                moving=np.abs(np.diff(samples))>1e-6
                if not moving.any():
                    continue
                field=path.data_path
                if obj==cam:
                    kind="camera"
                elif field.startswith("pose.bones["):
                    kind="body"
                    bones.add(field.split('"')[1])
                elif field.startswith("key_blocks["):
                    kind="face" if ".Face" in obj.name or clean(obj.name)=="Sleepy profile" else "prop"
                    if kind=="face":
                        expressions.add(field.split('"')[1])
                elif obj.type=="LIGHT" or field.startswith("nodes["):
                    kind="lighting"
                elif clean(obj.name) in ("Sleepy profile","Ankle","Knee","Boot","Camp shirts","Student"):
                    kind="body"
                else:
                    kind="prop"
                changes[kind][lo-first:hi-first]|=moving
                members[kind].add(obj.name)
    visible=np.logical_or.reduce([v for k,v in changes.items() if k!="camera"])
    return dict(changing={k:int(v.sum()) for k,v in changes.items()},
                contributors={k:len(v) for k,v in members.items()},
                changingOffCameraTrack=int(visible.sum()),bones=sorted(bones),expressions=sorted(expressions))


def inspect_camera(scene,name,objects):
    first,last,lens,_=FILM["markers"][name]
    camera=scene.objects[name]
    require(name in scene.timeline_markers and scene.timeline_markers[name].camera==camera and
            scene.timeline_markers[name].frame==first,"Broken marker "+name)
    require(camera.data.dof.use_dof and abs(camera.data.lens-lens)<1e-5,"Incorrect lens "+name)
    active=[o for o in objects if o.type!="CAMERA" and o.get("from_frame",first)<=last and o.get("through_frame",last)>=first]
    def emitting(o):
        if o.type!="LIGHT":
            return False
        energy=next((path for path in tracks(o.data) if path.data_path=="energy"),None)
        return (any(energy.evaluate(f)>0 for f in range(first,last+1))
                if energy else o.data.energy>0)
    live=[o for o in active if emitting(o)]
    require(live,"No physical lights for "+name)
    shaders={slot.material for ob in active for slot in ob.material_slots}
    types=Counter(category for _,category,_ in {shader(m)[:3] for m in shaders})
    require(types["procedural"] and types["mapped"],"Missing textures for "+name)
    inventory=motion(active,camera,first,last)
    require(inventory["changingOffCameraTrack"]==last-first,"No subject motion at some frames of "+name)
    if name=="F08_Title":
        require(not inventory["changing"]["camera"],"Title camera must hold")
        require(inventory["changing"]["lighting"]==last-first,"The exhaust stopped under the logo")
    return dict(first=first,last=last,lights=sorted(clean(o.name) for o in live),
                surfaces=types,images=len({h for m in shaders for h in shader(m)[3]}),**inventory)


def feed(node,port,kind):
    target=node.inputs[port]
    require(len(target.links)==1 and target.links[0].is_valid,"Disconnected input "+target.name)
    source=target.links[0].from_node
    require(source.type==kind and not source.mute,"Unexpected source for "+target.name)
    return source


def grade(scene):
    settings=FILM["render"]
    require(scene.cycles.use_denoising and scene.render.engine==settings["engine"]=="CYCLES",
            "Opening requires denoised Cycles")
    require(scene.render.fps==FILM["fps"] and scene.frame_end==FILM["end"],"Wrong animation timebase")
    if len(scene.timeline_markers)<len(FILM["markers"]):
        return "stage"
    show=scene.view_settings
    require(scene.render.use_compositing and show.view_transform==settings["view"] and
            show.look==settings["view"]+" - "+settings["look"] and
            abs(show.exposure-settings["exposure"])<1e-6,"Incorrect production grade")
    nodes=scene.compositing_node_group.nodes
    output=next(n for n in nodes if n.type=="GROUP_OUTPUT" and n.is_active_output)
    glow=feed(output,0,"GLARE")
    require(glow.inputs["Type"].default_value=="Fog Glow" and glow.inputs["Quality"].default_value=="High",
            "No active full-quality glare compositor")
    shutter=feed(glow,0,"BLUR")
    pan=ROUTES["causeway"]["shutter"]
    first,last=FILM["markers"]["F06_Causeway"][:2]
    scale=scene.render.resolution_x/pan["width"]
    travel=[[f,x*scale,pan["vertical"]*scale] for f,x in pan["pan"]]
    for frame,x,y in [[first-1,0,0],*travel,[last+1,0,0]]:
        scene.frame_set(frame)
        a,b=shutter.inputs["Size"].default_value[:2]
        require(abs(a-x)<1e-4 and abs(b-y)<1e-4,f"Wrong shutter travel at {frame}")
    source=feed(shutter,0,"R_LAYERS")
    require(source.scene==scene and shutter.inputs[0].links[0].from_socket==source.outputs["Image"],
            "The grade is not using the live camera")
    for field,v in settings["glow"].items():
        require(abs(glow.inputs[field.title()].default_value-v)<1e-5,"Wrong glow "+field)
    files=next(n for n in nodes if n.type=="OUTPUT_FILE")
    require(not files.mute and files.format.file_format=="OPEN_EXR_MULTILAYER","Missing multilayer output")
    passes={"Beauty":"Image","Albedo":"Diffuse Color","Normal":"Normal","Motion":"Vector"}
    layer=scene.view_layers[0]
    require(layer.use_pass_normal and layer.use_pass_vector and layer.use_pass_diffuse_color,
            "Missing source data for grading")
    for index,port in passes.items():
        require(feed(files,index,"R_LAYERS")==source and
                files.inputs[index].links[0].from_socket==source.outputs[port],"Wrong EXR pass "+index)
    return dict(view=show.view_transform,look=show.look,exposure=number(show.exposure),
                glare=settings["glow"],causeway=pan,denoising=True)


def survey(scene):
    result={"_source":"Measured by tools/art/cinema/survey.py in Blender "+bpy.app.version_string,
            "sha256":digest(Path(bpy.data.filepath)),"grade":grade(scene),"sets":{}}
    for group in scene.collection.children:
        objects=list(group.all_objects)
        if not objects:
            continue
        cameras=sorted((o.name for o in objects if o.type=="CAMERA"),key=lambda name:FILM["markers"][name][0])
        require(cameras,"No camera for "+group.name)
        start=FILM["markers"][cameras[0]][0]
        stage=next(k for k,s in CUT["sets"].items() if s["first"]==start)
        scene.frame_set(start)
        world=scene.world.node_tree
        background=world.nodes.get("Background")
        require(background and not background.mute and background.outputs[0].is_linked,
                "Missing sky illumination for "+stage)
        sky=dict(color=number(background.inputs["Color"].default_value),
                 energy=number(background.inputs["Strength"].default_value))
        require(sky["energy"]>0,"No sky intensity for "+stage)
        entries={}
        for ob in objects:
            sig,data=fingerprint(ob,start,CUT["sets"][stage]["last"])
            entries[ob.name]=[sig,data]
        summary=dict(fingerprint=signature(sorted(sig for sig,_ in entries.values())),sky=sky,
                     objects=Counter(o.type for o in objects),cameras={},solids=sorted(
                     {shader(slot.material)[0] for ob in objects for slot in ob.material_slots
                      if shader(slot.material)[1]=="solid"}))
        for cam in cameras:
            data=inspect_camera(scene,cam,objects)
            summary["cameras"][cam]=data
            print(cam,"changes",data["changing"],"materials",dict(data["surfaces"]),
                  "maps",data["images"],"lights",len(data["lights"]),flush=True)
        print(stage,summary["fingerprint"][:12],dict(summary["objects"]),flush=True)
        result["sets"][stage]=summary
        yield stage,entries
    yield "summary",result


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--name",default="author")
    parser.add_argument("--compare",help="An earlier survey made with --name")
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else [])
    folder=SCRATCH/"surveys"
    folder.mkdir(parents=True,exist_ok=True)
    current=None
    for key,summary in survey(bpy.context.scene):
        path=folder/(args.name+"-"+key+".json")
        path.write_text(json.dumps(summary,sort_keys=True,indent=2,allow_nan=False)+"\n")
        if key=="summary":
            current=summary
    if args.compare:
        previous=json.loads((folder/(args.compare+"-summary.json")).read_text())
        for stage,data in current["sets"].items():
            require(data==previous["sets"][stage],"Stage differs from "+args.compare+": "+stage)
        print("Verified production stage against "+args.compare)


if __name__=="__main__":
    main()
