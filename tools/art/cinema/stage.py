"""Shared metre-scale film stage, source-library links and physical camera marks."""
import json
from math import sin,cos,pi,tau,radians
from pathlib import Path
from random import Random

import bpy
from mathutils import Vector as V, Matrix, Euler
from mesh import ROOT,TEMP,DESIGN, Mesh, X,Y,Z, rot, focus, samples
import materials, review
from sunset import Nodes,rgb

FILM=json.loads((ROOT/"data/art/opening.json").read_text())
RATE=FILM['fps']
CUES=FILM["cues"]


def frame(s):
    return 1+round(s*RATE)


def node_material(name):
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    return mat


def skin(name,scale=.83,rough=.47,height=.064,grain=63,tint=0):
    mat=bpy.data.materials[name]
    tree=mat.node_tree
    shader=tree.nodes.get("Principled BSDF")
    noise=tree.nodes.new("ShaderNodeTexNoise")
    noise.location=(-741,-120)
    noise.inputs["Scale"].default_value=grain
    noise.inputs["Detail"].default_value=4.4
    noise.inputs["Roughness"].default_value=.69
    coord=tree.nodes.new("ShaderNodeTexCoord")
    coord.location=(-991,-123)
    tree.links.new(coord.outputs["Object"],noise.inputs["Vector"])
    bump=tree.nodes.new("ShaderNodeBump")
    bump.location=(-282,-245)
    bump.inputs["Strength"].default_value=scale
    bump.inputs["Distance"].default_value=height
    tree.links.new(noise.outputs["Fac"],bump.inputs["Height"])
    tree.links.new(bump.outputs[0],shader.inputs["Normal"])
    color=shader.inputs["Base Color"].default_value[:3]
    ramp=tree.nodes.new("ShaderNodeValToRGB")
    ramp.location=(-438,197)
    ramp.color_ramp.elements[0].position=.205
    ramp.color_ramp.elements[0].color=(*(v*.29 for v in color),1)
    ramp.color_ramp.elements[1].position=.807
    ramp.color_ramp.elements[1].color=(color[0]*1.86,color[1]*(1.86+tint),color[2]*1.86,1)
    tree.links.new(noise.outputs["Fac"],ramp.inputs[0])
    tree.links.new(ramp.outputs[0],shader.inputs["Base Color"])
    shader.inputs['Roughness'].default_value=rough
    return mat


def library():
    for name,params in FILM["colors"].items():
        materials.studio_material(name,*params)
    for m in ("Wet basalt","Granite","Basalt edge"):
        skin(m,.37,.299,.019,12,.2)
    for m in ("Cypress","Cedar"):
        skin(m,.25,.467,.012,22)
    for m in ("Towel","Cotton","Paper"):
        skin(m,.32,.662,.003,132)
    for m in ("Leaf green","Sea grape","Moss","Reed"):
        skin(m,.164,.428,.007,52)
    fruit=skin("Fruit",.54,.347,.0035,460)
    shader=fruit.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Coat Weight'].default_value=.22
    shader.inputs['Coat Roughness'].default_value=.38


def key(ob,field,value,f):
    setattr(ob,field,value)
    ob.keyframe_insert(data_path=field,frame=f)


def place(ob,point,f=None,angle=None,scale=None):
    if point is not None:
        ob.location=point
        if f is not None: ob.keyframe_insert(data_path="location",frame=f)
    if angle is not None:
        ob.rotation_mode="XYZ"
        ob.rotation_euler=angle
        if f is not None: ob.keyframe_insert(data_path="rotation_euler",frame=f)
    if scale is not None:
        ob.scale=(scale,)*3 if isinstance(scale,(int,float)) else scale
        if f is not None: ob.keyframe_insert(data_path="scale",frame=f)
    return ob


def parent(ob,who,offset=None):
    ob.parent=who
    if offset is not None: ob.location=offset
    return ob


def empty(name,point):
    o=bpy.data.objects.new(name,None)
    o.empty_display_type='PLAIN_AXES'
    o.empty_display_size=.11
    bpy.context.collection.objects.link(o)
    o.location=point
    return o


def scalar(node,value,at):
    node.default_value=value
    node.keyframe_insert('default_value',frame=at)


def curve_points(obj):
    anim=obj.animation_data
    if not anim or not anim.action:
        return
    for layer in anim.action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                yield from bag.fcurves


def linear(ob,keys=None):
    for track in curve_points(ob):
        if not keys or track.data_path in keys:
            for k in track.keyframe_points:
                k.interpolation="LINEAR"
    return ob


def collection(name):
    scene=bpy.context.scene
    c=bpy.data.collections.new(name)
    scene.collection.children.link(c)
    bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection.children[c.name]
    return c


def vis(ob,start,end):
    if not hasattr(ob,'hide_render'):
        return
    start=max(start,int(ob.get("from_frame",1)))
    end=min(end,int(ob.get("through_frame",FILM['end'])))
    if end<start:
        raise ValueError(f"No visibility interval for {ob.name}")
    ob["from_frame"]=start
    ob["through_frame"]=end
    if start>1:
        key(ob,"hide_render",True,start-1)
        key(ob,"hide_render",False,start)
    if end<FILM['end']:
        key(ob,"hide_render",False,end)
        key(ob,"hide_render",True,end+1)


def set_interval(c,start,end):
    # Inserting a visibility key invalidates Blender's live collection iterator.
    # Snapshot first, then verify that no linked costume or prop was skipped.
    members=[ob for ob in c.all_objects if ob.type!="CAMERA"]
    for ob in members:
        vis(ob,start,end)
    for ob in members:
        if ob["from_frame"]<start or ob["through_frame"]>end:
            raise RuntimeError("Unbounded set member: "+ob.name)


