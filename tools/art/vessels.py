"""Original inflatable fleet for Wet Feet. Each vessel is sculpted in units of
its own pressure radius then converted to metres at the armature boundary.
"""
import argparse
import json
from math import cos, sin, tau, pi, radians
from pathlib import Path
import shutil
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import bpy
import numpy as np
from mathutils import Vector as V
from mesh import Mesh, ROOT, TEMP, X,Y,Z, reset, rot, samples, signed, pose, save, sidecar, export_glb, skeleton
import materials, review
from head import surface

DATA=json.loads((ROOT/"data/art/vessels.json").read_text())
DUSK="Marine"
DARK="Jet"
WATER="Sail"
PEEL="BloodOrange"
EGG="Rind"
CREAM="Pith"
FUR="Fleece"
CARGO="Hull"
SIDES=(-1,1)


def vinyl():
    # One tiny shared, pebbled rubber normal map across all eight paints.
    rng=np.random.default_rng(9162)
    grain=rng.normal(0,.043,size=(64,64,3))
    grain[:,:,2]=1
    grain/=np.linalg.norm(grain,axis=2,keepdims=True)
    normal=materials.bitmap("Vinyl",grain*.5+.5,True)
    for name,color in DATA["colors"].items():
        finish=materials.studio_material(name,color,.28 if name not in (FUR,CARGO) else .63)
        finish.use_backface_culling=True
        t=finish.node_tree
        bump=t.nodes.new("ShaderNodeNormalMap")
        bump.location=(-280,-219)
        t.links.new(materials.texture(t,normal,(-570,-222)),bump.inputs["Color"])
        shader=t.nodes["Principled BSDF"]
        t.links.new(bump.outputs[0],shader.inputs["Normal"])


def trim(g,p,u,v,scale,base=EGG):
    """An original split citrus wheel, with the peel on the outside."""
    n=u.cross(v).normalized()
    for i,(mat,r) in enumerate(((DUSK,1.09),(CREAM,1),(base,.87))):
        a=p+n*i*.024*scale
        g.tube(mat,a-n*.08*scale,a+n*.018*scale,r*scale,12)
    for j in range(6):
        d=u*cos(tau*j/6)+v*sin(tau*j/6)
        a=p+n*.067*scale
        g.tube(CREAM,a,a+d*.89*scale,.046*scale,4)
    g.tube(CREAM,p+n*.033*scale,p+n*.081*scale,.21*scale,8)


def seam(g,c,u,v,thickness,paint,n=28,power=1):
    g.line(paint,[c+u*signed(cos(tau*i/n),power)+v*signed(sin(tau*i/n),power) for i in range(n)],
           thickness,5,loop=True)


