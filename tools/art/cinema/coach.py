"""The orchard shuttle. Original body, folding door, tread, cab and fittings."""
from stage import *
from rails import BUS,ROAD,lead
from math import atan2


def dawn_glass():
    """The three moving coaches have tinted glass on the sunlit side.

    Each box has two glass faces. Use deterministic Cycles transmission and
    a textured dawn reflection on each face. An alpha coin toss per ray made
    the rising sun sparkle through the sash at short production exposures.
    """
    design=ROAD["windows"]
    def pane(name,transmission,reflection):
        material=node_material(name)
        n=Nodes(material)
        p=n.node("TexCoord",-996,214).outputs["Object"]
        scale,detail,roughness=design["grain"]
        low,high,lo,hi=design["roughness"]
        film=n.node("TexNoise",-789,284,{"Vector":p,"Scale":scale,
                          "Detail":detail,"Roughness":roughness}).outputs["Fac"]
        variation=n.node("MapRange",-538,298,{"Value":film,"From Min":low,
                             "From Max":high,"To Min":lo,"To Max":hi}).outputs[0]
        tint=n.vec("SCALE",transmission,variation,-326,282)
        clear=n.node("BsdfTransparent",-81,343,{"Color":tint})
        light=n.vec("SCALE",rgb(design["dawn"])[:3],variation,-342,38)
        scatter=n.node("Emission",66,44,{"Color":light,"Strength":reflection})
        add=n.node("AddShader",327,210,{0:clear.outputs[0],1:scatter.outputs[0]})
        n.material(add.outputs[0],516,209)
        material.cycles.emission_sampling="NONE"
    pane("Near glazing",design["tint"],design["reflect"])
    pane("Tinted summer shade",design["shade"],design["veil"])
    material=materials.studio_material("Dawn window bead",*design["bead"])
    shader=skin(material.name,.178,design["bead"][1],.00145,71).node_tree.nodes["Principled BSDF"]
    shader.inputs["Coat Weight"].default_value=design["coat"]


def glass(moving,shade=False):
    if not moving:
        return "Glossy glass"
    return "Tinted summer shade" if shade else "Near glazing"


def emblem(g,p,u,v,size):
    axis=u.cross(v)
    g.tube("Vanilla",p-axis*.002,p+axis*.002,size,28)
    g.ring("Enamel trim",p+axis*.003,axis,size,.037*size,28,4)
    for i in range(7):
        a=i*tau/7+.03
        points=[p+axis*.005+(u*cos(a+.38)+v*sin(a+.38))*.12*size]
        for j in range(6):
            t=a+j*.154
            points.append(p+axis*.005+(u*cos(t)+v*sin(t))*.873*size)
        g.poly("Enamel trim",points)


def wheels(bus,moving):
    rad=BUS['wheel_radius']
    for side in (-1,1):
        g=Mesh("Rubber and hub")
        g.tube("Sidewall",-X*.125,X*.125,rad,28)
        for offset in (-.111,.103):
            g.ring("Sidewall",X*offset,X,rad-.021,.031,28,7)
        normal=side*X
        g.tube("Rim",normal*.117,normal*.147,.243,24)
        g.ring("Ink black",normal*.151,X,.228,.013,22,5)
        g.ring("Vanilla",normal*.151,X,.183,.019,24,5)
        g.tube("Rim",normal*.147,normal*.191,(.106,.092),16)
        for i in range(9):
            d=Y*cos(i*tau/9)+Z*sin(i*tau/9)
            g.tube("Ink black",normal*.143+d*.136,normal*.15+d*.136,.024,8)
            g.tube("Bolt",normal*.185+d*.071,normal*.207+d*.071,.012,6)
        for i in range(27):
            a=i*tau/27
            for s in (-1,1):
                d=(Y*cos(a)+Z*sin(a))*(rad+.001)
                g.box("Sidewall",d+X*.071*s,(.098,.015,.051),bevel=.004,
                      orient=rot(X,a)@rot(Y,s*.33))
        ob=g.build()
        for i,station in enumerate(BUS['axles']):
            tire=ob
            if i:
                tire=bpy.data.objects.new(ob.name,ob.data)
                bpy.context.collection.objects.link(tire)
            parent(tire,bus,(side*1.035,station,rad+.003))
            if moving:
                for f in (1393,1680):
                    key(tire,"rotation_euler",(-lead(f).y/rad,0,0),f)
                linear(tire)


