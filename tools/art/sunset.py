"""A banked evening over water. All geometry, lighting and compositing in Cycles."""
import json
from math import cos, sin, tau, radians
from random import Random
import bpy
from mathutils import Matrix
from mesh import Mesh, V, X,Y,Z, ROOT, DESIGN, rot
from materials import srgb, studio_material
from review import world,area
import tangent

S=json.loads((ROOT/"data/art/key-art.json").read_text())["title"]


def vector(camera,u,v):
    c=camera.data
    x=(u-.5+c.shift_x)*c.sensor_width/c.lens
    y=((.5-v)*9/16+c.shift_y)*c.sensor_width/c.lens
    return camera.matrix_world.to_quaternion()@V((x,y,-1))


def rgb(hexcode,intensity=1):
    return (*[v*intensity for v in srgb(hexcode)],1)


class Nodes:
    def __init__(self,owner):
        self.tree=owner.node_tree
        self.tree.nodes.clear()

    def node(self,name,x,y,values=None):
        n=self.tree.nodes.new("ShaderNode"+name)
        n.location=(x,y)
        for key,value in (values or {}).items():
            self.wire(n.inputs[key],value)
        return n

    def wire(self,target,value):
        if isinstance(value,bpy.types.NodeSocket):
            self.tree.links.new(value,target)
        else:
            target.default_value=value

    def math(self,op,a,b,x,y):
        o=self.node("Math",x,y,{0:a,1:b})
        o.operation=op
        return o.outputs[0]

    def vec(self,op,a,b,x,y):
        o=self.node("VectorMath",x,y)
        o.operation=op
        self.wire(o.inputs[0],a)
        if op=="SCALE":
            self.wire(o.inputs['Scale'],b)
        elif b is not None:
            self.wire(o.inputs[1],b)
        return o.outputs["Value" if op in ("LENGTH","DOT_PRODUCT") else "Vector"]

    def ramp(self,inp,values,x,y):
        r=self.node("ValToRGB",x,y,{0:inp})
        r.color_ramp.interpolation="EASE"
        sections=r.color_ramp.elements
        sections.remove(sections[-1])
        for i,(f,col) in enumerate(values):
            e=sections.new(f) if i else sections[0]
            e.position=f
            e.color=col
        return r.outputs["Color"]

    def material(self,source,x,y,volume=False):
        self.node("OutputMaterial",x,y,{"Volume" if volume else "Surface":source})


def sky(camera):
    u,v,power,diameter=S["sun"]
    centre=vector(camera,u,v).normalized()
    print("Sun direction",centre, "camera",camera.location)
    w=world("486680",1)
    n=Nodes(w)
    d=n.node("TexCoord",-1420,0).outputs["Generated"]
    z=n.vec("DOT_PRODUCT",d,Z,-1180,110)
    z=n.math("ADD",z,.43,-964,135)
    gradient=[(h+.43,rgb(col,f)) for h,col,f in S["sky"]]
    color=n.ramp(z,gradient,-745,150)
    a=n.vec("DOT_PRODUCT",d,centre,-1180,-310)
    a=n.math("MAXIMUM",a,0,-970,-310)
    for i,(falloff,f,c) in enumerate(S["halo"]):
        e=n.math("POWER",a,falloff,-727,-182-i*210)
        tint=n.vec("SCALE",rgb(c,f)[:3],e,-521,-182-i*210)
        color=n.vec("ADD",color,tint,-252+i*193,200-i*120)
    l=n.math("GREATER_THAN",a,cos(diameter*.5),-426,-990)
    sun=n.vec("SCALE",rgb("fff0cb",62)[:3],l,-208,-881)
    color=n.vec("ADD",color,sun,545,40)
    lighting=n.node("Background",766,60,{"Color":color,"Strength":.68})
    n.node("OutputWorld",972,61,{"Surface":lighting.outputs[0]})
    area("Evening",centre*50,power,"ffb965",diameter*1.1,sun=True)
    for key in ("key","edge","bounce"):
        p,e,c,size=S[key]
        lamp=area(key,p,e,c,size,aim=(0,2.32,1.13))
        lamp.data.shape="RECTANGLE"
        lamp.visible_glossy=False
        lamp.data.size_y=1.11 if key=="key" else .68
    # A reflected wash from the panel keeps the stitching and gloves visible.
    panel=area("Panel wash",(-.34,2.85,.981),3.8,"91ecfe",.69,aim=(0,2.29,.835))
    panel.visible_glossy=False
    return centre