def crew(g,bones,p,s,mate=False,rest=False,*,joint="crew",seat="root"):
    """The same forehead and muzzle profile as the hero, sampled sparsely for distance."""
    if not mate or joint != "crew":
        bones[joint]=(seat,p)
    g.bone=joint
    def at(x,y,z):
        return p+V((x,y,z))*s
    g.oval(WATER if not mate else PEEL,at(0,0,.043),(.274*s,.227*s,.328*s),10,6,power=.81)
    # A big orange flotation collar is always visible from outside the craft.
    seam(g,at(0,.004,.178),X*.246*s,Y*.223*s,.054*s,PEEL,14)
    head=at(0,0,.479)
    rings=[[head+surface(t,tau*j/10)*s*1.49 for j in range(10)]
           for t in (0,.15,.34,.5,.653,.81,.94,.993)]
    g.rows(lambda i,j:DARK if i==6 and min(j,9-j)<3 else FUR,rings,caps=(FUR,FUR))
    g.oval(FUR,at(0,.241,.356),(.182*s,.183*s,.092*s),10,5)
    for side in SIDES:
        g.oval(FUR,at(.197*side,-.087,.692),(.066*s,.058*s,.082*s),7,5)
        g.oval(DARK,at(.196*side,-.051,.699),(.046*s,.021*s,.051*s),7,4)
        e=at(.197*side,.157,.579)
        g.oval(DARK,e,(.04*s,.047*s,.038*s),7,5)
        g.oval(CREAM,e+V((side*.022,.029,.016))*s,(.011*s,)*3,5,3)
        g.oval(DARK,at(.091*side,.445,.545),(.034*s,.027*s,.021*s),6,4)
        a=at(.206*side,.017,.084)
        b=at(.312*side,.039,.203)
        c=at(.417*side,.081,.391)
        if side<0:
            c=at(.278*side,.309,.018)
        elif not mate:
            bones["wave"]=(joint,b)
        g.tube(WATER if not mate else PEEL,a,b,(.09*s,.079*s),7)
        if side>0 and not mate:
            g.bone="wave"
        g.tube(FUR,b,c,(.075*s,.055*s),8)
        g.oval(FUR,c,(.073*s,.061*s,.088*s),7,5)
        g.bone=joint
        if rest:
            g.oval(FUR,at(.127*side,.086,-.236),(.108*s,.164*s,.131*s),7,5)
            g.oval(DARK,at(.127*side,.176,-.307),(.082*s,.113*s,.069*s),7,4)


def fan(g,bones,centre,r,frame,key="propeller"):
    g.bone=frame
    g.ring(DUSK,centre,Y,r,.101*r,21,5)
    g.ring(CREAM,centre+Y*r*.051,Y,r,.045*r,21,4)
    bones[key]=(frame,centre)
    g.bone=key
    for i in range(3):
        phi=tau*i/3
        u=X*cos(phi)+Z*sin(phi)
        q=rot(Y,-phi)@rot(X,.182)
        g.oval(WATER,centre+u*.49*r,(.403*r,.051*r,.128*r),9,5,orient=q)
        g.tube(EGG,centre+u*.729*r,centre+u*.82*r,.081*r,6)
    g.tube(DUSK,centre-Y*.153*r,centre+Y*.153*r,.179*r,10)
    g.tube(PEEL,centre-Y*.179*r,centre-Y*.147*r,.13*r,10)
    g.bone=frame


