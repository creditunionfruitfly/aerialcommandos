"""Pilot, helmet fittings, harness, pocket prop and armature anchors."""
from math import sin, cos, pi, tau, radians, sqrt, asin
from random import Random
from mesh import DESIGN, Mesh, V, X,Y,Z, samples, rot, signed
from head import head_bones, H
from tangent import winged_slice, SIDES, T

S=V(T["seat"])
HEAD=V(T["pilot_head"])
C=DESIGN['characters']


def wrists(side):
    return V((.264,2.561,.781)) if side>0 else V((-.308,2.539,.776))


def rider_bones():
    bones = {"hips":("root",S+Z*.118),
             "spine":("hips",S+Z*.23),
             "neck":("spine",HEAD-Z*.165),
             "bottle":("spine",V((-.179,2.462,.721)))}
    bones["fill"]=("bottle",V((-.179,2.462,.621)))
    bones["cap"]=("bottle",V((-.179,2.462,.813)))
    bones.update(head_bones(HEAD))
    for side,s in SIDES:
        bones.update({
            "upperarm_"+s:("spine",(.218*side,2.18,.856)),
            "forearm_"+s:("upperarm_"+s,(.303*side,2.259,.669)),
            "hand_"+s:("forearm_"+s,wrists(side)),
            "thigh_"+s:("hips",(.136*side,2.176,.566)),
            "shin_"+s:("thigh_"+s,(.128*side,2.548,.609)),
            "foot_"+s:("shin_"+s,(.141*side,2.758,.526))
        })
    return bones


