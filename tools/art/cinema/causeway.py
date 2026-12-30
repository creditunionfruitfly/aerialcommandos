"""The bus pulls into a low, copper sunrise. No mapped or historical structure."""
from stage import *
from math import sinh
import company
import coach
import rails

ST=rails.ROAD
DAWN=ST["dawn"]


def dome(name,design,direction,center):
    """A finite sky, separate from the diffuse sky fill, for the long-lens shot."""
    material=node_material(name)
    n=Nodes(material)
    texture=n.node("TexCoord",-1941,238).outputs["Generated"]
    p=n.vec("SUBTRACT",texture,(.5,.5,.5),-1722,244)
    d=n.vec("NORMALIZE",p,None,-1517,229)
    h=n.vec("DOT_PRODUCT",d,Z,-1207,676)
    a=n.math("ADD",h,.25,-959,657)
    color=n.ramp(a,[(v+.25,rgb(c,m)) for v,c,m in design["sky"]],-711,618)
    # Wind-sheared high haze and broken low layers, parametrized by direction.
    width=n.vec("MULTIPLY",d,design.get("wind",(.72,.972,6.237)),-1193,138)
    wisps=n.node("TexNoise",-948,118,{"Vector":width,"Scale":3.193,
                                     "Detail":6.788,"Roughness":.622,"Distortion":.282})
    mask=n.node("MapRange",-683,169,{"Value":wisps.outputs['Fac'],"From Min":.383,
                         "From Max":.69,"To Min":.07,"To Max":1.053}).outputs[0]
    lower=n.node("MapRange",-688,-134,{"Value":h,"From Min":.007,
                         "From Max":.042,"To Min":0,"To Max":.85}).outputs[0]
    patch=n.math("MULTIPLY",mask,lower,-399,183)
    cool=n.vec("SCALE",design.get("veil",(.583,.659,.782)),patch,-194,253)
    diff=n.vec("SUBTRACT",(1,1,1),cool,-12,318)
    color=n.vec("MULTIPLY",color,diff,183,461)
    dot=n.vec("DOT_PRODUCT",d,direction,-1207,-528)
    dot=n.math("MAXIMUM",dot,0,-965,-523)
    rim=n.math("MULTIPLY",mask,.51,-205,-617)
    transmission=n.math("SUBTRACT",1,rim,-35,-637)
    for i,(falloff,c,m) in enumerate(design["haze"]):
        power=n.math("POWER",dot,falloff,-744,-433-i*201)
        haze=n.vec("SCALE",rgb(c,m)[:3],power,-486,-433-i*201)
        haze=n.vec("SCALE",haze,transmission,66,-266-i*201)
        color=n.vec("ADD",color,haze,356+213*i,255-i*167)
    disc=n.math("GREATER_THAN",dot,cos(radians(design["disc"]*.5)),-567,-1641)
    full=n.vec("SCALE",rgb("fff7d8",63)[:3],disc,-295,-1641)
    color=n.vec("ADD",color,full,1429,-328)
    radiance=n.node("Emission",1668,-291,{"Color":color})
    n.material(radiance.outputs[0],1896,-294)
    material.cycles.emission_sampling="NONE"
    g=Mesh(name)
    radius=design["dome"]
    g.oval(material.name,(0,0,0),(radius,)*3,122,64)
    ob=place(g.build(),center)
    ob.visible_shadow=False
    ob.visible_diffuse=False
    ob.visible_volume_scatter=False


def morning():
    sky("e8c5aa",.427,1393,1680)
    h,a=radians(ST["sun"]),radians(ST["bearing"])
    d=V((sin(a)*cos(h),cos(a)*cos(h),sin(h)))
    lamp("Just above the water",d*852,DAWN["daylight"],"ffaf65",radians(.691),
         (0,0,0),"SUN")
    lamp("Early light from the bay",(69,87,37),82409,"ffddbf",74,(0,86,1.193))
    dome("Dawn",DAWN,d,(0,68,0))
    for name in ("Bay stone","Pewter"):
        skin(name,.224,.463,.0073,29)