def duck(g,bones):
    g.bone="body"
    # A soft blow-moulded bath duck. A low pressure seam catches the sun.
    g.oval(EGG,(0,-.039,-.057),(.936,1.037,.822),36,20,power=.903,
           deform=lambda x,y,z:(x*(1-.053*y),y,z+.056*y-.038*y*y))
    seam(g,V((0,-.042,-.116)),X*.939,Y*1.034,.012,PEEL,42,.9)
    g.tube(PEEL,(0,-.664,-.424),(0,-.715,-.522),.106,12)
    for side in SIDES:
        # Small raised wings, with three graduated feather ridges.
        q=rot(X,-.173)
        p=V((.845*side,-.116,.089))
        g.oval(EGG,p,(.143,.532,.321),20,10,orient=q,power=.93)
        for i in range(3):
            z=.162-.114*i
            a=p+V((.111*side,-.116+i*.035,z))
            g.oval(EGG,a,(.048,.29-.045*i,.071),12,6,orient=rot(X,-.17+.1*i))
        ring=p+V((.146*side,.153,-.01))
        trim(g,ring,Y*side,Z,.132,PEEL)
    g.bone="tail"
    p=V(bones["tail"][1])
    g.oval(EGG,p,(.367,.449,.419),22,13,orient=rot(X,-.56),power=.876)
    seam(g,p,X*.36,Y*.448,.008,CREAM)
    g.bone="head"
    c=V(bones["head"][1])
    g.oval(EGG,c,(.618,.632,.614),32,19,power=.95)
    for side in SIDES:
        q=rot(Z,-side*.68)
        p=c+V((.393*side,.453,.141))
        g.oval(CREAM,p,(.136,.037,.151),15,9,orient=q)
        g.oval(DARK,p+q@V((-.018*side,.029,.012)),(.099,.038,.115),15,9,orient=q)
        g.oval(CREAM,p+q@V((-.037*side,.065,.047)),(.024,.011,.028),8,5,orient=q)
        g.oval(PEEL,c+V((.437*side,.457,-.049)),(.093,.016,.05),12,7,orient=q)
    g.oval(PEEL,c+V((0,.665,-.16)),(.379,.296,.129),24,12,power=.79,
           deform=lambda x,y,z:(x*(1+.103*y),y,z+.223*y+.118*abs(x)))
    g.oval(PEEL,c+V((0,.696,-.251)),(.294,.203,.063),16,7,power=.88)
    path=[c+V((.344*sin(t),.679+.282*cos(t),-.173-.017*cos(t))) for t in [pi*(i/21-.5) for i in range(22)]]
    g.line("BloodOrange",path,.013,5)
    for side in SIDES:
        g.oval(DUSK,c+V((.129*side,.78,-.021)),(.022,.054,.01),8,5,orient=rot(Z,.345*side))
    # A jaunty plume is the overflow valve.
    g.oval(EGG,c+V((0,-.111,.588)),(.16,.176,.089),16,7)
    g.oval(EGG,c+V((0,-.179,.642)),(.101,.136,.067),13,7,orient=rot(X,-.245))
    g.tube(PEEL,c+V((0,-.257,.651)),c+V((0,-.257,.718)),.051,10)
    g.bone="body"
    # A collar covers the join when the chamber pressure changes.
    ring=c+V((0,-.017,-.334))
    g.oval(WATER,ring,(.611,.599,.123),24,8,power=.78)
    seam(g,ring+Z*.042,X*.604,Y*.593,.019,CREAM,32)


def rindcraft(g,bones):
    g.bone="body"
    g.oval(PEEL,(0,.025,.0),(.749,.897,.321),23,11,power=.8)
    seam(g,V((0,.025,0)),X*.751,Y*.897,.032,CREAM)
    for side in SIDES:
        # Inflatable swept pods with inset orange impellers at the back.
        p=V((side*.709,-.16,.012))
        g.oval(WATER,p,(.259,.638,.194),16,8,power=.801,orient=rot(Z,.19*side))
        g.oval(DUSK,p-Y*.193,(.168,.428,.134),13,7,orient=rot(X,-.73))
        g.oval(PEEL,p+Y*.424,(.193,.212,.204),12,7)
        g.tube(DUSK,(side*.436,.43,-.053),(side*.436,.976,-.029),.066,9)
        g.tube(EGG,(side*.436,.867,-.029),(side*.436,.92,-.03),.072,9)
        trim(g,p+Z*.201,X,Y,.128)
    g.oval(WATER,(0,.201,.267),(.391,.373,.137),17,8,power=.74)
    seam(g,V((0,.198,.373)),X*.313,Y*.266,.034,CREAM,18)
    g.box(DUSK,(0,-.686,.263),(.21,.388,.149),bevel=.034)
    fan(g,bones,V((0,-.914,.274)),.346,"body")
    crew(g,bones,V((0,.179,.432)),.441)


