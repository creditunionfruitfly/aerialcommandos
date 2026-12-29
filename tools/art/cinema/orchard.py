"""The final pick of the season. Branches are instanced, fruit and leaves grow on the tips."""
from stage import *
from rails import GROVE as ST


def leaf(g,rng,p,v,length,hero=False):
    d=v.normalized()
    u=Z.cross(d).normalized()
    up=d.cross(u)
    a=rng.uniform(-1.22,1.27)
    normal=up*cos(a)-u*sin(a)
    w=u*cos(a)+up*sin(a)
    rows=[]
    n=10 if hero else 5
    bend=rng.uniform(.095,.249)
    start=p
    for j in range(n+1):
        t=j/n
        mid=p+v*t+Z*length*(bend*sin(pi*t)-.286*t*t)+w*.047*length*sin(2*pi*t)
        width=(.227*sin(pi*t)**.8+.002)*length
        rows.append([mid-w*width,mid-normal*.232*width,mid+w*width])
    g.rows(rng.choice(("Wet foliage","Lime foliage","Citron foliage")),rows,closed=False,flip=True)
    if hero:
        g.line("Lime foliage",[r[1]+normal*.002 for r in rows],.00122,4)
        for j in range(2,n-2,2):
            for k in (0,2):
                g.tube("Reed",rows[j][1],rows[j+2][k],(.0006,.0002),4)
        for m in range(rng.randint(0,3)):
            j=rng.randint(2,n-2)
            p=rows[j][1].lerp(rows[j][rng.choice((0,2))],rng.uniform(.14,.85))+normal*.002
            r=rng.uniform(.0024,.0057)
            g.oval("Rain bead",p,(r,r,1.04*r),7,4)


def shoot(g,rng,p,v,hero):
    q=p+v
    t=p.lerp(q,.47)+Z*.083
    g.line("Wet bole",[p,t,q],[.023,.015,.004],6,steps=2)
    fruit=rng.random()<(1 if hero else .428)
    for j in range(11):
        a=j*2.42+rng.uniform(-.231,.273)
        d=V((cos(a),sin(a),rng.uniform(-.48,1.19))).normalized()
        axis=d*rng.uniform(.193,.317)
        root=t.lerp(q,(j+1)/12)
        leaf(g,rng,root,axis,axis.length,hero)
    if fruit:
        r=rng.uniform(.068,.098)
        pit=q-Z*(r+.016)
        g.oval("Fruit",pit,(r,r,.996*r),24 if hero else 8,12 if hero else 5)
        g.tube("Fruit stem",q,pit,.006,6)
        if hero:
            for i in range(5):
                a=i*tau/5
                g.tube("Leaf green",q-Z*.014,pit+Z*r*.976+V((.021*cos(a),.021*sin(a),0)),
                       (.005,.002),5)


def tree(rng):
    g=Mesh("Citrus")
    trunk=V((rng.uniform(-.18,.18),.047,1.271))
    g.line("Wet bole",[(0,0,-.31),(.021,.013,.346),(.076,.127,.809),trunk],
           [.148,.122,.107,.089],9,steps=3)
    for i in range(8):
        a=i*2.4+rng.uniform(-.187,.14)
        h=rng.uniform(1.071,1.298)+.644*i/7
        d=V((cos(a),sin(a),0))
        extent=rng.uniform(.657,1.179)*(1.071-.516*i/7)
        q=trunk+d*extent*.67+Z*h*.47
        t=trunk+d*extent+Z*h
        g.line("Wet bole",[trunk-Z*.23,q,t],[.083,.059,.031],7)
        for j in range(6):
            alpha=rng.uniform(-1.12,1.27)+a
            step=V((cos(alpha),sin(alpha),rng.uniform(-.378,1.12)))*rng.uniform(.251,.641)
            root=t.lerp(q,rng.uniform(.03,1.04))
            tip=root+step
            g.tube("Wet bole",root,tip,(.024,.011),5)
            for k in range(3):
                a2=alpha+rng.uniform(-1.131,1.161)
                axis=V((cos(a2),sin(a2),rng.uniform(-.623,.848)))*rng.uniform(.18,.449)
                shoot(g,rng,tip-Z*.091*k,axis,False)
    return g.build()