def canopy():
    clear=bpy.data.materials["Canopy"]
    n=Nodes(clear)
    glass=n.node("BsdfTransparent",-413,74,{"Color":(.949,.974,.997,1)})
    reflected=n.node("BsdfAnisotropic",-417,-92,{"Color":(.91,.97,1,1),"Roughness":.088})
    fresnel=n.node("Fresnel",-716,318,{"IOR":1.278})
    f=n.math("MULTIPLY",fresnel.outputs[0],.492,-461,321)
    mix=n.node("MixShader",0,157,{0:f,1:glass.outputs[0],2:reflected.outputs[0]})
    n.material(mix.outputs[0],228,87)


def portrait_filter(camera):
    """A transparent graduated filter in front of the lens leaves space for type."""
    mat=studio_material("Blue graduated filter","061322")
    n=Nodes(mat)
    coordinate=n.node("TexCoord",-1010,325).outputs["UV"]
    x=n.node("SeparateXYZ",-810,325,{0:coordinate}).outputs[0]
    mask=n.ramp(x,[(t,(v,v,v,1)) for t,v in S["vignette"]],-530,321)
    glass=n.node("BsdfTransparent",-287,81)
    tint=n.node("Emission",-284,-88,{"Color":rgb("081e31"),"Strength":.74})
    mix=n.node("MixShader",0,185,{0:mask,1:glass.outputs[0],2:tint.outputs[0]})
    n.material(mix.outputs[0],243,192)
    g=Mesh("Graduated filter")
    uv=[(-.05,-.05),(1.05,-.05),(1.05,1.05),(-.05,1.05)]
    g.poly(mat.name,[camera.location+vector(camera,u,1-v)*.041 for u,v in uv],uv=uv)
    ob=g.build()
    ob.visible_shadow=False
    ob.visible_diffuse=False
    ob.visible_glossy=False
    ob.visible_transmission=False
    ob.visible_volume_scatter=False


def wingman(camera,position,bank,orientation,number):
    u,v,distance=position
    center=camera.location+vector(camera,u,v)*distance
    g=tangent.airframe()
    g.name=f"Formation {number}"
    # At this distance the pilot is seen in silhouette. The landing assembly is retracted.
    g.shaders=["Graphite" if n in ("Starboard","Port","Phosphor","Incandescent") else n for n in g.shaders]
    for i,bone in enumerate(g.weights):
        if bone=="gear":
            x,y,z=g.verts[i]
            g.verts[i]=(x*.3,y*.7,z*.14)
    ob=g.build()
    ob.location=center
    forward=V(orientation).normalized()
    right=forward.cross(Z).normalized()
    up=right.cross(forward).normalized()
    matrix=Matrix((right,forward,up)).transposed().to_quaternion()@rot(Y,radians(bank))
    ob.rotation_mode="QUATERNION"
    ob.rotation_quaternion=matrix
    screen=camera.matrix_world.to_quaternion()
    vapor_material=studio_material(f"Vapour {number}","fff0df",.98,0,.83)
    bs=vapor_material.node_tree.nodes.get("Principled BSDF")
    bs.inputs["Alpha"].default_value=.52
    bs.inputs["Transmission Weight"].default_value=.29
    soft=studio_material(f"Wake {number}","ffd49a",.84,0,.64)
    soft.node_tree.nodes.get("Principled BSDF").inputs["Alpha"].default_value=.105
    vapor=Mesh(f"Condensation {number}")
    for side in (-1,1):
        root=center+matrix@V((side*4.68,-3.61,-.08))
        path=[]
        widths=[]
        for i in range(82):
            t=i/81
            path.append(root-forward*(t*78-t*t*39)+(screen@Y)*(t*t*55-t*t*t*16)
                        +(screen@X)*(-t*t*11+t*t*t*34)+Z*(.086*t*sin(88*t+side)))
            widths.append(.055+.47*t+.11*sin(22*t+side)*t)
        vapor.line(vapor_material.name,path,widths,9,caps=False)
        rng=Random(7108+side)
        for j in range(3):
            track=[]
            w=[]
            for i,p in enumerate(path):
                t=i/81
                track.append(p+(screen@Y)*(sin(j*2.20+t*14)*.62*t+.16*rng.uniform(-1,1)*t)
                             +Z*(cos(j*2.3+t*22)*.76*t))
                w.append(widths[i]*rng.uniform(.86,1.51)*1.32)
            vapor.line(soft.name,track,w,7,caps=False)
    vapor.build()


