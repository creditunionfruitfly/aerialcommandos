"""Portable boarding stairs and physical camera marks for the first briefing."""
import argparse
from pathlib import Path
import math
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
sys.path.insert(0,str(Path(__file__).resolve().parent))

from stage import *
import mesh
import tracks

DESIGN=json.loads((ROOT/"data/art/briefing.json").read_text())
EQ=DESIGN["equipment"]


def local(vector):
    x,y,z=vector
    return V((x,-z,y))


def handle(g,low,high,end,side):
    """Continuous exterior from the stair run, around the return, to the deck."""
    config=EQ["handrail"]
    paint="Sand paint"
    frame="Ground crew green"
    radius,post,bend=config["radius"],config["post"],config["return"]
    steps,n=config["bend_steps"],config["sides"]
    rise=Z*EQ["rail"]
    incline=(high-low).normalized()
    pitch=math.atan2(incline.z,incline.x)
    y=Y*side
    rings=[]

    def section(p,direction,r=radius):
        across=direction.cross(Y)
        rings.append([p+r*(Y*cos(i*tau/n)+across*sin(i*tau/n)) for i in range(n)])

    def sweep(center,first,last):
        for i in range(steps+1):
            angle=first+(last-first)*(i/steps)
            section(center+bend*(X*sin(angle)+Z*cos(angle)),X*cos(angle)-Z*sin(angle))

    section(low+rise,incline)
    sweep(high+rise+X*(bend*math.tan(pitch/2))-Z*bend,-pitch,0)
    sweep(end+rise-(X+Z)*bend,0,pi/2)
    offset,width,cuff=config["collar"]
    bearing=end+rise-Z*(bend+offset)
    section(bearing,-Z)
    change=len(rings)-1
    section(bearing-Z*width/4,-Z,post)
    section(end,-Z,post)
    g.rows(lambda i,j:paint if i<change else frame,rings,caps=(paint,frame))

    # The metal collars cover the change of finish. The recessed hex heads
    # sit on the outside, leaving the inside smooth for an approaching paw.
    washer,head,depth=config["clip"]
    corner=end+rise
    for axis in (X,Z):
        p=corner-axis*(bend+offset)
        g.tube("Steel",p-axis*width/2,p+axis*width/2,cuff,n)
        seat=p+y*cuff
        g.tube(frame,seat-y*depth,seat+y*depth/3,washer,n)
        g.tube("Steel",seat,seat+y*depth,head,6,smooth=False)


def steelwork():
    for name,params in EQ["materials"].items():
        materials.studio_material(name,*params)
    g=Mesh("Boarding stairs")
    frame="Ground crew green"
    warning="Orange stripe"
    pale="Sand paint"
    length,width,h=EQ["platform"]
    run,n=EQ["run"],EQ["steps"]
    stride=run/n
    lift=h/n
    start=-length/2-run
    lip=length/2
    # The top sheet is level with the Colonel's foot origin.
    g.box(frame,(0,0,h-.066),(length,width,.127),bevel=.019)
    g.box("Steel",(0,0,h-.006),(length-.023,width-.021,.012),bevel=.004)
    g.box(warning,(lip-.023,0,h-.048),(.062,width,.071),bevel=.007)
    for j in range(n):
        p=V((start+(j+.5)*stride,0,(j+1)*lift))
        g.box("Steel",p-Z*.024,(stride+.014,EQ["tread"],.048),bevel=.008)
        for k in (-1,1):
            g.box("Tyre",p+X*k*.067,(.042,EQ["tread"]-.07,.009),bevel=.003)
        g.box(warning,p-X*(stride*.5)-Z*.019,(.038,EQ["tread"],.051),bevel=.008)
    for s in (-1,1):
        side=EQ["handrail"]
        edge=s*width*side["edge"]
        for station,radius in ((start+.219,EQ["caster"]),(lip-.181,EQ["roller"])):
            center=V((station,edge,radius))
            for offset in (-.04,.04):
                g.box("Steel",center+V((0,offset,.074)),(.078,.016,.184),bevel=.006)
            g.tube("Tyre",center-Y*.043,center+Y*.043,radius,14)
            g.tube("Steel",center-Y*.048,center+Y*.048,radius*.53,12)
            g.tube(frame,center-Y*.057,center+Y*.057,radius*.24,8)
        g.box(frame,((start+lip)*.5,edge,.231),(lip-start-.214,.073,.069),bevel=.011)
        low=V((start+.007,edge,lift-.063))
        high=V((-lip,edge,h-side["drop"]))
        g.line(frame,[low,high,high+X*length],.057,7)
        g.tube(frame,(lip-.062,edge,.237),(lip-.062,edge,h),.047,8)
        g.tube(frame,(-lip+.056,edge,.237),(-lip+.056,edge,h),.047,8)
        g.tube(frame,(lip-.062,edge,.237),(-lip+.056,edge,h),.036,8)
        g.tube(frame,(lip-.062,edge,h),(start+.523,edge,.231),.035,7)
        g.tube(frame,(-lip+.056,edge,h),(start+.523,edge,.231),.037,7)
        for x in (lip-.152,-lip+.069):
            p=V((x,edge,.292))
            g.tube(pale,p,p+Z*.126,.053,7)
        rail=EQ["rail"]
        for t in (.056,.534,1):
            p=low.lerp(high,t)
            g.tube(frame,p,p+Z*(rail-.14),.026,8)
            g.tube(pale,p+Z*(rail-.156),p+Z*rail,.029,8)
        q=high+X*(length*side["end"])
        handle(g,low,high,q,s)
        mid=Z*rail*.481
        g.line(pale,[low+mid,high+mid,q+mid],.027,8)
        for i in range(7):
            v=high+X*(.081+.171*i)+Y*(s*.072)
            g.box(warning,v,(.054,.011,.103),orient=rot(Y,.558))
    for x in (start+.297,lip-.182):
        g.box(frame,(x,0,.242),(.082,width*.944,.076),bevel=.012)
    return g.build()