def windows(g,sign,paint,moving):
    pane=glass(moving,sign<0)
    bead="Dawn window bead" if moving else "Vanilla"
    p=sign*X*1.153
    normal=sign*X
    for y in BUS['windows']:
        a=p+Y*y
        g.box("Sidewall",a+1.462*Z,(.045,.923,.058),bevel=.009)
        for h in (1.504,2.255,2.601):
            g.box("Rim",a+Z*h,(.026,.924,.032),bevel=.004)
        g.box(pane,a+Z*1.885,(.007,.873,.71),bevel=.002)
        g.box(pane,a+Z*2.434,(.007,.873,.301))
        g.box(bead,a+.472*Y+2.02*Z,(.059,.074,1.229),bevel=.013)
        g.box("Sidewall",a+.424*Y+2.043*Z,(.048,.018,1.092))
        g.box("Rim",a+.407*Y+2.041*Z,(.033,.015,1.103))
        g.box(bead,a-.475*Y+2.018*Z,(.054,.064,1.17),bevel=.009)
        for height in (.877,.985,1.274):
            for k in range(4):
                pt=a+Y*(k*.221-.336)+Z*height
                g.tube("Rim",pt+normal*.022,pt+normal*.033,.0062,5)
        g.box(paint,a+.405*Y+normal*.021+1.197*Z,(.022,.049,.017),bevel=.006)
    for y in (-3.982,1.999,3.847):
        g.box(paint,p+Y*y+Z*2.027,(.094,.232,1.296),bevel=.011)
    lo=-4.006
    for hi in (BUS['axles'][0]-.461,BUS['axles'][1]-.461,2.162 if sign>0 else 3.998):
        if hi-lo>.025:
            g.box("Enamel trim",p+Y*((lo+hi)/2)+Z*.509+normal*.032,
                  (.026,hi-lo,.064),bevel=.007)
        lo=hi+.922
    for h,w in ((1.031,.027),(1.289,.07),(1.393,.019)):
        g.box("Rim",p-Y*1.007+Z*h+normal*.032,(.026,6.038,w),bevel=.007)
    g.box("Vanilla",p+Z*2.686,(.061,7.981,.201),bevel=.022)
    g.box("Rim",p+Z*2.779+normal*.063,(.053,8.102,.056),bevel=.014)
    for y in (-3.715,-.881,2.748):
        g.box("Beacon",p+normal*.058+Y*y+Z*2.686,(.043,.119,.046),bevel=.013)
    for y in BUS["axles"]:
        path=[p+normal*.063+Y*(y+.47*cos(i*pi/18))+Z*(.422+.493*sin(i*pi/18)) for i in range(19)]
        g.line("Rim",path,.032,6)
        g.box("Sidewall",p-normal*.129+Y*(y-.518)+Z*.342,(.274,.028,.382),bevel=.009)
    emblem(g,p+normal*.048-Y*1.146+Z*.887,Y*sign,Z,.159)


