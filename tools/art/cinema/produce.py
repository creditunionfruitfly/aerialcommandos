"""Build and photograph the original opening. Use Blender's background Python."""
import argparse
from pathlib import Path
import sys
from time import perf_counter
sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT/"tools/art"))
sys.path.insert(0,str(Path(__file__).resolve().parent))

from stage import *
from mesh import reset,save,sidecar
import spring,post,frames

def settings(width,samples,target):
    sc=review.settings(width,round(width*9/16),samples)
    sc.render.fps=FILM["fps"]
    sc.frame_end=FILM['end']
    sc.render.use_persistent_data=True
    sc.render.image_settings.color_mode="RGB"
    quality=FILM["render"]
    for name in ("max_bounces","diffuse_bounces","transmission_bounces","volume_biased",
                 "volume_step_rate","volume_max_steps","volume_bounces",
                 "sample_clamp_indirect","adaptive_threshold","seed"):
        setattr(sc.cycles,name,quality[name])
    sc.cycles.use_adaptive_sampling=True
    sc.cycles.use_animated_seed=False
    sc.render.film_transparent=False
    sc.view_settings.view_transform=quality["view"]
    sc.view_settings.look=quality["view"]+" - "+quality["look"]
    sc.view_settings.exposure=quality["exposure"]
    sc.render.engine="BLENDER_EEVEE" if target=="eevee" else quality["engine"]
    if target=="eevee":
        sc.eevee.taa_render_samples=samples
        sc.eevee.volumetric_samples=42
        sc.eevee.volumetric_tile_size='4'
        sc.eevee.use_volume_custom_range=True
        sc.eevee.volumetric_start=.04
        sc.eevee.volumetric_end=14
        sc.eevee.use_raytracing=True
    if target=="metal":
        preferences=bpy.context.preferences.addons['cycles'].preferences
        preferences.compute_device_type='METAL'
        preferences.refresh_devices()
        for device in preferences.devices:
            device.use=(device.type=='METAL')
        if not any(device.use for device in preferences.devices):
            raise RuntimeError("No Metal device")
        sc.cycles.device='GPU'
        sc.cycles.denoising_use_gpu=True
    else:
        sc.cycles.device='CPU'
    return sc


def editing_copy(scene):
    """Mirror the set cuts in the viewport and keep outputs relative to the scene."""
    for ob in list(scene.objects):
        if ob.type=="CAMERA":
            continue
        first,last=ob["from_frame"],ob["through_frame"]
        if first>1:
            key(ob,"hide_viewport",True,first-1)
            key(ob,"hide_viewport",False,first)
        if last<FILM["end"]:
            key(ob,"hide_viewport",False,last)
            key(ob,"hide_viewport",True,last+1)
    scene.frame_set(1)
    scene.render.filepath="//frames/delivery/#####"
    post.prepare(scene,ROOT/"film/frames",True,relative=True)
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=="VIEW_3D":
                view=area.spaces.active
                view.region_3d.view_perspective="CAMERA"
                view.overlay.show_overlays=False
                view.clip_end=8400