def grove():
    rng=Random(ST["seed"]+19)
    lib=[]
    for x,y,n,step in ST["rows"]:
        for j in range(n):
            ob=None
            if len(lib)<3:
                ob=tree(rng)
                lib.append(ob.data)
            else:
                ob=bpy.data.objects.new("Citrus",rng.choice(lib))
                bpy.context.collection.objects.link(ob)
            p=V((x+rng.uniform(-.431,.484),y+j*step+rng.uniform(-.303,.31),0))
            a=rng.uniform(-pi,pi)
            place(ob,p,angle=(0,0,a),scale=rng.uniform(.84,1.212))
            for f in range(1009,1201+62,41):
                place(ob,None,f,(.011*cos(a+f*.068),.016*sin(a+f*.053),a))
    # Two almost-black rows of fruit trees receding beyond the coaches.
    g=Mesh("Last row")
    for row in range(3):
        for j in range(23):
            p=V((-42+j*3.57,-23.783-row*5.47,0))
            g.tube("Cypress",p,p+Z*3.066,(.207,.116),5)
            for i in range(5):
                q=p+V((rng.uniform(-1.67,1.81),rng.uniform(-1,1),rng.uniform(2.41,4.251)))
                g.oval(rng.choice(("Sea grape","Wet foliage")),q,(1.971,1.537,1.842),10,6)
    g.build()
    # Overhanging, backlit branches very close to the opening crane lens.
    for i,(p,side) in enumerate([((8.795,7.887,7.344),1),((6.682,9.862,7.457),-1),
                                ((7.581,6.541,4.334),1),((6.451,8.201,5.537),-1)]):
        g=Mesh("By the lens")
        root=V((.561*side,-.563*side,.275))
        end=V((-.184*side,.226*side,-.119))
        g.line("Wet bole",[root*4.573+Z*.191,root,end],[.076,.041,.019],7,steps=2)
        for j in range(5):
            pt=root.lerp(end,j/4)
            angle=rng.uniform(-.143,2.4)
            shoot(g,rng,pt,V((.216*cos(angle),.317*sin(angle),-.237)),True)
        ob=g.build()
        for f in range(1009,1201+43,31):
            place(ob,p,f,(.096*cos(f*.093),.111*sin(f*.077+i),.072*cos(f*.066+2*i)))
        vis(ob,1009,1200)
    lamp("Leaf silver",(8.173,5.271,8.511),756,"a2d3ff",2.137,(7.852,8.211,6.254))
    lamp("Leaf gold",(6.274,10.981,7.238),553,"ffc28b",2.087,(7.853,8.211,6.854))


def shelter():
    g=Mesh("Orchard shelter")
    p=V(ST["shelter"])
    for side in (-1,1):
        for sign in (-1,1):
            q=p+Y*(2.037*side)+X*.841*sign
            g.box("Cedar",q+Z*1.444,(.126,.119,3.037),bevel=.018)
            g.tube("Rim",q,q+Z*.217,.096,9)
            g.tube("Cedar",q+Z*2.156,q+Z*2.743-Y*.623*side,.056,7)
        g.box("Cypress",p+Y*(2.038*side)+Z*2.785,(1.972,.131,.109),bevel=.022)
        g.box("Cypress",p+X*(.843*side)+Z*2.771,(.119,4.941,.11),bevel=.023)
        q=rot(Y,.306*side)
        for i in range(34):
            r=p+X*(.595*side)+Z*3.041+Y*(i*.139-2.319)
            g.box("Eave",r,(1.261,.139,.024),bevel=.003,orient=q)
            g.tube("Eave",r-q@(X*.638),r+q@(X*.638),.033,6)
        g.box("Cedar",p+Y*(1.723*side)+Z*.301,(.383,.122,.542),bevel=.017)
    for i in range(4):
        g.box("Cedar",p+X*(.317-.154*i)+Z*.55,(.144,3.979,.083),bevel=.018)
    for y in (-1.607,1.367):
        q=p+Y*y+Z*2.538
        g.line("Ink black",[q+Z*.61,q],.012,5)
        g.oval("Eave",q,(.2,.21,.113),16,7)
        g.oval("Garden glow",q-Z*.101,(.111,.111,.099),16,7)
        lamp("Pavilion",q-Z*.217,163,"ffc183",.169,None,'POINT')
    for y in (-8.02,-4.051,.483,6.23,10.77):
        for s in (-1,1):
            q=V((-6.843 if s==-1 else 4.067,y,.724))
            g.tube("Wet bole",q-Z*.82,q,.074,7)
            g.tube("Day steel",q-Z*.129,q,.084,9)
            g.tube("Garden glow",q,q+Z*.191,.076,10)
            g.oval("Day steel",q+Z*.201,(.123,.123,.041),13,5)
            lamp("Orchard lights",q+Z*.178,47.4,"ffc692",.182,None,'POINT')
    g.build()