def body(bus,paint,moving):
    g=Mesh("Orchard shuttle")
    g.box("Aisle",(0,0,.501),(2.071,7.993,.174),bevel=.029)
    g.box("Sidewall",(0,0,.415),(1.126,8.019,.211),bevel=.073)
    g.box("Vinyl",(0,-.38,.61),(1.974,7.093,.056),bevel=.015)
    g.box("Aisle",(0,-.342,.645),(.68,7.041,.058),bevel=.012)
    # Rounded rain gutters and a pressed-steel roof with shallow ribs.
    g.oval("Vanilla",(0,0,2.756),(1.196,4.038,.198),44,12,power=.369)
    g.box(paint,(0,0,2.682),(2.276,8.121,.193),bevel=.078)
    for i in range(-5,6):
        x=i*.172
        g.line("Vanilla",[(x,-3.778,2.869),(x,-3.473,2.923),(x,-2.981,2.949),
                           (x,3.153,2.949),(x,3.671,2.889)],.008,5)
    for y in (-2.18,.595):
        g.box("Rim",(0,y,2.962),(.68,.58,.067),bevel=.018)
        for i in range(6):
            g.box("Day steel",(0,y-.201+i*.081,2.999),(.508,.051,.02),bevel=.006)
    for s in (-1,1):
        windows(g,s,paint,moving)
        end=2.162 if s>0 else 3.998
        length=end+4.003
        g.box(paint,(s*1.118,end-.5*length,1.173),(.119,length,.514),bevel=.042)
        g.box("Vanilla",(s*1.173,end-.5*length,1.37),(.022,length,.141),bevel=.008)
        # Leave the wheel arches open down to the return lip.
        lo=-4.006
        for hi in (BUS['axles'][0]-.456,BUS['axles'][1]-.456,end):
            if hi>lo:
                g.box(paint,(s*1.095,.5*(lo+hi),.727),(.144,hi-lo,.507),bevel=.021)
            lo=hi+.913
        g.box(paint,(s*1.124,3.751,.936),(.116,.582,.958),bevel=.041)
        for i in range(7):
            g.box("Day steel",(s*1.176,-3.469+.054*i,.745),(.021,.026,.246),bevel=.007)
        if s<0:
            g.box(glass(moving,True),(-1.141,2.871,2.009),(.013,1.558,1.139))
            g.box("Rim",(-1.132,3.095,2.017),(.066,.061,1.127),bevel=.012)
    g.box(paint,(0,-4.026,1.007),(2.244,.121,.954),bevel=.052)
    g.box("Vanilla",(0,-4.036,2.039),(2.227,.091,1.237),bevel=.044)
    g.box("Sidewall",(0,-4.083,2.087),(1.871,.062,.891),bevel=.025)
    g.box(glass(moving,True),(0,-4.117,2.086),(1.823,.032,.847),bevel=.013)
    g.box(paint,(0,4.017,.974),(2.223,.185,.911),bevel=.072)
    g.box("Vanilla",(0,4.038,1.39),(2.164,.189,.173),bevel=.038)
    g.box("Ink black",(0,4.111,.916),(1.033,.052,.539),bevel=.022)
    for i in range(9):
        g.box("Rim",(0,4.149,.719+i*.051),(.971,.052,.018),bevel=.004)
    emblem(g,V((0,4.184,1.164)),-X,Z,.139)
    for sign in (-1,1):
        x=.531*sign
        g.box(glass(moving),(x,3.959,2.046),(1.011,.023,1.171),orient=rot(X,.105))
        g.box("Sidewall",(x,4.024,1.466),(1.033,.091,.058),bevel=.022)
        g.box("Vanilla",(1.078*sign,3.934,2.067),(.159,.164,1.203),bevel=.05,orient=rot(X,.09))
        # Quad reflectors around replaceable lamp elements.
        for x,r in ((.872,.14),(.612,.088)):
            focus=V((x*sign,4.13,.967))
            g.tube("Sidewall",focus-Y*.077,focus+Y*.032,r+.026,18)
            g.ring("Rim",focus+Y*.042,Y,r+.011,.021,22,6)
            g.oval("Coach lamp",focus+Y*.041,(r,.048,r),16,8)
            for a in (-.55,-.21,.14,.49):
                g.box("Vanilla",focus+X*a*r+Y*.086,(.003,.004,1.323*r))
        g.box("Beacon",(sign*.851,4.116,1.251),(.277,.075,.067),bevel=.022)
        g.box("Tail light",(sign*.834,-4.101,.971),(.182,.086,.362),bevel=.029)
        for side in (-1,1):
            g.box("Beacon",(sign*.88,side*4.032,2.722),(.107,.064,.071),bevel=.022)
        g.box("Rim",(0,sign*4.133,.544),(2.393,.209,.177),bevel=.061)
        g.box("Ink black",(0,sign*4.228,.534),(2.286,.036,.064),bevel=.012)
        mirror=V((sign*1.486,3.973,1.962))
        g.line("Sidewall",[(sign*1.04,3.862,2.563),(sign*1.389,3.986,2.508),
                            (sign*1.486,4.012,2.198),mirror],.023,7)
        g.box(paint,mirror,(.242,.096,.388),bevel=.047,orient=rot(Z,sign*.322))
        g.box("Rim",mirror-Y*.044,(.201,.027,.349),bevel=.012,orient=rot(Z,sign*.322))
    g.box("Rim",(0,3.952,2.033),(.066,.081,1.19),bevel=.02,orient=rot(X,.105))
    g.box("Ink black",(0,3.794,1.42),(2.047,.302,.13),bevel=.026)
    g.box("Day steel",(-.638,3.613,1.377),(.782,.319,.198),bevel=.069)
    g.tube("Sidewall",(-.647,3.592,1.348),(-.647,3.298,1.474),.041)
    g.ring("Sidewall",(-.647,3.29,1.482),V((0,.637,-.791)),.206,.02,19,7)
    for y in (-2.575,-.695,1.176,3.04):
        g.box("Rim",(0,y,2.574),(.462,.236,.036),bevel=.014)
        g.box("Paper",(0,y,2.558),(.392,.204,.04),bevel=.008)
    for s in (-1,1):
        for i,y in enumerate(BUS["windows"]):
            c=V((s*.673,y-.11,.693))
            g.box("Sidewall",c+Z*.146,(.419,.422,.302),bevel=.03)
            g.box("Vinyl",c+Z*.313,(.709,.504,.137),bevel=.059)
            g.box("Vinyl",c+Z*.622-Y*.211,(.723,.157,.712),bevel=.065,orient=rot(X,.153))
            g.box("Sun towel",c+Z*.911-Y*.239,(.489,.144,.149),bevel=.047)
            g.line("Rim",[c+V((.231*k,-.239,z)) for k,z in
                          ((-1,.961),(-.9,1.046),(.9,1.046),(1,.961))],.014,7)
    # A high-backed driving seat without anything crossing the stairwell.
    g.box("Sidewall",(-.614,2.696,.776),(.456,.45,.346),bevel=.034)
    g.box("Vinyl",(-.614,2.719,.946),(.678,.487,.162),bevel=.066)
    g.box("Vinyl",(-.614,2.48,1.358),(.701,.176,.841),bevel=.074,orient=rot(X,.107))
    g.box("Sun towel",(-.614,2.464,1.788),(.438,.161,.273),bevel=.063)
    for i in range(3):
        g.box("Aisle",(.962+.124*i,2.808,.568-.156*i),(.344,1.101,.154),bevel=.019)
        g.box("Enamel trim",(1.134+.125*i,2.808,.617-.156*i),(.034,1.078,.031),bevel=.009)
    for y in (2.213,3.404):
        g.line("Rim",[(1.134,y,.345),(.957,y,.756),(.909,y,1.184),(.949,y,1.607),
                      (1.091,y,1.724),(1.101,y,2.585)],.023,7)
    parent(g.build(),bus)
    parent(orange("Dashboard citrus",BUS["dashboard"],.073,True),bus)