def blimp(g,bones,tanker):
    base,accent=(WATER,PEEL) if tanker else (PEEL,WATER)
    for sign,part in ((1,"front"),(-1,"rear")):
        g.bone=part
        cy=bones[part][1].y
        c=V((0,cy,0))
        # Soft joined pressure bags carry raised bands and a laced waist.
        g.oval(base,c,(.93,1.115,.889),26,13,power=.829)
        for phi,width,paint in ((.01,.047,CREAM),(.104,.019,EGG),(.807,.057,accent)):
            radial=(1-(abs(phi)/1.115)**(2/.829))**(.829/2)
            seam(g,c+Y*sign*phi,X*.929*radial,Z*.891*radial,width,paint,20,.829)
        g.box(DUSK,(0,cy,-.896),(.788,1.39,.288),bevel=.067)
        g.box(CREAM,(0,cy,-.803),(.821,1.396,.073),bevel=.031)
        for side in SIDES:
            stem=V((side*.384,cy,-.842))
            g.tube(PEEL,stem,stem+X*side*.433+Z*.484,.041,7)
            for j in (-1,0,1):
                g.box(WATER,(.395*side,cy+.341*j,-.886),(.032,.251,.097),bevel=.014)
            if part=="front":
                trim(g,V((side*.942,.416,.022)),Y*side,Z,.252,PEEL if tanker else EGG)
                g.oval(accent,(.86*side,.936,-.72),(.372,.291,.154),14,7)
            else:
                g.oval(accent,(.762*side,-1.496,.199),(.535,.399,.114),14,7,
                       orient=rot(Y,-side*.143),power=.79)
                g.oval(accent,(.337*side,-1.535,.688),(.113,.366,.5),13,6,orient=rot(Y,.29*side))
    g.bone="rear"
    fan(g,bones,V((0,-1.884,0)),.363,"rear")
    if tanker:
        # A giant bent straw and citrus badge distinguish the tanker even
        # in silhouette, with the chute and docking collar visible from behind.
        g.bone="front"
        stem=V((.045,.61,.865))
        g.tube(DUSK,stem,stem+Z*.112,.208,16)
        g.tube(CREAM,stem+Z*.103,stem+Z*.143,.18,16)
        curve=[stem+Z*.113,stem+Z*.379,stem+V((0,.039,.482)),
               stem+V((0,.114,.539)),stem+V((0,.22,.574)),stem+V((0,.58,.613))]
        g.line(PEEL,curve,.102,12,steps=2)
        for i in range(8):
            tube=samples(curve,5)
            j=7+i*2
            g.ring(CREAM,tube[j],V(tube[j+1])-V(tube[j-1]),.105,.023,10,4)
        tip=curve[-1]
        g.tube(DUSK,tip,tip+Y*.006,.073,12)
        trim(g,V((0,1.917,0)),-X,Z,.342,PEEL)
        g.bone="rear"
        throat=[(0,-.658,-.945),(0,-1.014,-1.14),(.003,-1.662,-1.317),(-.099,-2.268,-1.312)]
        g.line(DUSK,throat,.049,8,steps=4)
        g.tube(PEEL,throat[-1],(-.102,-2.56,-1.297),(.087,.244),12)
        g.ring(CREAM,(-.102,-2.56,-1.297),Y,.232,.027,12,4)
    else:
        g.bone="front"
        for side in SIDES:
            base=V((side*.25,1.315,-.888))
            g.tube(DUSK,base,base+Y*.392,.083,9)
            g.tube(EGG,base+Y*.341,base+Y*.41,.09,9)
    p=V((-1.022,.927,-.55))
    crew(g,bones,p,.373)
    crew(g,bones,V((1.022,.927,-.55)),.373,mate=True)


def peelboat(g,bones):
    g.bone="body"
    c=V((0,0,-.438))
    g.oval(DUSK,c,(.78,1.052,.286),24,10,power=.59)
    seam(g,c+Z*.091,X*.781,Y*1.053,.057,PEEL,25,.61)
    g.oval(WATER,c+Z*.208,(.723,.91,.184),21,9,power=.69)
    for side in SIDES:
        p=V((.536*side,.039,-.152))
        g.oval(EGG,p,(.134,.871,.148),16,7,power=.688)
        for i in (-1,0,1):
            g.ring(CREAM,p+Y*i*.403,Y,.149,.018,10,4)
    g.oval(PEEL,(0,.672,-.079),(.482,.291,.161),18,9,power=.737)
    trim(g,V((0,.603,.091)),X,Y,.183)
    g.oval(DUSK,(0,.192,-.047),(.369,.336,.112),13,7)
    g.tube(DUSK,(0,-.701,-.257),(0,-.701,.315),.098,8)
    fan(g,bones,V((0,-.58,.325)),.465,"body")
    crew(g,bones,V((0,.173,.081)),.615)