def sea():
    mat=node_material("Sunrise water")
    n=Nodes(mat)
    p=n.node("NewGeometry",-1307,302).outputs["Position"]
    q=n.vec("MULTIPLY",p,(1.071,2.794,1),-1086,247)
    gust=n.node("TexNoise",-809,271,{"Vector":q,"Scale":.128,"Detail":4.731,
                                     "Roughness":.533,"Distortion":.153})
    gust.noise_dimensions='4D'
    swell=n.node("TexNoise",-811,-113,{"Vector":q,"Scale":.039,"Detail":3.666,
                                     "Roughness":.592})
    swell.noise_dimensions='4D'
    for f,val in ((1393,0),(1680,1.577)):
        scalar(gust.inputs["W"],val,f)
        scalar(swell.inputs["W"],val*.26,f)
    crest=n.math("MULTIPLY",gust.outputs['Fac'],.83,-534,275)
    wave=n.math("MULTIPLY",swell.outputs['Fac'],.71,-534,-147)
    height=n.math("ADD",crest,wave,-348,121)
    bump=n.node("Bump",-135,221,{"Height":height,"Strength":.321,"Distance":.816})
    ocean=n.node("BsdfPrincipled",122,265,{"Normal":bump.outputs[0],
                "Base Color":rgb("385767"),"Roughness":.124,"Metallic":.383,
                "Coat Weight":.056,"Coat Roughness":.124})
    n.material(ocean.outputs[0],438,152)
    g=Mesh("Bay")
    z=ST["water"]
    g.poly(mat.name,[(-4461,-4400,z-.202),(4461,-4400,z-.202),(4461,4400,z-.202),(-4461,4400,z-.202)])
    # A broad cross-ripple catches the grazing sun. Tiny capillary waves
    # move over it in the animated shader, with the horizon kept level.
    rows=[]
    for i in range(-100,667):
        dy=2.193*sinh((i-259)*.0083)/.0083
        y=dy+97.195
        row=[]
        for j in range(-92,157):
            x=-2.311*sinh((127-j)*.0131)/.0131
            height=.039*sin(y*1.363+.328*x+.781*sin(.817*x))
            height+=.035*cos(y*.632-x*.631)+.037*sin(.813*x+1.73*y)
            row.append((x,y,z+height))
        rows.append(row)
    g.rows(mat.name,rows,closed=False)
    g.build()
    rng=Random(ST["seed"])
    g=Mesh("Islands in silhouette")
    for i in range(29):
        angle=-1.011+(i+.139)*.072
        axis=-X*cos(angle)+Y*sin(angle)
        q=axis*rng.uniform(458.123,1264.389)+Z*z+Y*83.672
        for j in range(rng.randint(2,7)):
            p=q+Y*(31*j+rng.uniform(-9.317,8.912))
            w=rng.uniform(12.7,31.1)
            g.oval("Sea grape",p-Z*.66,(1.24*w,w,rng.uniform(1.712,4.251)),19,7,power=.794)
            for k in range(11):
                r=rng.uniform(1.726,4.191)
                spot=p+V((rng.uniform(-w,w),rng.uniform(-w,w),rng.uniform(-.91,.231)))
                g.oval("Moss",spot,(r*.844,r,r),9,5)
    g.build()


