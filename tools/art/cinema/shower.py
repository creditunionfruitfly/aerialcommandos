"""Fine slanting rain, spray and dipped headlights across the orchard road."""
from stage import *
from rails import GROVE as ST

RAIN=ST["rain"]


def drops():
    rng=Random(ST["seed"]+14)
    v=V(RAIN["velocity"])
    slope=v/v.z
    h=RAIN["height"]
    period=-h/v.z*RATE
    # One unit cell translates along gravity and wind. A second one then
    # follows it; jumps of the pair happen beyond the lens and under grade.
    for i in range(4):
        g=Mesh("Drizzle")
        total=RAIN["near"] if i==3 else RAIN["drops"]//3
        for j in range(total):
            if i==0:
                p=V((rng.uniform(2.74,9.356),rng.uniform(-12.83,12.325),0))
            elif i==1:
                p=V((rng.uniform(-7.075,2.78),rng.uniform(4.19,14.538),0))
            elif i==2:
                p=V((rng.uniform(-7.327,2.634),rng.uniform(-13.103,-4.171),0))
            else:
                p=V((rng.uniform(1.89,3.974),rng.uniform(-2.981,6.243),0))
            p+=slope*rng.uniform(0,h)
            r=RAIN["radius"]*rng.uniform(.642,1.474)*(.513 if i==3 else 1)
            delta=v*RAIN["shutter"]*rng.uniform(.591,1.298)
            mid=p+delta*.5
            g.line("Rain streak",[p,mid,p+delta],[r*.044,r,r*.231],4,caps=False)
        first=g.build()
        for k in range(2):
            ob=first
            if k:
                ob=bpy.data.objects.new("Drizzle",first.data)
                bpy.context.collection.objects.link(ob)
            t=1009-period*.5*k-.121*i
            while t<1393+period:
                origin=h*slope*(1-k)
                place(ob,origin,t)
                place(ob,origin-h*slope,t+period-.001)
                t+=period
            linear(ob)
            ob.visible_diffuse=False
            ob.visible_glossy=False
            ob.visible_shadow=False
            if i<3:
                vis(ob,1009,1200)


def puddles():
    rng=Random(ST["seed"]+133)
    g=Mesh("Standing water")
    for i in range(RAIN["puddles"]):
        c=V((rng.uniform(-5.941,4.22),rng.uniform(-15.033,15.941),-.0061))
        a=rng.uniform(.087,.833)
        b=rng.uniform(.091,.588)
        major=rng.random()*6
        minor=rng.random()*5
        rim=[]
        rows=[]
        for m in (0.013,.283,.56,.814,.916,1):
            row=[]
            for j in range(29):
                t=tau*j/29
                r=m*(1+.296*sin(4*t+minor)+.101*sin(9*t+major))
                z=.0021-.009*m**23+.00029*sin(9*t+11*m)*m
                row.append(c+V((a*r*cos(t),b*r*sin(t),z)))
            rows.append(row)
        g.rows("Puddle",rows,caps=("Puddle",None),flip=True)
    g.build()
    # Sparse, growing ring fronts and air-borne beads just above the ground.
    for n in range(9):
        g=Mesh("Raindrop rings")
        for i in range(RAIN["splashes"]//9):
            c=V((rng.uniform(-4.74,4.858),rng.uniform(-6.388,8.441),0))
            if abs(c.x)<1.101 and abs(c.y)<4.063:
                continue
            r=rng.uniform(.021,.07)
            if i%2:
                g.ring("Rain bead",c,Z,r,rng.uniform(.001,.003),11,4)
            for j in range(4):
                a=rng.uniform(0,tau)
                q=c+V((cos(a),sin(a),0))*rng.uniform(.002,.026)
                g.tube("Rain streak",q-Z*.047,q+Z*rng.uniform(.009,.049),(.003,.0011),4)
        ob=g.build()
        ob.visible_diffuse=False
        ob.visible_shadow=False
        for f in range(994+n,1214,11+n%3):
            for t,z in ((0,-.093),(3,-.019),(4,.006),(6,-.092)):
                place(ob,(0,0,z),f+t)
        vis(ob,1009,1200)


def dew():
    rng=Random(ST["seed"]+126)
    g=Mesh("Window droplets")
    from rails import BUS
    for y in BUS["windows"]:
        for i in range(116):
            z=rng.uniform(1.541,2.575)
            if 2.214<z<2.321:
                continue
            p=V((1.1621,y+rng.uniform(-.376,.395),z))
            r=rng.uniform(.0017,.0063)
            length=rng.uniform(1,1.839)
            g.oval("Rain bead",p,(r*.817,r,r*length),7,4)
            if length>1.645:
                g.line("Rain bead",[p,p+Z*.017,p+Z*rng.uniform(.021,.063)+Y*.003],
                        [.002,.0017,.0009],4,caps=False)
    ob=g.build()
    ob.visible_shadow=False
    ob.visible_diffuse=False


def beams():
    mat=node_material("Lit rain")
    nodes=Nodes(mat)
    coord=nodes.node("TexCoord",-973,263).outputs["Generated"]
    axes=nodes.node("SeparateXYZ",-746,263,{0:coord})
    fall=nodes.node("MapRange",-431,132,{"Value":axes.outputs[1],"From Max":1,
                                       "To Min":.147,"To Max":.007}).outputs[0]
    volume=nodes.node("VolumeScatter",-109,141,{"Density":fall,"Anisotropy":.497,
                                           "Color":rgb("f5ece3")})
    nodes.material(volume.outputs[0],144,77,True)
    for c in ST["buses"]:
        for x in (-.872,.872):
            g=Mesh("Headlight mist")
            p=V(c)+V((x,4.393,.977))
            g.tube(mat.name,p,p+Y*4.981-Z*.748,(.061,1.183),13)
            ob=g.build()
            ob.visible_diffuse=False
            ob.visible_glossy=False
            ob.visible_shadow=False
            vis(ob,1009,1200)


def build():
    for name,alpha in (("Rain bead",.819),("Rain streak",.476)):
        shader=bpy.data.materials[name].node_tree.nodes["Principled BSDF"]
        shader.inputs["Coat Weight"].default_value=.92
        shader.inputs["Alpha"].default_value=alpha
        shader.inputs["Transmission Weight"].default_value=.211
    skin("Wet bole",.321,.514,.018,41)
    skin("Puddle",.326,.073,.0017,42)
    drops()
    puddles()
    dew()
    beams()