def barge(g,bones):
    for sign,part in ((1,"front"),(-1,"rear")):
        g.bone=part
        cy=bones[part][1].y
        c=V((0,cy,-.403))
        g.oval(DUSK,c,(.942,.91,.313),20,9,power=.446)
        g.oval(WATER,c+Z*.108,(.945,.886,.267),20,9,power=.41)
        for side in SIDES:
            p=V((.852*side,cy,-.085))
            g.oval(PEEL,p,(.143,.869,.143),15,6,power=.703)
            for i in (-1,0,1):
                g.ring(CREAM,p+Y*i*.437,Y,.147,.024,10,4)
            if part=="rear":
                for j in (-1,1):
                    g.box(CARGO,(.405*side,cy+j*.329,.094),(.55,.554,.291),bevel=.045)
                    g.box(EGG,(.405*side,cy+j*.329,.219),(.12,.575,.066),bevel=.011)
                    for x in (-.181,.181):
                        g.box(DUSK,(.405*side+x,cy+j*.329,.133),(.041,.565,.222),bevel=.009)
            else:
                p=V((side*.47,cy+.209,.077))
                g.oval(DUSK,p,(.224,.214,.186),12,6)
                q=V((0,.319,.197))
                g.tube(WATER,p,p+q,.078,10)
                g.tube(EGG,p+q*.77,p+q*.88,.089,10)
                g.tube(DUSK,p+q,p+q*1.08,.089,10)
    g.bone="front"
    g.box(CREAM,(0,.389,.014),(.832,.531,.188),bevel=.033)
    g.box(DUSK,(0,.389,.102),(.866,.566,.061),bevel=.026)
    crew(g,bones,V((-.177,.385,.169)),.449)
    crew(g,bones,V((.177,.385,.169)),.449,mate=True)


