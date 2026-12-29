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
    sc.cycles.max_bounces=4
    sc.cycles.diffuse_bounces=1
    sc.cycles.transmission_bounces=3
    sc.cycles.volume_biased=True
    sc.cycles.volume_step_rate=7
    sc.cycles.volume_max_steps=45
    sc.cycles.volume_bounces=0
    sc.cycles.sample_clamp_indirect=4
    sc.cycles.use_adaptive_sampling=True
    sc.cycles.adaptive_threshold=.079
    sc.cycles.seed=128
    sc.cycles.use_animated_seed=False
    sc.render.film_transparent=False
    sc.view_settings.view_transform="AgX"
    sc.view_settings.look="AgX - Medium High Contrast"
    sc.view_settings.exposure=.12
    sc.render.engine="BLENDER_EEVEE" if target=="eevee" else "CYCLES"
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


def main(argv):
    parser=argparse.ArgumentParser()
    parser.add_argument("--device",choices=("metal","cpu","eevee"),default="cpu")
    parser.add_argument("--frames",type=int,nargs='*',default=[])
    parser.add_argument("--span",type=int,nargs=2,metavar=("FIRST","LAST"),help="Publish an inclusive range into film/frames")
    parser.add_argument("--step",type=int,default=1)
    parser.add_argument("--proof",action="store_true",help="Send stills to film/frames/proof for approval")
    parser.add_argument("--replace",action="store_true",help="Rerender already completed frames in the span")
    parser.add_argument("--width",type=int,default=640)
    parser.add_argument("--samples",type=int,default=6)
    parser.add_argument("--master",action="store_true")
    parser.add_argument("--grade",action="store_true")
    parser.add_argument("--draft",action="store_true")
    parser.add_argument("--load",action="store_true")
    parser.add_argument("--folder",default="studies")
    parser.add_argument("--without",default="",help="Timing study exclusions, comma separated")
    args=parser.parse_args(argv)
    start=perf_counter()
    if not args.load:
        reset()
        settings(args.width,args.samples,args.device)
        library()
        spring.build()
        if args.draft:
            save("out/art/preview-film.blend")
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
        return frames.output(sc,args)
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
