"""Three Tangents in morning sun, lit exhaust and a held closing composition."""
from stage import *
import aerodrome
import causeway
import rails

ST=rails.APRON
DAY=ST["skylight"]
START=FILM["markers"]["F08_Hangar"][0]
TITLE=FILM["markers"]["F08_Title"][0]
LIGHT=frame(CUES["ignition"])


def sky_light():
    sky("b4d8fe",.763,START,FILM["end"])
    angle,azimuth=radians(DAY["sun"]),radians(DAY["bearing"])
    direction=V((sin(azimuth)*cos(angle),cos(azimuth)*cos(angle),sin(angle)))
    causeway.dome("Hangar sky",DAY,direction,(0,4,0))
    lamp("South field",direction*317,DAY["daylight"],"ffe3b8",radians(DAY["disc"]),(0,0,0),"SUN")
    lamp("Deck bounce",(4.146,1.783,5.573),1740,"ffdaaa",8.242,(0,12.533,1.343))
    lamp("Airfield blue",(11.283,6.731,13.871),2924,"b8dcff",11.168,(1.23,16.682,1.321))
    for x in (-8.771,8.771):
        lamp("Apron return",(x,-8.697,6.292),779,"85bade",6.226,(x*.23,0,2.114))
    lamp("Hangar work light",(3.594,-11.391,2.177),476,"ffb86b",4.189,(0,0,2.984))


def weather():
    mat=node_material("Loofah cumulus")
    n=Nodes(mat)
    coordinate=n.node("TexCoord",-1412,286).outputs["Generated"]
    p=n.vec("SUBTRACT",coordinate,(.5,.5,.5),-1178,258)
    r=n.vec("LENGTH",p,None,-903,278)
    world=n.node("NewGeometry",-1273,-112).outputs["Position"]
    large=n.node("TexNoise",-1049,-102,{"Vector":world,"Scale":.074,
                                     "Detail":5.831,"Roughness":.611,"Distortion":.31})
    detail=n.node("TexNoise",-1026,-461,{"Vector":world,"Scale":.157,
                                     "Detail":4.691,"Roughness":.614})
    mass=n.math("MULTIPLY",large.outputs["Fac"],.826,-746,-99)
    bank=n.math("MULTIPLY",detail.outputs["Fac"],.514,-751,-315)
    edge=n.math("ADD",mass,bank,-469,-127)
    vapor=n.math("SUBTRACT",edge,r,-258,108)
    density=n.node("MapRange",-45,81,{"Value":vapor,"From Min":.341,"From Max":.771,
                                         "To Min":0,"To Max":.12}).outputs[0]
    rim=n.math("MULTIPLY",density,.627,5,-115)
    scattering=n.node("VolumePrincipled",174,159,{"Color":rgb("f4f9ff"),"Emission Color":rgb("93b7ed"),
                                                "Emission Strength":rim,"Density":density,"Anisotropy":.47})
    n.material(scattering.outputs[0],393,188,volume=True)
    for i,(x,z,distance,w,d,h) in enumerate(ST["clouds"]):
        g=Mesh(f"Over the Keys {i}")
        g.oval(mat.name,(0,0,0),(w,d,h),18,11)
        cloud=place(g.build(),(x*distance,distance,z*distance),angle=(0,0,.216*sin(i)))
        cloud.visible_glossy=False
        cloud.visible_shadow=False
        cloud.visible_diffuse=False
    # A very light, warm scatter picks up the gap under the doors.
    mat=node_material("In the rafters")
    n=Nodes(mat)
    air=n.node("VolumeScatter",-21,139,{"Color":rgb("fedda6"),"Density":.0123,"Anisotropy":.352})
    n.material(air.outputs[0],219,143,True)
    g=Mesh("Air in the shed")
    g.box(mat.name,(0,-7.671,4.841),(33.561,15.456,9.61))
    haze=g.build()
    haze.visible_glossy=False
    haze.visible_diffuse=False
    haze.visible_shadow=False
    vis(haze,START,2034)


def jet_light():
    # Rise over a dozen frames, settle, then hold. No repetitive bright pulses.
    return ((START,0),(LIGHT-7,0),(LIGHT-2,.082),(LIGHT+2,.614),
            (LIGHT+8,1),(LIGHT+24,.932),(TITLE-1,.861),(FILM["end"],.861))


def turbine(airframe):
    slot=next(i for i,m in enumerate(airframe.data.materials) if m.name.split(".")[0]=="Incandescent")
    mat=airframe.data.materials[slot].copy()
    mat.name="Nozzle annulus"
    airframe.data.materials[slot]=mat
    shader=mat.node_tree.nodes["Principled BSDF"]
    shader.inputs["Emission Color"].default_value=rgb("ff9c51")
    for f,w in jet_light():
        scalar(shader.inputs["Emission Strength"],.109+5.786*w,f)