def linked(source,name,pose):
    with bpy.data.libraries.load(str(ROOT/source),link=True) as (library,chosen):
        assert name in library.collections
        chosen.collections=[name]
    group=chosen.collections[0]
    actor=empty(name,local(pose["position"]))
    actor.instance_type="COLLECTION"
    actor.instance_collection=group
    actor.rotation_euler.z=radians(pose["yawDeg"])
    return actor


def blocking(deck):
    scene=bpy.context.scene
    place(deck,local(DESIGN["stairs"]["position"]),angle=(0,0,radians(DESIGN["stairs"]["yawDeg"])))
    linked("art/jets/tangent.blend","Tangent",dict(position=(0,0,0),yawDeg=0))
    linked("art/characters/cast.blend","Marmalade.Biped",DESIGN["actor"])
    ground=Mesh("Ramp")
    ground.box("Paving",(0,0,-1.865),(180,195,.129))
    for s in (-1,1):
        ground.box("Orange stripe",(s*3.5,0,-1.799),(.073,42,.003))
    ground.build()
    review.world("c0d6e1",.814)
    lamp("Ramp sun",(-17.682,31.451,29.43),3.4,"ffe4b6",.027,(0,0,0),"SUN")
    lamp("Reflection from the nose",(.49,4.783,2.416),51,"fff3de",1.482,(-3,3,1))
    scene.frame_end=DESIGN["end"]
    scene.render.fps=DESIGN["fps"]


def camera_sheet():
    output={key:DESIGN[key] for key in ("fps","end","actor","stairs")}
    output["shots"]=[]
    for name,parameters in DESIGN["markers"].items():
        horizontal=DESIGN["sensor"]
        a,b,lens,stop=parameters
        if name=="B02_Call":
            lens=horizontal*(9/16)/(2*math.tan(radians(DESIGN["pilot_fov"])/2))
        FILM["markers"][name]=(a,b,lens,stop)
        camera=make_cam(name)
        camera.data.clip_start=DESIGN["near"]
        for f,eye,aim in DESIGN["cameras"][name]:
            shoot(camera,f,local(eye),local(aim))
        track=tracks.shot(camera)
        track["fovYDeg"]=tracks.number(math.degrees(2*math.atan(horizontal*(9/16)/(2*lens))))
        output["shots"].append(track)
        del FILM["markers"][name]
    return output


def main(args):
    mesh.reset()
    scene=review.settings(args.width,round(args.width*9/16),args.samples)
    stairs=steelwork()
    path=TEMP/"stairs.glb"
    mesh.export_glb(path)
    blocking(stairs)
    sheet=camera_sheet()
    tracks.write_tracks(sheet,TEMP/"briefing-tracks.json")
    scene.camera=bpy.data.objects["B01_Step"]
    scene.frame_set(1)
    if args.publish:
        target="art/export/stairs.glb"
        (ROOT/target).write_bytes(path.read_bytes())
        mesh.sidecar(target,"Original folded handrails, collars, casters and upper platform in tools/art/cinema/briefing.py")
        # Assign relative paths only after each linked library has been loaded.
        for library in bpy.data.libraries:
            library.filepath="//../"+Path(library.filepath).relative_to(ROOT).as_posix()
        bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/"film/briefing.blend"),compress=True,
                                    check_existing=False,relative_remap=False)
        (ROOT/"film/briefing.blend.prov.yaml").write_text(
            'source: "Original first briefing, linked cast, aircraft and boarding stairs with cameras by tools/art/cinema/briefing.py"\n'
            f'tool: "Blender {bpy.app.version_string}"\ndate: "2026-12-29"\nlicense: original\nrole: cinematics\n')
    for f in args.frames:
        scene.frame_set(f)
        print("Briefing",f,scene.camera.name,flush=True)
        review.render(TEMP/f"briefing-{f:03d}.png")


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--publish",action="store_true")
    parser.add_argument("--frames",nargs="*",type=int,default=[])
    parser.add_argument("--width",type=int,default=512)
    parser.add_argument("--samples",type=int,default=4)
    main(parser.parse_args(sys.argv[sys.argv.index("--")+1:]))