def entrance(bus,moving,paint):
    g=Mesh("Concertina door")
    for i in range(4):
        theta=((i%2)*2-1)*(.059 if moving else 1.406)
        width=.32 if moving else .066
        centre=V((1.144 if moving else .992,2.173+(i+.5)*width,1.518))
        q=rot(Z,theta)
        g.box(glass(moving),centre+Z*.38,(.023,.315,1.139),orient=q)
        g.box(paint,centre-Z*.618,(.055,.308,.851),bevel=.016,orient=q)
        for sign in (-1,1):
            g.box("Sidewall",centre+q@(Y*.153*sign),(.054,.038,2.127),bevel=.013,orient=q)
        for h in (1.017,-.107,-.981):
            g.box("Rim",centre+Z*h,(.051,.315,.064),bevel=.014,orient=q)
    parent(g.build(),bus)


def wipers(bus,moving):
    for i,x in enumerate((.769,-.669)):
        g=Mesh("Wiper arm")
        g.tube("Ink black",(0,0,0),(0,-.063,.661),.012,7)
        g.box("Sidewall",(0,-.067,.689),(.021,.03,.569),bevel=.009,orient=rot(X,.104))
        ob=parent(g.build(),bus,(x,4.084,1.477))
        for k in range(18):
            a=(-1 if i==0 else 1)*(.402+.893*(k%2 if not moving else 1))
            key(ob,"rotation_euler",(0,a,0),1009+23*k+i*2)


def build(index,pos,moving=False):
    bus=empty("Citrus shuttle "+str(index+1),pos)
    paint=BUS["paints"][index][0]
    body(bus,paint,moving)
    wheels(bus,moving)
    entrance(bus,moving,paint)
    wipers(bus,moving)
    if moving:
        for f in (1393,1680):
            place(bus,V(pos)+lead(f),f)
        linear(bus)
    else:
        for x in (-.872,.872):
            p=V((x,4.252,.972))
            ob=lamp("Dipped light",p,294,"ffdca6",.122,p+Y*4.45-Z*.604,'SPOT')
            ob.data.spot_size=.747
            ob.data.spot_blend=.514
            parent(ob,bus)
        fill=lamp("Step light",(1.157,2.823,2.521),39,"ffe0a8",.245,(1.856,2.731,.372))
        parent(fill,bus)
    if moving:
        ob=lamp("Reflected sun on the dashboard",(.416,3.711,2.151),11.78,"ffbf78",.318,
                (.622,3.753,1.538))
        parent(ob,bus)
    for y in (-2.051,.797,3.116):
        ob=lamp("Cabin",(0,y,2.497),19.9 if moving else 29.6,
                "ffd39f",.69,(0,y,1.172))
        parent(ob,bus)
    return bus