def weather(camera):
    sky(camera)
    clouds(camera)
    water(camera)
    canopy()
    fittings()
    portrait_filter(camera)
    right=camera.matrix_world.to_quaternion()@X
    up=camera.matrix_world.to_quaternion()@Y
    aim=right*.81-up*.224-vector(camera,.44,.27).normalized()*.41
    wingman(camera,S["wingman"],47,aim,1)


def clouds(camera):
    mat=studio_material("Thermals","e6ebff")
    n=Nodes(mat)
    coord=n.node("TexCoord",-1276,375)
    p=n.vec("SUBTRACT",coord.outputs["Generated"],(.5,.5,.5),-1030,390)
    p=n.vec("MULTIPLY",p,(1,1,1.03),-796,446)
    radius=n.vec("LENGTH",p,None,-595,409)
    actual=n.node("NewGeometry",-1216,-173).outputs["Position"]
    cloud=n.node("TexNoise",-997,-149,{"Vector":actual,"Scale":.074,"Detail":5.75,
                                         "Roughness":.643,"Distortion":.39})
    puffs=n.node("TexNoise",-719,-219,{"Vector":actual,"Scale":.029,"Detail":3.07,
                                         "Roughness":.61})
    soft=n.math("MULTIPLY",cloud.outputs["Fac"],.94,-425,-136)
    broad=n.math("MULTIPLY",puffs.outputs["Fac"],.63,-421,-358)
    edge=n.math("ADD",soft,broad,-183,-162)
    blob=n.math("SUBTRACT",edge,radius,18,-90)
    density=n.node("MapRange",225,81,{"Value":blob,"From Min":.528,"From Max":.821,
                                        "To Min":0,"To Max":.21}).outputs[0]
    scattering=n.node("VolumeScatter",504,186,{"Color":rgb("ebedff"),"Density":density,"Anisotropy":.35})
    n.material(scattering.outputs[0],762,167,volume=True)
    rng=Random(DESIGN['seed'])
    mat.cycles.volume_sampling="MULTIPLE_IMPORTANCE"
    scene=bpy.context.scene
    scene.cycles.volume_step_rate=2.6
    scene.cycles.volume_max_steps=94
    scene.cycles.volume_bounces=1
    for i,(u,v,d,w,l,h) in enumerate(S["clouds"]):
        g=Mesh(f"Cloud bank {i:02d}")
        g.oval(mat.name,(0,0,0),(w,l,h),24,13)
        ob=g.build()
        ob.location=camera.location+vector(camera,u,v)*d
        ob.rotation_euler[2]=rng.uniform(-.34,.51)
        ob.visible_glossy=False
        ob.visible_diffuse=False