def main(argv):
    parser=argparse.ArgumentParser()
    parser.add_argument("--device",choices=("metal","cpu","eevee"),default="cpu")
    parser.add_argument("--frames",type=int,nargs='*',default=[])
    parser.add_argument("--span",type=int,nargs=2,metavar=("FIRST","LAST"),help="Publish an inclusive range into film/frames")
    parser.add_argument("--step",type=int,default=1)
    parser.add_argument("--proof",action="store_true",help="Send stills to film/frames/proof for approval")
    parser.add_argument("--replace",action="store_true",help="Rerender already completed frames in the span")
    parser.add_argument("--width",type=int,default=640)
    parser.add_argument("--samples",type=int,default=FILM["render"]["samples"])
    parser.add_argument("--master",action="store_true")
    parser.add_argument("--grade",action="store_true")
    parser.add_argument("--stage",choices=("spring","grove","causeway","barracks","hangar","all"),default="spring")
    parser.add_argument("--draft",action="store_true")
    parser.add_argument("--publish",action="store_true",help="Write the complete editable scene and bake the camera export")
    parser.add_argument("--load",action="store_true")
    parser.add_argument("--isolate",action="store_true",help="Keep only --stage in the loaded master scene")
    parser.add_argument("--folder",default="studies")
    parser.add_argument("--without",default="",help="Timing study exclusions, comma separated")
    parser.add_argument("--crop",type=float,nargs=4,metavar=("LEFT","BOTTOM","RIGHT","TOP"),
                        help="Blender render border for detailed lighting and lettering studies only")
    args=parser.parse_args(argv)
    start=perf_counter()
    if args.isolate:
        if not args.load or args.stage=="all":
            raise ValueError("Use --load --isolate --stage with a single set")
        from isolate import isolate
        isolate(bpy.context.scene,args.stage)
    if not args.load:
        reset()
        settings(args.width,args.samples,args.device)
        library()
        import importlib
        import rails
        units=dict(spring=("F01_Steam","F04_Two"),grove=("F05_Grove","F05_Bus"),
                   causeway=("F06_Causeway","F06_Causeway"),barracks=("F07_Barracks","F07_Barracks"),
                   hangar=("F08_Hangar","F08_Title"))
        chosen=units if args.stage=="all" else {args.stage:units[args.stage]}
        if args.stage!="spring":
            rails.library()
        for name,(camera,last) in chosen.items():
            builder=importlib.import_module(name)
            group=builder.build()
            set_interval(group,FILM["markers"][camera][0],FILM["markers"][last][1])
            print("Staged",name,len(group.all_objects),flush=True)
        first=next(iter(chosen.values()))[0]
        sc=bpy.context.scene
        sc.camera=bpy.data.objects[first]
        sc.frame_set(FILM["markers"][first][0])
        if args.draft:
            save("out/art/preview-film.blend")
        if args.publish:
            if args.stage!="all":
                raise ValueError("Only a complete film can be published")
            import tracks
            tracks.export(sc,ROOT/"data/art/opening-tracks.json")
            editing_copy(sc)
            save("film/bath-times-over.blend")
            (ROOT/"film/bath-times-over.blend.prov.yaml").write_text(
                'source: "Original cast, jet, stage and shot animation from tools/art/cinema/produce.py"\n'
                f'tool: "Blender {bpy.app.version_string}"\ndate: "2026-12-29"\nlicense: original\nrole: cinematics\n')
    sc=settings(args.width,args.samples,args.device)
    omit=set(args.without.split(","))
    for ob in sc.objects:
        if ("steam" in omit and "Plume" in ob.name) or ("water" in omit and ob.name=="Travelling rings"):
            ob.hide_render=True
        if "fur" in omit and ob.type=="CURVES":
            ob.hide_render=True
    if "dof" in omit:
        for cam in bpy.data.cameras:
            cam.dof.use_dof=False
    print("Ready in",perf_counter()-start,"resolution",sc.render.resolution_x,sc.render.resolution_y,flush=True)
    if args.span:
        if args.crop or args.without:
            raise ValueError("A production or proof batch cannot contain test overrides")
        return frames.output(sc,args)
    if args.crop:
        l,b,r,t=args.crop
        if not (0<=l<r<=1 and 0<=b<t<=1):
            raise ValueError("Use fractional Blender border coordinates")
        sc.render.use_border=True
        sc.render.use_crop_to_border=True
        sc.render.border_min_x=l
        sc.render.border_min_y=b
        sc.render.border_max_x=r
        sc.render.border_max_y=t
    folder=TEMP/args.folder
    folder.mkdir(parents=True,exist_ok=True)
    if args.grade or args.master:
        post.prepare(sc,folder,args.master)
    for f in args.frames:
        before=perf_counter()
        sc.frame_set(f)
        camera=sc.camera
        path=folder/f"{args.device}-{args.width:04d}-{args.samples:02d}-{f:04d}.png"
        review.render(path)
        print("Timing",f,camera.name,round(perf_counter()-before,3),flush=True)


if __name__=='__main__':
    main(sys.argv[sys.argv.index("--")+1:])