def deck():
    lo,hi,x,half,span=ST["deck"]
    g=Mesh("Orchard causeway")
    g.box("Bay stone",(x,(lo+hi)/2,-.249),(half*2,hi-lo,.487))
    g.box("Tarmac",(x,(lo+hi)/2,-.019),(half*2-.078,hi-lo,.039))
    for sign in (-1,1):
        right=x+half*sign
        g.box("Road paint",(right-sign*.72,(lo+hi)/2,.001),(.091,hi-lo,.002))
        g.box("Bay stone",(right-sign*.149,(lo+hi)/2,.087),(.282,hi-lo,.187),bevel=.024)
        g.box("Bay stone",(right-sign*.203,(lo+hi)/2,-.416),(.392,hi-lo,.196),bevel=.025)
        for z,h in ((.288,.063),(.568,.082)):
            g.box("Bay rail",(right-sign*.133,(lo+hi)/2,z),(.076,hi-lo,h),bevel=.011)
        g.tube("Pewter",(right-sign*.141,lo,.713),(right-sign*.141,hi,.713),.046,8)
    g.build()
    g=Mesh("Bridge slab")
    for j in range(3):
        g.box("Road paint",(x,span*(j+.142)/3,.003),(.094,span*.57/3,.004))
    g.box("Sidewall",(x,0,.001),(2*half-.415,.077,.003))
    g.box("Pewter",(x,.048,.003),(2*half-.379,.013,.003))
    for side in (-1,1):
        right=x+half*side
        for j in range(8):
            y=j*span/8
            g.box("Pewter",(right-side*.139,y,.414),(.107,.127,.606),bevel=.009)
            g.box("Bay rail",(right-side*.134,y,.205),(.166,.172,.079),bevel=.012)
            if j%2:
                g.box("Road paint",(right-.139*side,y,.711),(.087,.174,.054),bevel=.006)
        g.box("Bay stone",(x+2.14*side,span*.5,-.641),(.421,span,.461),bevel=.034)
        q=V((x+side*2.306,0,0))
        g.tube("Bay stone",q-Z*.894,q-Z*6.744,(.341,.429),14)
        g.tube("Tarmac",q-Z*4.416,q-Z*4.776,.409,14)
    g.box("Bay stone",(x,0,-.931),(6.009,1.017,.481),bevel=.056)
    bridge=g.build()
    for i in range(1+int((hi-lo)/span)):
        ob=bridge if i==0 else company.relink(bridge.data,"Span")
        place(ob,(0,lo+i*span,0))


def gull():
    """A pair of gulls crossing just above the causeway at the outset."""
    for j in range(2):
        body=Mesh("Bay gull")
        body.oval("Gull",(0,.046,.013),(.074,.197,.072),14,8)
        body.oval("Gull",(0,.186,.051),(.048,.065,.052),10,6)
        body.tube("Enamel trim",(0,.225,.053),(0,.321,.047),(.026,.005),8)
        body.poly("Gull",[(-.051,-.076,0),(-.126,-.316,0),(.126,-.316,0),(.051,-.076,0)])
        rig=body.build()
        for s in (-1,1):
            g=Mesh("Sculling")
            rows=[]
            for x,mid,z,width in ((.016,.031,0,.079),(.114,.029,.019,.089),(.276,.079,.095,.081),
                                  (.421,.011,.097,.058),(.526,-.113,.113,.039),(.58,-.181,.099,.002)):
                p=V((s*x,mid,z))
                rows.append([p-Y*width,p+Z*.019,p+Y*width])
            g.rows(lambda i,k:"Gull" if i<4 else "Gull tips",rows,closed=False,flip=s<0)
            wing=parent(g.build(),rig)
            for f in range(1393,1475,3):
                angle=.113+.363*sin((f+j*3)*.401)+.176*sin(f*.139)
                place(wing,None,f,(0,-s*angle,0))
        for f in (1393,1441,1489):
            t=(f-1393)/RATE
            p=V((8.322-4.17*t+4.119*j,8.571+9.448*t-5.711*j,5.281+1.43*t+.416*j))
            place(rig,p,f,(.017,.138+.128*j,.416))
        for ob in (rig,*rig.children):
            vis(ob,1393,1488)


def build():
    c=collection("06 Causeway")
    morning()
    sea()
    deck()
    gull()
    coach.dawn_glass()
    class01=company.Class(1393,1680,ST["seed"])
    for i,p in enumerate(ST["buses"]):
        bus=coach.build(i,p,True)
        class01.seats(bus,i,True)
    rails.causeway()
    return c