def helmet(g, h, factor=1, hero=False, stowed=False, detail=None):
    """An aluminium pot with a parked visor, scuffed ear protection and a loose mask."""
    first = len(g.verts)
    g.bone="head"
    def position(a,t,inflate=0):
        # Low nape and a high brow. A shallow dent near the right temple.
        brow=max(0,cos(a))**.48
        bottom=-.49+1.04*brow
        angle=bottom+(pi/2-.005-bottom)*t
        dent=.011*max(0,1-((a-.68)/.19)**2-((t-.472)/.095)**2)**2
        scale=1+inflate-dent/.2
        return V((.215*sin(a)*cos(angle)*scale,
                  -.040+.221*cos(a)*cos(angle)*scale,
                  .063+.208*sin(angle)*scale))
    cap=detail.F['helmet'] if detail else None
    n=cap['segments'] if cap else 48 if hero else 32
    k=cap['rings'] if cap else 22 if hero else 12
    hrows=[[position(i*tau/n,j/k) for i in range(n)] for j in range(k+1)]
    def finish(row,col):
        if row < 1: return "Graphite"
        if n*.45<col<n*.55: return "Tangerine" if col % 5 else "Midnight"
        return "Patina"
    # Longitude ascends clockwise for this dome.
    g.rows(finish,hrows,caps=(None,"Patina"),flip=True)
    if not hero:
        # The front lip sits above the skull. Close the underside with a sewn
        # leather roll over a solid foam liner. Looking up from either shoulder
        # must reveal the dark liner even when back faces are culled.
        ring=hrows[0]
        target=[v*H["flight"]["rim_liner"]-Y*.028-Z*.018 for v in ring]
        rows=[ring]
        for t,fall in ((.067,.013),(.219,.016),(.627,.009),(1,0)):
            rows.append([a.lerp(b,t)-Z*fall for a,b in zip(ring,target)])
        g.rows(lambda i,j:"Leather" if i==0 else "Harness",rows,caps=(None,"Harness"))
        g.line("Leather",rows[2],.009,n=7,loop=True)
        g.line("Kapok",rows[1],.0017,n=5,loop=True)
    for t,w,mat in [(0,.014,"Leather"),(.070,.007,"Titanium"),(.088,.004,"Graphite")]:
        g.line(mat,[position(i*tau/n,t,.003) for i in range(n)],w,n=6,loop=True)
    def glass(a,t):
        p=position(a,.078+t*.474*(1-.45*(abs(a)/1.25)**2),.083)
        p.y+=.014*cos(a)
        p.z-=.024*(abs(a)/1.29)**3
        return p
    m=cap['visor_columns'] if cap else 24
    k=cap['visor_rows'] if cap else 8
    visor = [[glass((i/m*2-1)*1.254,j/k) for i in range(m+1)] for j in range(k+1)]
    g.rows("Visor",visor,closed=False,flip=True)
    if not hero:
        # Opaque raised shield, with a return along the exposed bottom edge.
        lip=[position((i/m*2-1)*1.254,.062,-.015) for i in range(m+1)]
        g.rows("Graphite",[visor[0],lip],closed=False)
        for index in (0,-1):
            edge=[row[index] for row in visor]
            g.line("Blacksteel",edge,.0049,n=6)
    g.line("Blacksteel",visor[0],.008,n=6)
    g.line("Graphite",visor[-1],.008,n=6)
    for side,s in SIDES:
        if detail:
            detail.earcup(g,side)
            continue
        # Leather headphones under two concentric, articulated, metal cups.
        g.oval("Harness",(.181*side,-.042,.006),(.055,.119,.142),16,10)
        g.oval("Patina",(.203*side,-.054,.013),(.047,.110,.126),16,10)
        g.ring("Titanium",(.236*side,-.055,.012),X,.079,.012,20,6)
        g.tube("Graphite",(.234*side,-.055,.011),(.26*side,-.055,.011),.068,20)
        g.tube("Patina",(.26*side,-.055,.011),(.266*side,-.055,.011),.055,20)
        winged_slice(g,V((.268*side,-.055,.018)),side*Y,Z,.033)
        g.line("Blacksteel",[(.216*side,.077,.125),(.222*side,.092,.039),
                              (.241*side,.048,-.07),(.183*side,.045,-.118)],.012,n=7,steps=2)
        for y,z in ((.055,.059),(.055,-.047),(-.108,.077),(-.108,-.049)):
            g.tube("Titanium",(.216*side,y,z),(.244*side,y,z),.010,10)
            g.box("Shadow",(.245*side,y,z),(.002,.012,.002),orient=rot(X,.45))
        g.tube("Chrome",(.198*side,.091,.112),(.232*side,.091,.112),.021,12)
        g.tube("Shadow",(.231*side,.091,.112),(.235*side,.091,.112),.012,12)
        if hero:
            for k in range(10):
                a = side*(1.4+k*.147)
                c = position(a,.112,.02)
                g.oval("Blacksteel",c,(.003,.003,.003),8,4)
    # Flexible mask hose, carried completely clear of the snout.
    path=[(.207,.053,-.05),(.232,.099,-.111),(.238,.148,-.178),(.208,.17,-.217)]
    g.line("Chrome",path,.012,n=8,steps=3)
    g.oval("Graphite",(.218,.155,-.209),(.056,.079,.097),16,9,orient=rot(X,.37))
    g.oval("Patina",(.228,.189,-.195),(.054,.063,.077),16,9,orient=rot(X,.37))
    if detail:
        detail.valve(g)
    else:
        g.tube("Titanium",(.243,.226,-.206),(.243,.257,-.206),.043,16)
        g.tube("Graphite",(.243,.255,-.206),(.243,.26,-.206),.033,14)
        for j in range(4):
            g.box("Patina",(.243,.262,-.222+j*.011),(.048,.003,.003))
    hose=[(.209,.188,-.267),(.246,.201,-.302),(.244,.196,-.392),(.198,.177,-.423)]
    if stowed:
        hose=[(.209,.188,-.267),(.206,.145,-.302),(.174,.068,-.307),
              (.158,-.042,-.263),(.154,-.08,-.174),(.177,-.052,-.063)]
    cable=samples(hose,8)
    g.line("Graphite",cable,.021,n=8)
    for j in range(1,len(cable)-1,1 if hero else 2):
        g.ring("Titanium" if j<3 else "Leather",cable[j],V(cable[j+1])-V(cable[j-1]),.0218,.004,12,6)
    g.verts[first:]=[tuple(V(h)+V(p)*factor) for p in g.verts[first:]]