def sky(color,energy,start,end):
    """Hold the intended world light over a set without crossfading cuts."""
    world=bpy.context.scene.world
    if not world or not world.get("opening"):
        world=review.world(color,energy)
        world["opening"]=True
    background=world.node_tree.nodes["Background"]
    for f in (start,end):
        scalar(background.inputs["Color"],(*materials.srgb(color),1),f)
        scalar(background.inputs["Strength"],energy,f)
    linear(world.node_tree)
    return world


def append(source,name,actions=()):
    path=str(ROOT/source)
    with bpy.data.libraries.load(path,link=False) as (library,data):
        if name not in library.collections:
            raise ValueError(name+" missing from "+path)
        data.collections=[name]
        data.actions=list(actions)
    c=data.collections[0]
    bpy.context.collection.children.link(c)
    rig=next(o for o in c.objects if o.type=="ARMATURE")
    rig.animation_data_clear()
    for bone in rig.pose.bones:
        bone.matrix_basis=Matrix.Identity(4)
    return rig,c


def actor(name,point,angle=0,actions=()):
    rig,c=append("art/characters/cast.blend",name,actions)
    place(rig,point,angle=(0,0,angle))
    rig['shot_library']=name
    bpy.context.view_layer.update()
    return rig,c


def shape(rig,name,keys):
    face=next(o for o in rig.children if o.type=="MESH" and o.data.shape_keys)
    k=face.data.shape_keys.key_blocks[name]
    for f,value in keys:
        key(k,"value",value,f)


def bone(rig,name,f,angles=None,offset=None,scale=None):
    b=rig.pose.bones[name]
    if angles is not None:
        b.rotation_mode="XYZ"
        key(b,"rotation_euler",angles,f)
    if offset is not None:
        key(b,"location",offset,f)
    if scale is not None:
        key(b,"scale",(scale,)*3 if isinstance(scale,(int,float)) else scale,f)
    return b


def point(rig,name):
    return rig.matrix_world@rig.pose.bones[name].head


def make_cam(name):
    start,end,lens,aperture=FILM["markers"][name]
    camera=review.camera((1.2,2,.6),(0,0,.219),lens,name)
    camera.data.dof.use_dof=True
    camera.data.dof.aperture_fstop=aperture
    camera.data.dof.aperture_blades=8
    camera.data.clip_end=2600
    camera.data.sensor_width=36
    mark=bpy.context.scene.timeline_markers.new(name,frame=start)
    mark.camera=camera
    return camera


def shoot(camera,f,origin,target,subject=None,bank=0,stop=None):
    place(camera,origin,f)
    focus(camera,target)
    camera.rotation_euler.rotate_axis('Z',radians(bank))
    camera.keyframe_insert(data_path="rotation_euler",frame=f)
    if subject is None: subject=target
    aim=(V(target)-V(origin)).normalized()
    distance=(V(subject)-V(origin)).dot(aim)
    key(camera.data.dof,'focus_distance',max(.025,distance),f)
    if stop is not None:
        key(camera.data.dof,'aperture_fstop',stop,f)
    return camera


def lamp(name,point,power,color,r,aim=None,kind='AREA'):
    l=bpy.data.lights.new(name,kind)
    l.color=materials.srgb(color)
    l.energy=power
    if kind=='SUN':
        l.angle=r
    elif kind=='AREA':
        l.shape='DISK'
        l.size=r
    else:
        l.shadow_soft_size=r
    o=bpy.data.objects.new(name,l)
    bpy.context.collection.objects.link(o)
    o.location=point
    if aim is not None: focus(o,aim)
    return o


def orange(name,p,r,hero=True,close=False):
    g=Mesh(name)
    def rind(x,y,z):
        pinch=.087*(1-x*x-y*y)**17
        grime=.013*sin(y*16+x*4)*cos(z*14+y*3)
        return x*(1+.004*cos(7*y)),y,z*(1-pinch)+grime
    g.oval("Fruit",(0,0,0),(r,r,.967*r),42 if hero else 14,24 if hero else 9,deform=rind)
    if hero:
        g.oval("Fruit stem",(0,0,.867*r),(.131*r,.116*r,.051*r),10,6)
        g.tube("Fruit stem",(0,0,.878*r),(.075*r,.031*r,1.046*r),(.052*r,.035*r),9)
        for i in range(5):
            d=X*cos(i*tau/5)+Y*sin(i*tau/5)
            g.tube("Leaf green",Z*.917*r,Z*.943*r+d*.241*r,(.044*r,.007*r),6)
        rows=[]
        trace=[]
        count=64 if close else 16
        for i in range(count+1):
            t=i/count
            c=V((.03+.821*t,.012-.29*t,1.023+.204*sin(t*pi)-.119*t))*r
            if close:
                c+=V((-.117*t**4,.072*sin(t*pi),.214*t**7-.167*t**3))*r
            w=.206*r*sin(t*pi)**.75+.0013*r
            a=V((.361,.82,.421-.322*t))*w
            trace.append(c+Z*r*.012)
            rows.append([c-a,c-Z*.041*r*sin(t*pi),c+a])
        g.rows("Leaf green",rows,closed=False,flip=True)
        g.rows("Leaf green",[[v-Z*r*.004 for v in row] for row in rows],closed=False)
        g.line("Reed",trace,.009*r,n=5,caps=False)
    return place(g.build(),p)
