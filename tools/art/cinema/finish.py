"""Grade the narrow bathhouse gallery from the original camera passes.

Render a holdout matte through the animated camera to protect paws, wardrobe,
fur, whiskers and lamps. Normalized convolution below uses background light
only. The matte itself is never delivered as imagery. All visible samples come
from the original Cycles master, with AgX and glow applied once after focus.
"""

import argparse
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from time import perf_counter

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent)]

import bpy
from mathutils import Vector,Euler
import post
import produce
import review
from manifest import PLAN,STORE,exr,plate,png,post_record,read_post,require


LENS=PLAN["render"]["gallery"]
BLINK=LENS["blink"]


def flat(name,value):
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    tree=mat.node_tree
    tree.nodes.clear()
    output=tree.nodes.new("ShaderNodeOutputMaterial")
    light=tree.nodes.new("ShaderNodeEmission")
    light.inputs["Color"].default_value=(*value,1)
    tree.links.new(light.outputs[0],output.inputs["Surface"])
    mat.cycles.emission_sampling="NONE"
    return mat


def holdout(scene):
    """This modifies only the current background render process, never its .blend."""
    scene.cycles.use_denoising=False
    scene.cycles.max_bounces=0
    scene.cycles.diffuse_bounces=0
    scene.cycles.volume_bounces=0
    scene.cycles.use_adaptive_sampling=False
    scene.world=None
    scene.render.image_settings.compression=8
    require(scene.camera.name==LENS["shot"],"Unexpected gallery camera")
    scene.camera.data.dof.use_dof=False
    back,front=flat("Set",(1,0,0)),flat("Foreground",(0,0,0))
    band=flat("Silk",(0,1,0))
    ribbons=0
    settings=LENS["ribbons"]
    origin=Vector(settings["origin"])
    local=Euler((0,0,-settings["twist"])).to_matrix()
    surfaces=set()
    for obj in scene.objects:
        if obj.type=="LIGHT":
            obj.data.energy=0
        if obj.type not in ("MESH","CURVE","CURVES"):
            continue
        materials=[s.material for s in obj.material_slots if s.material]
        if any("Volume" in n.bl_idname for m in materials for n in m.node_tree.nodes):
            obj.visible_camera=False
            continue
        wall=obj.name in LENS["surfaces"]
        if wall:
            surfaces.add(obj.name)
        for slot in obj.material_slots:
            slot.link="OBJECT"
            slot.material=back if wall else front
        if obj.name==settings["object"]:
            idx=len(obj.material_slots)
            obj.data.materials.append(band)
            for poly in obj.data.polygons:
                offset=local@(poly.center-origin)
                if all(abs(v)<r for v,r in zip(offset,settings["half"])):
                    poly.material_index=idx
                    ribbons+=1
    require(ribbons,"No ribbon mask in shot")
    require(surfaces==set(LENS["surfaces"]),"Missing gallery set pieces")


def optical(tree,image,input_width,width,eye):
    add=tree.links.new
    new=tree.nodes.new
    glow=next(n for n in tree.nodes if n.type=="GLARE")
    source=next(n for n in tree.nodes if n.type=="R_LAYERS")

    def blur(pixel,radius):
        node=new("CompositorNodeBlur")
        node.inputs["Size"].default_value=(radius,radius)
        add(pixel,node.inputs[0])
        return node.outputs[0]

    def mix(a,b,mode,factor=None):
        node=new("ShaderNodeMix")
        node.data_type="RGBA"
        node.blend_type=mode
        if factor is None:
            node.inputs[0].default_value=1
        else:
            add(factor,node.inputs[0])
        add(a,node.inputs[6])
        add(b,node.inputs[7])
        return next(x for x in node.outputs if x.type=="RGBA")

    original=image.outputs["Beauty"]
    if input_width>width:
        size=new("CompositorNodeScale")
        for axis in ("X","Y"):
            size.inputs[axis].default_value=width/input_width
        add(blur(original,input_width/width),size.inputs[0])
        original=size.outputs[0]
    if eye:
        # Blender's scalar input takes luminance. A small blend toward that
        # neutral value cools the amber catchlight while keeping the detail.
        gray=new("ShaderNodeMath")
        gray.operation="ADD"
        gray.inputs[1].default_value=0
        add(original,gray.inputs[0])
        tone=mix(original,gray.outputs[0],"MIX")
        add(tone,glow.inputs[0])
        tree.nodes.remove(source)
        return tone.node.inputs[0]

    scale=width/LENS["width"]
    radius=scale*LENS["blur"]
    channels=new("CompositorNodeSeparateColor")
    add(source.outputs["Image"],channels.inputs[0])
    mask=channels.outputs[0]
    background=mix(original,mask,"MULTIPLY")
    soft=mix(blur(background,radius),blur(mask,radius),"DIVIDE")
    dark=new("CompositorNodeExposure")
    dark.inputs["Exposure"].default_value=LENS["exposure"]
    add(soft,dark.inputs[0])

    # The blurred mask provides a short, soft transition on the set side only.
    edge=new("ShaderNodeMath")
    edge.operation="MULTIPLY_ADD"
    edge.use_clamp=True
    slope=LENS["mix"]/(1-LENS["threshold"])
    edge.inputs[1].default_value=slope
    edge.inputs[2].default_value=-slope*LENS["threshold"]
    add(blur(mask,LENS["edge"]*scale),edge.inputs[0])
    photo=mix(original,dark.outputs[0],"MIX",edge.outputs[0])
    # Matte the nine stitched ribbons independently of the name tag and lapel.
    # A soft shoulder reduces glints without clipping any individual channel.
    settings=LENS["ribbons"]
    shoulder=new("ShaderNodeMath")
    shoulder.operation="MULTIPLY_ADD"
    add(original,shoulder.inputs[0])
    def animate(socket,first,last):
        for f,t in settings["ease"]:
            socket.default_value=first+(last-first)*t
            socket.keyframe_insert(data_path="default_value",frame=f)
    animate(shoulder.inputs[1],settings["falloff"],settings["falloff"]*settings["hold"])
    animate(shoulder.inputs[2],settings["bias"],1.0)
    dye=mix(original,shoulder.outputs[0],"DIVIDE")
    streak=new("CompositorNodeBlur")
    factors=settings["shutter"]
    trace=streak.inputs["Size"]
    for f,x,y in settings["speed"]:
        sway=min(settings["limit"],x+settings["pad"])
        trace.default_value=(sway*scale*factors[0],y*scale*factors[1])
        trace.keyframe_insert(data_path="default_value",frame=f)
    add(dye,streak.inputs[0])
    silk=blur(channels.outputs[1],settings["edge"]*scale)
    tilted=new("CompositorNodeBlur")
    add(mix(photo,streak.outputs[0],"MIX",silk),tilted.inputs[0])
    for f,x,y in LENS["tilt"]["radius"]:
        shutter=tilted.inputs["Size"]
        shutter.default_value=(x*scale,y*scale)
        shutter.keyframe_insert(data_path="default_value",frame=f)
    add(tilted.outputs[0],glow.inputs[0])