def water(camera):
    m=studio_material("Sundown","153e53",.31,.38)
    n=Nodes(m)
    p=n.node("NewGeometry",-1200,134).outputs["Position"]
    q=n.vec("MULTIPLY",p,(1,2.8,.6),-975,94)
    waves=n.node("TexNoise",-696,123,{"Vector":q,"Scale":.139,"Detail":4.4,"Roughness":.554})
    b=n.node("Bump",-456,149,{"Height":waves.outputs["Fac"],"Strength":.174,"Distance":.82})
    sea=n.node("BsdfPrincipled",-147,254,{"Normal":b.outputs[0],"Base Color":rgb("224253"),
                                              "Roughness":.447,"Metallic":.19,"Coat Weight":.072})
    n.material(sea.outputs[0],182,187)
    g=Mesh("Straits")
    g.box(m.name,(0,0,-42),(8800,8800,1))
    g.build()
    # A chain of small invented keys breaks up the long reflection.
    island=studio_material("Mangroves","132832",.84)
    rng=Random(DESIGN["seed"]+9)
    terrain=Mesh("Keys")
    for i in range(22):
        point=V((83+i*7,-14+i*4+sin(i*.81)*14,-41.67))
        w=rng.uniform(5.9,11)
        h=rng.uniform(.4,.83)
        terrain.oval(island.name,point,(w,w*1.23,h),45,9,power=.72,
                     deform=lambda x,y,z:(x+rng.uniform(-.19,.18),y+rng.uniform(-.16,.16),z))
    terrain.build()


def fittings():
    g=Mesh("Coaming")
    # Forward glare shield, leather bumper and stitched boundary.
    g.box("Leather",(0,3.072,.977),(1.042,.42,.033),bevel=.013)
    g.box("Graphite",(0,3.072,.986),(.994,.383,.026),bevel=.009)
    for x in (-.496,.496):
        for y in (2.921,3.024,3.113,3.241):
            p=V((x,y,.996))
            g.tube("Titanium",p-Z*.002,p+Z*.005,.011,14)
            g.tube("Blacksteel",p+Z*.005,p+Z*.006,.006,10)
            g.box("Harness",p+Z*.006,(.011,.002,.001))
    for x in (-.468,-.451,.451,.468):
        g.line("Blacksteel",[(x,2.907,1),(x,3.236,1)],.0036,7)
    for x in (-.387,.387):
        for i in range(12):
            p=V((x,2.918+.026*i,1.001))
            g.box("Shadow",p,(.081,.013,.006),bevel=.002)
            g.box("Blacksteel",p+Y*.004,(.082,.008,.006),bevel=.002)
    g.box("Blacksteel",(.085,3.097,1.012),(.428,.366,.048),bevel=.016)
    g.box("Graphite",(.084,3.10,1.034),(.39,.343,.036),bevel=.013)
    for y in (2.943,3.259):
        g.box("Titanium",(.086,y,1.052),(.375,.003,.002))
    for x in (-.226,.391):
        g.box("Titanium",(x,2.866,1.006),(.148,.044,.037),bevel=.009)
        g.box("Tangerine",(x,2.868,1.025),(.115,.031,.013),bevel=.004)
        for j in (-1,0,1):
            g.box("Graphite",(x+.029*j,2.868,1.032),(.013,.031,.002),orient=rot(Z,.29))
    for side in (-1,1):
        for i in range(7):
            p=V((.572*side,2.133+.115*i,.738))
            g.box("Butter" if i%2 else "Harness",p,(.021,.004,.003))
            g.box("Copper",p+Y*.043-Z*.05,(.044,.016,.004))
        c=V((side*.344,1.95,.949))
        g.line("Leather",[c-Z*.291,c+Z*.229,c+Z*.306-X*.044*side],.032,9,steps=4)
        g.line("Blacksteel",[c-Z*.19,c+Z*.198,c+Z*.283-X*.036*side],.014,9,steps=4)
    for side in (-1,1):
        p=V((.376*side,1.863,1.091))
        g.tube("Copper",p,p+X*side*.065,.051,18)
        g.tube("Graphite",p+X*side*.063,p+X*side*.075,.03,12)
    g.build()
