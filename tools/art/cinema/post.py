"""Scene-linear master passes and an independently graded delivery image."""
from stage import *


def prepare(scene,folder,master=False,relative=False):
    layer=scene.view_layers[0]
    layer.use_pass_diffuse_color=master
    layer.use_pass_vector=master
    layer.use_pass_normal=master
    scene.render.use_compositing=True
    tree=bpy.data.node_groups.new("Opening finish","CompositorNodeTree")
    scene.compositing_node_group=tree
    tree.interface.new_socket(name="Image",in_out="OUTPUT",socket_type="NodeSocketColor")
    def make(kind,x,y):
        n=tree.nodes.new(kind)
        n.location=(x,y)
        return n
    source=make("CompositorNodeRLayers",-770,193)
    source.scene=scene
    add=tree.links.new
    glow=make("CompositorNodeGlare",-476,242)
    glow.inputs["Type"].default_value="Fog Glow"
    glow.inputs['Quality'].default_value='High'
    settings=FILM["render"]
    for key,value in settings["glow"].items():
        glow.inputs[key.title()].default_value=value
    add(source.outputs['Image'],glow.inputs[0])
    picture=glow.outputs['Image']
    if master:
        path=folder/"master"
        path.mkdir(parents=True,exist_ok=True)
        files=make("CompositorNodeOutputFile",-125,-88)
        files.directory="//frames/master/" if relative else str(path)
        files.file_name="#####" if relative else "####"
        files.format.media_type='MULTI_LAYER_IMAGE'
        files.format.file_format='OPEN_EXR_MULTILAYER'
        files.format.color_depth='16'
        files.format.exr_codec=settings["master_codec"]
        files.file_output_items.clear()
        for label,render_pass in (("Beauty","Image"),("Albedo","Diffuse Color"),("Normal","Normal"),("Motion","Vector")):
            socket=source.outputs[render_pass]
            channel=files.file_output_items.new(socket.type,label)
            if label in ("Normal","Motion"):
                channel.override_node_format=True
                channel.format.file_format="OPEN_EXR"
                channel.format.color_depth='16'
                channel.format.exr_codec=settings["vector_codec"]
            if label=="Motion":
                channel.vector_socket_dimensions=4
            add(socket,files.inputs[label])
        if scene.render.resolution_x>FILM["delivery"][0]:
            resize=make("CompositorNodeScale",-126,327)
            ratio=FILM["delivery"][0]/scene.render.resolution_x
            for axis in ("X","Y"):
                resize.inputs[axis].default_value=ratio
            add(picture,resize.inputs[0])
            picture=resize.outputs[0]
    out=make("NodeGroupOutput",271,431)
    out.is_active_output=True
    add(picture,out.inputs[0])