def plasma():
    mat=node_material("Blue thrust")
    n=Nodes(mat)
    p=n.node("TexCoord",-1436,323).outputs["Generated"]
    a=n.node("SeparateXYZ",-1216,296,{0:p})
    axial=a.outputs["Y"]
    relative=n.vec("SUBTRACT",p,(.5,0,.5),-1231,-144)
    half=n.vec("MULTIPLY",relative,(2,0,2),-1002,-159)
    radius=n.vec("LENGTH",half,None,-801,-185)
    border=n.math("MULTIPLY",axial,.762,-964,563)
    edge=n.math("ADD",border,.188,-753,461)
    heat=n.math("SUBTRACT",edge,radius,-531,218)
    core=n.node("MapRange",-263,213,{"Value":heat,"From Min":.034,"From Max":.614,
                                      "To Min":0,"To Max":1}).outputs[0]
    flame=n.node("TexNoise",-817,-427,{"Vector":p,"Scale":6.237,"Detail":3.829,
                                         "Roughness":.555,"Distortion":.407})
    flame.noise_dimensions="4D"
    # Hold the camera and the engine light, but keep the air moving past
    # the expansion diamonds at a gentler rate under the title.
    for f,w in ST["thrust_noise"]:
        scalar(flame.inputs["W"],w,f)
    field=n.math("MULTIPLY",flame.outputs["Fac"],.817,-554,-356)
    pulse=n.math("ADD",field,.632,-351,-233)
    # Successive expansion diamonds are stationary in engine space.
    phase=n.math("MULTIPLY",axial,23.191,-962,931)
    cells=n.math("ABSOLUTE",n.math("SINE",phase,0,-708,911),0,-491,928)
    band=n.math("SUBTRACT",cells,radius,-316,914)
    shock=n.math("MAXIMUM",band,.016,-135,861)
    fringe=n.math("MULTIPLY",shock,.958,34,841)
    boost=n.math("ADD",fringe,.294,232,811)
    heat=n.math("MULTIPLY",core,pulse,-74,58)
    heat=n.math("MULTIPLY",heat,boost,49,241)
    scale=n.node("Value",-458,471)
    for f,w in jet_light():
        scalar(scale.outputs[0],4.847*w,f)
    luminous=n.math("MULTIPLY",heat,scale.outputs[0],158,224)
    color=n.ramp(heat,[(.073,rgb("254fff")),(.386,rgb("417dff")),
                      (.759,rgb("a5d7ff")),(.986,rgb("ffddad"))],168,-121)
    shader=n.node("VolumePrincipled",455,212,{"Density":.032,"Emission Color":color,
                                       "Emission Strength":luminous})
    n.material(shader.outputs[0],683,114,True)
    return mat.name


def gust(rig,mat,number):
    y,r,length=ST["burn"]
    g=Mesh("Exhaust cone")
    g.tube(mat,-Y*length,Y*.04,(r*.231,r*.956),29)
    cone=parent(g.build(),rig,(0,y,0))
    cone.visible_shadow=False
    cone.visible_diffuse=False
    lens=lamp("Ignition return",(0,y-.528,0),0,"ffbf74",.57,None,"POINT")
    parent(lens,rig)
    delay=number*3
    for f,w in jet_light():
        if f<TITLE:
            f=min(TITLE-1,f+delay)
        place(cone,None,f,scale=(.783+.217*w,.023+.961*w,.783+.217*w))
        key(lens.data,"energy",342*w,f)
        bone(rig,"nozzle",f,scale=.943+.057*w)
    vis(cone,LIGHT-6+delay,FILM["end"])


def copy_actor(source,name):
    rig=source.copy()
    rig.name=name
    rig.animation_data_clear()
    bpy.context.collection.objects.link(rig)
    for child in list(source.children):
        ob=child.copy()
        ob.parent=rig
        for mod in ob.modifiers:
            if mod.type=="ARMATURE":
                mod.object=rig
        bpy.context.collection.objects.link(ob)
    return rig


def jets():
    hero,c=append("art/jets/tangent.blend","Tangent")
    airframe=next(o for o in c.objects if o.name.startswith("Tangent.Airframe"))
    turbine(airframe)
    wing=[hero,copy_actor(hero,"Tangent.Starboard"),copy_actor(hero,"Tangent.Port")]
    mat=plasma()
    for i,((x,y,z,yaw),rig) in enumerate(zip(ST["jets"],wing)):
        place(rig,(x,y,z),angle=(0,0,radians(yaw)))
        for f,w in ((START,0),(1951,.056),(2003,.151),(2045,.084),(TITLE-1,0)):
            bone(rig,"head",f,(-.064+.124*w,w*(-1 if i==2 else 1),.023))
            bone(rig,"elevon_R",f,(.627*w,0,0))
            bone(rig,"elevon_L",f,(-.542*w,0,0))
        gust(rig,mat,i)


def build():
    c=collection("08 Hangar")
    sky_light()
    aerodrome.set_design()
    weather()
    jets()
    rails.hangar()
    return c