def capitals(g,center,label):
    """Cylindrical, condensed upper-case lettering clear of the gripping fingers."""
    radius=label["radius"]
    width=label["width"]
    height=label["height"]
    stroke=label["stroke"]
    # Center strokes in cap units. A separate bar across the A holds when
    # compressed to the side of the cylinder in the 40 mm view.
    strokes={
        "V":[[(0,1),(.5,0),(1,1)]],
        "I":[[(.5,0),(.5,1)]],
        "T":[[(0,1),(1,1)],[(.5,1),(.5,0)]],
        "A":[[(0,0),(.5,1),(1,0)],[(.207,.362),(.793,.362)]],
        "M":[[(0,0),(0,1),(.5,.411),(1,1),(1,0)]],
        "N":[[(0,0),(0,1),(1,0),(1,1)]],
        "C":[[(1,.807),(.894,.941),(.711,1),(.291,1),(.062,.91),(0,.782),
              (0,.236),(.089,.084),(.277,0),(.754,0),(.938,.067),(1,.179)]],
        " ":[]
    }
    widths={"V":1,"I":.155,"T":1,"A":.947,"M":1.116,"N":1,"C":1.022," ":.394}
    gap=.491
    scale=width/(sum(widths[c] for c in label["text"])+gap*(len(label["text"])-1))
    def on_glass(x,z):
        t=-x/radius-radians(label.get("turn_degrees",0))
        return center+V((radius*sin(t),radius*cos(t),z))
    pen=-width*.5
    for char in label["text"]:
        length=widths[char]*scale
        for path in strokes[char]:
            points=[(pen+x*length,label["base"]+height*y) for x,y in path]
            for (x,z),(u,v) in zip(points,points[1:]):
                d=V((u-x,v-z)).normalized()
                across=V((-d.y,d.x))*(stroke*.5)
                a=V((x,z))-d*(stroke*.45)
                b=V((u,v))+d*(stroke*.45)
                g.poly("Ink",[on_glass(*p) for p in (a-across,b-across,b+across,a+across)])
        pen+=length+gap*scale


def bottle(g, center, hero=False, marking=None):
    p = V(center)
    g.bone="bottle"
    h=C["bottle_height"]
    half=h/2
    def ring(w,z):
        return [p+V((w*sin(i*tau/24),w*cos(i*tau/24),z)) for i in range(24)]
    g.rows("Amber",[ring(w,z) for w,z in [(.038,-half),(.049,-half+.009),(.049,.053),
                                          (.046,.066),(.031,.075),(.031,.086)]],
           caps=("Amber",None),flip=True)
    g.rows("Cream",[ring(.050,-.056),ring(.050,.034)],flip=True)
    if marking:
        marking(g,p)
    elif not hero:
        capitals(g,p,C["bottle_label"])
        # Two ridges in the moulded neck catch the light below the lid.
        g.box("Amber",p+V((0,-.033,.078)),(.021,.012,.013),bevel=.003)
        g.tube("Amber",p+V((-.014,-.034,.084)),p+V((.014,-.034,.084)),.0032,10)
        for dz in (.078,.084):
            g.ring("Amber",p+Z*dz,Z,.0316,.0013,24,5)
        g.ring("Amber",p-Z*.091,Z,.048,.0017,24,5)
    else:
        start=len(g.verts)
        g.label("Ink","VITAMIN C",p+V((0,.051,-.008)),.124,-X,Z)
        for i in range(start,len(g.verts)):
            q=V(g.verts[i])-p
            theta=q.x/.050
            g.verts[i]=tuple(p+V((.051*sin(theta),.051*cos(theta),q.z)))
    g.bone="cap"
    g.tube("Cream",p+Z*.076,p+Z*half,.038,22)
    g.ring("Amber",p+Z*.079,Z,.038,.0025,22,4)
    if not hero:
        # Moulded seal visible inside the raised lid and short grip ribs.
        g.tube("Amber",p+Z*.0738,p+Z*.0767,.0304,24)
        g.tube("Cream",p+Z*.073,p+Z*.074,.0276,24)
        g.ring("Cream",p+Z*.0731,Z,.0241,.00146,24,6)
        g.ring("Cream",p+Z*.0732,Z,.0107,.00075,20,5)
        for i in range(18):
            a=tau*i/18
            g.box("Cream",p+V((.038*sin(a),.038*cos(a),.091)),(.0037,.0021,.014),orient=rot(Z,-a))
    else:
        for i in range(26):
            v = V((sin(tau*i/26)*.038,cos(tau*i/26)*.038,0))
            g.tube("Cream",p+v+Z*.084,p+v+Z*.098,.001,5)
    g.bone="fill"
    radius=C["pellet_diameter"]*.5
    for i in range(C["pellets"]):
        a=i*2.4
        g.oval("Pill",p+V((.028*sin(a),.028*cos(a),-.086+i*.013)),(radius,)*3,8,4)


def sleeve(g,a,b,width,r):
    a,b = V(a),V(b)
    side=(b-a).normalized()
    u=(X if abs(side.x) < .75 else Z).cross(side).normalized()
    v=side.cross(u)
    rows=[]
    for i, (t,h) in enumerate(((-.08,.29),(-.01,.86),(.11,1),(.21,.91),(.65,.84),
                                (.74,.79),(.79,.87),(.84,.74),(.88,.81),(.95,.67),(1.07,.55))):
        ring=[]
        for j in range(12):
            w=tau*j/12
            offset = side*(.006*sin(w+i*1.27))
            shape = (u*cos(w)+v*sin(w))*h*(width + (r-width)*max(t,0))
            ring.append(a.lerp(b,t)+shape+offset)
        rows.append(ring)
    g.rows("Uniform",rows,caps=True)


