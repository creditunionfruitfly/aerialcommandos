"""Fixed reference turntable for the original airframe and cast."""
import json
import bpy
from mesh import TEMP, ROOT, V, Z, focus
from materials import srgb

LOOK = json.loads((ROOT/'data/art/look.json').read_text())


def camera(origin, target, lens, name="Lens"):
    data = bpy.data.cameras.new(name)
    data.lens = lens
    data.clip_start = .018
    data.clip_end = 6000
    obj = bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(obj)
    obj.location = origin
    focus(obj,target)
    bpy.context.scene.camera=obj
    return obj


def area(name,p,energy,color,size,aim=(0,0,0),sun=False):
    data = bpy.data.lights.new(name,"SUN" if sun else "AREA")
    data.color = srgb(color)
    data.energy = energy
    if sun:
        data.angle = size
    else:
        data.shape = "DISK"
        data.size = size
    light = bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(light)
    light.location = p
    focus(light,aim)
    return light


def world(rgb, strength=1):
    sky = bpy.data.worlds.new("Skylight")
    sky.use_nodes = True
    background = sky.node_tree.nodes["Background"]
    background.inputs["Color"].default_value = (*srgb(rgb),1)
    background.inputs["Strength"].default_value = strength
    bpy.context.scene.world = sky
    return sky


def settings(width=920,height=518,spp=8):
    scene=bpy.context.scene
    scene.render.engine="CYCLES"
    scene.cycles.samples=spp
    scene.cycles.use_denoising=True
    scene.cycles.max_bounces=4
    scene.cycles.diffuse_bounces=2
    scene.cycles.glossy_bounces=2
    scene.cycles.transparent_max_bounces=6
    scene.cycles.sample_clamp_indirect=5
    scene.render.resolution_x=width
    scene.render.resolution_y=height
    scene.render.resolution_percentage=100
    scene.render.image_settings.file_format="PNG"
    scene.render.image_settings.color_mode="RGB"
    scene.view_settings.view_transform="AgX"
    scene.view_settings.look="AgX - Medium High Contrast"
    return scene


def render(path):
    scene=bpy.context.scene
    scene.render.filepath=str(path)
    bpy.ops.render.render(write_still=True)


def previews(views, width=920, spp=8):
    scene=settings(width,round(width*9/16),spp)
    world("839aae", .97)
    for key,layout in LOOK["stage"].items():
        area(key,*layout)
    for view in views:
        pos, point, focal = LOOK['views'][view]
        lens=camera(pos,point,focal,view)
        render(TEMP / f"{view}.png")
        bpy.data.objects.remove(lens,do_unlink=True)