def main(argv):
    parser=argparse.ArgumentParser()
    parser.add_argument("--from",type=int,dest="first")
    parser.add_argument("--through",type=int)
    parser.add_argument("--eye",action="store_true",help="Grade the amber blink before the gallery cut")
    parser.add_argument("--width",type=int,default=PLAN["delivery"][0])
    parser.add_argument("--replace",action="store_true")
    parser.add_argument("--step",type=int,default=1)
    args=parser.parse_args(argv)
    camera=BLINK["shot"] if args.eye else LENS["shot"]
    first,last=PLAN["markers"][camera][:2]
    if args.eye:
        first=BLINK["from"]
    if args.first is None:
        args.first=first
    if args.through is None:
        args.through=last
    require(first<=args.first<=args.through<=last,"Frame outside "+camera)
    require(args.step>0,"Frame step must be positive")
    width=args.width
    require(width%16==0 and 0<width<=PLAN["delivery"][0],"Use a 16:9 delivery or proof size")
    scene=produce.settings(width,1,"cpu")
    scene.frame_set(args.first)
    if args.eye:
        scene.cycles.use_denoising=False
        scene.cycles.max_bounces=0
        scene.render.image_settings.compression=8
        scene.world=None
        # Only the plate and the camera marker are needed for a colour trim.
        # Exclude the live geometry in this temporary compositor process.
        for obj in list(scene.objects):
            if obj.type!="CAMERA":
                bpy.data.objects.remove(obj,do_unlink=True)
    else:
        holdout(scene)
    folder=STORE/"finish"/str(width)
    folder.mkdir(parents=True,exist_ok=True)
    post.prepare(scene,folder)
    tree=scene.compositing_node_group
    image=tree.nodes.new("CompositorNodeImage")
    with TemporaryDirectory(dir=folder) as path:
        for f in range(args.first,args.through+1,args.step):
            if (STORE/"pause").exists() or (STORE/"pause-proof").exists():
                print("Paused before frame",f,flush=True)
                break
            master,destination=plate(f)
            output=folder/destination.name
            expected=[width,round(width*9/16)]
            if not args.replace and output.exists():
                png(output,expected)
                if expected==PLAN["delivery"]:
                    require(read_post(f)==post_record(f,output),f"Stale focus pass at {f}, rerun with --replace")
                continue
            start=perf_counter()
            scene.frame_set(f)
            require(scene.camera.name==camera,"Camera jumped during cut")
            selected=Path(path)/master.name
            with selected.open("wb") as part:
                dimensions,_=exr(master,part)
            require(dimensions in (PLAN["master"],PLAN["delivery"]),"Unexpected plate format")
            old=image.image
            image.image=bpy.data.images.load(str(selected))
            if old:
                bpy.data.images.remove(old)
            else:
                amount=optical(tree,image,dimensions[0],width,args.eye)
                scene.frame_set(f)
            if args.eye:
                t=min(1,(f-first)/(BLINK["hold"]-first))
                amount.default_value=BLINK["amount"]*t*t*(3-2*t)
            require(image.outputs["Beauty"].is_linked,"Camera plate disconnected")
            work=Path(path)/output.name
            review.render(work)
            png(work,expected)
            if expected==PLAN["delivery"]:
                record=work.with_suffix(".json")
                record.write_text(json.dumps(post_record(f,work))+"\n")
                record.replace(output.with_suffix(".json"))
            work.replace(output)
            print("Finish",f,round(perf_counter()-start,3),flush=True)


if __name__=="__main__":
    main(sys.argv[sys.argv.index("--")+1:])