def gloves(g,p,side,mitt=False):
    p=V(p)
    g.oval("Leather",p,(.059,.059,.046),12,8,power=.81)
    g.oval("Harness",p+Z*.012-Y*.019,(.053,.057,.041),12,7,power=.81)
    for j in range(4):
        a=p+V(((j-1.5)*.024,.031,.031))
        g.line("Leather",[a,a+V((.004,.039,-.009)),a+V((0,.043,-.048)),a+V((0,.023,-.073))],
              [.015,.016,.014,.010],7)
    g.line("Leather",[p+V((-.023*side,-.01,.017)),p+V((-.054*side,.018,.032)),p+V((-.039*side,.047,.037))],
           [.023,.022,.014],8,steps=2)


def straps(g,centre,hero=False):
    p=V(centre)
    g.bone="spine"
    for side,s in SIDES:
        webbing = [(.138,.134,-.153),(.166,.196,.016),(.156,.184,.149),(.151,.100,.204),(.157,-.081,.184)]
        path = [p+V((x*side,y,z)) for x,y,z in webbing]
        for j in (-1,1):
            w=[q+X*j*.03 for q in path]
            g.line("Kapok",w,.0028,n=5,steps=3)
        for a,b in zip(path,path[1:]):
            g.box("Harness",a.lerp(b,.5),(.061,.012,(a-b).length+.005),
                  orient=(b-a).to_track_quat("Z","X"))
        q=p+V((side*.164,.206,.044))
        g.box("Titanium",q,(.082,.017,.056),bevel=.006)
        g.box("Graphite",q+Y*.011,(.065,.012,.038),bevel=.003)
        g.box("Chrome",q+Y*.02,(.071,.007,.009))
        if hero:
            for i in range(2):
                for t in range(8):
                    v=p+V((side*.169+(.021 if i else -.021),.202,.066+t*.007))
                    g.box("Kapok",v,(.0013,.0013,.004))
    g.box("Harness",p+V((-.026,.198,.078)),(.18,.018,.083),bevel=.007)
    g.box("Midnight",p+V((-.026,.21,.078)),(.167,.012,.073),bevel=.004)
    winged_slice(g,p+V((-.025,.218,.093)),-X,Z,.028)
    g.label("Cream","COMMANDO",p+V((-.026,.218,.061)),.145,-X,Z)


def pilot(bones,hero=False,detail=None):
    g = Mesh("Tangent.Commando","hips")
    g.oval("Flight",S+Z*.137,(.237,.231,.114),18,9,power=.78)
    g.bone = "spine"
    centre = S+V((0,-.042,.274))
    g.oval("Uniform",centre,(.247,.209,.239),22,15,power=.82)
    g.bone="neck"
    g.oval("Flight",HEAD-Z*.194,(.171,.177,.108),18,10)
    g.bone="belt"
    g.box("Harness",S+V((0,.179,.123)),(.41,.061,.084),bevel=.021)
    g.box("Titanium",S+V((0,.216,.123)),(.098,.047,.089),bevel=.011)
    for side,s in SIDES:
        a,b,c=[bones[key+"_"+s][1] for key in ("thigh","shin","foot")]
        g.bone="thigh_"+s
        g.oval("Uniform",V(a).lerp(V(b),.5),(.114,.221,.097),12,8,power=.82)
        g.bone="shin_"+s
        g.tube("Flight",b,c,(.084,.067),10)
        g.bone="foot_"+s
        g.oval("Leather",c,(.078,.132,.076),12,7,power=.76)
        a,b,c=[bones[key+"_"+s][1] for key in ("upperarm","forearm","hand")]
        g.bone="upperarm_"+s
        sleeve(g,a,b,.104,.094)
        g.oval("Uniform",a,(.104,.115,.097),13,7)
        g.bone="forearm_"+s
        sleeve(g,b,c,.098,.081)
        g.tube("Flight",V(b).lerp(V(c),.78),V(b).lerp(V(c),.94),.067,14)
        g.bone="hand_"+s
        gloves(g,c,side)
    straps(g,centre,hero)
    helmet(g,HEAD,hero=hero,detail=detail)
    bottle(g,bones['bottle'][1],hero)
    return g