def rescue(g,bones,umbrella):
    g.bone="body"
    if umbrella:
        for name in (CREAM,PEEL):
            bpy.data.materials[name].use_backface_culling=False
        cap=V((0,0,.841))
        g.tube(DUSK,(0,0,-.023),cap+Z*.126,.019,9)
        g.line(CREAM,[(0,0,.06),(0,0,-.09),(-.091,.018,-.108),(-.103,.031,-.02)],.022,7,steps=3)
        n=32
        rows=[]
        for d in (.994,.931,.754,.526,.259,.008):
            row=[]
            for j in range(n):
                a=tau*j/n
                drop=.38*d**1.8+.034*cos(a*8)*d+.155
                row.append(cap+V((cos(a)*d,sin(a)*d,.326-drop)))
            rows.append(row)
        g.rows(lambda i,j:PEEL if (j//4)%2 else CREAM,rows,caps=(None,EGG))
        g.line(EGG,rows[0],.019,5,loop=True)
        for i in range(8):
            g.line(DUSK,[row[4*i]-Z*.009 for row in rows],.008,4)
        g.oval(EGG,cap+Z*.177,(.047,.047,.049),10,5)
        g.bone="body"
        # Short lines support the passenger's safety belt.
        for side in SIDES:
            p=V((side*.135,.044,-.283))
            g.line(CREAM,[p,rows[0][0 if side>0 else 16]],.013,5)
        p=V((0,.077,-.237))
        s=.519
        g.oval(DUSK,p-Z*.06,(.196,.19,.089),12,6)
    else:
        n=24
        loops=[]
        for i in range(n+1):
            a=i*tau/n
            r=X*cos(a)+Y*sin(a)
            loops.append([r*(.645+.275*cos(tau*j/10))+Z*(.239*sin(tau*j/10)) for j in range(10)])
        g.rows(lambda i,j:CREAM if (i//3)%2 else PEEL,loops,flip=True)
        g.oval(DUSK,(0,0,-.078),(.444,.443,.087),12,7)
        seam(g,V((0,0,0)),X*.926,Y*.926,.019,EGG,30)
        p=V((0,0,.172))
        s=.819
    crew(g,bones,p,s,rest=True)


def build(name):
    reset()
    vinyl()
    shapes=DATA["hulls"][name]
    radius=next(iter(shapes.values()))[0]
    bones={"root":(None,V((0,0,0)))}
    for part,params in shapes.items():
        bones[part]=("root",V(params[1:])/radius)
    g=Mesh(name)
    if name=="duck": duck(g,bones)
    elif name=="rindcraft": rindcraft(g,bones)
    elif name in ("pith","juicebox"): blimp(g,bones,name=="juicebox")
    elif name=="peelboat": peelboat(g,bones)
    elif name=="barge": barge(g,bones)
    elif name in ("umbrella","ring"): rescue(g,bones,name=="umbrella")
    else: raise ValueError("Unknown craft "+name)
    rig=skeleton(name,{key:(parent,V(p)*radius) for key,(parent,p) in bones.items()},
                 {key:radius*.143 for key in bones})
    rig.show_in_front=False
    g.verts=[tuple(V(p)*radius) for p in g.verts]
    ob=g.build(rig)
    motion="wave" if name!="duck" else "tail"
    for i in range(9):
        turn=sin(i*tau/4)
        angle=.246 if motion=="wave" else .046
        pose(rig,motion,1+i*9,(turn*angle*.57,0,turn*angle))
    scene=bpy.context.scene
    scene.frame_start=1
    scene.frame_end=73
    scene.frame_set(1)
    rig.animation_data.action.name="idle"
    rig["collision"]=json.dumps(shapes)
    ob.data.calc_loop_triangles()
    print("Report",name,"triangles",len(ob.data.loop_triangles),"materials",len(ob.data.materials))
    return radius


def publish(name,freeze):
    glb=TEMP/f"{name}.glb"
    export_glb(glb)
    print("Report",name, "bytes",glb.stat().st_size)
    if freeze:
        if glb.stat().st_size>DATA['max_bytes']:
            raise ValueError(f"{name} exceeds the download budget")
        save(f"art/vessels/{name}.blend")
        sidecar(f"art/vessels/{name}.blend","Original rubber hulls, crew and motion from tools/art/vessels.py")
        shutil.copyfile(glb,ROOT/f"art/export/{name}.glb")
        sidecar(f"art/export/{name}.glb",f"Original export from art/vessels/{name}.blend via tools/art/vessels.py")


def preview(name,radius,width,spp):
    size=radius*(1.6 if name in ("pith","juicebox","barge") else 1.0)
    scene=review.settings(width,width,spp)
    review.world("849bad",.82)
    for key,(p,e,color,w) in review.LOOK['stage'].items():
        review.area(key,V(p)*size,e*size**2,color,w*size)
    point=V((0,0,0))
    if name=="duck": point=Z*radius*.276
    if name in ("umbrella","ring"): point=Z*radius*.28
    origin=point+V((2.54,3.29,1.496))*size
    review.camera(origin,point,44 if name=="duck" else 51)
    review.render(TEMP/f"vessel-{name}.png")


def main(argv):
    parser=argparse.ArgumentParser()
    parser.add_argument("--models",nargs="+",default=[k for k in DATA["hulls"] if k not in DATA["theater"]])
    parser.add_argument("--publish",action="store_true")
    parser.add_argument("--preview",action="store_true")
    parser.add_argument("--width",type=int,default=512)
    parser.add_argument("--spp",type=int,default=7)
    args=parser.parse_args(argv)
    for name in args.models:
        radius=build(name)
        publish(name,args.publish)
        if args.preview:
            preview(name,radius,args.width,args.spp)


if __name__=='__main__':
    main(sys.argv[sys.argv.index("--")+1:])
