"""Two original flight bodies fitted to the same pressure vessel and control rig.

The cross sections in data/art/airframes.json drive the skin, moving surfaces,
control pivots and load stations. All geometric construction is in Blender metres.
"""
import argparse
import json
import sys
from pathlib import Path
from math import cos,sin,tau,pi

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from mathutils.bvhtree import BVHTree
import bpy
from mesh import ROOT,V,X,Y,Z,Mesh,rot,samples,signed,DESIGN
import build
import tangent
from tangent import SIDES,M
import flight_finish as detail

DESIGNS=json.loads((ROOT/"data/art/airframes.json").read_text())
LOADS=json.loads((ROOT/"data/weapons.json").read_text())
R=LOADS["orange"]["diameter_m"]*.5


def interpolate(rows,x):
    """Evaluate the same piecewise linear loft used for the panels and hinges."""
    for a,b in zip(rows,rows[1:]):
        if a[0]<=x<=b[0]+.00001:
            u=(x-a[0])/(b[0]-a[0])
            return [p+u*(q-p) for p,q in zip(a,b)]
    raise ValueError("Outside airfoil "+str(x))


def stations(plan):
    """Alternating port and starboard. Reserve the empty sockets in the armature."""
    n=0
    def emit(x,y,z,weapon):
        nonlocal n
        for side in (-1,1):
            n+=1
            yield f"rack_{n:02d}",V((side*x,y,z)),weapon
    for y,*xs in plan["orange_rows"]:
        for x in xs:
            yield from emit(x,y,plan["orange_z"],"orange")
    for x,y in plan["missile_pairs"]:
        yield from emit(x,y,plan["missile_z"],"missile")


def nozzle(index):
    return "nozzle_R" if index else "nozzle"


def hull(g,d):
    base,dark,bright,trim=d["paints"]
    # The cabin section from the engine bulkhead to the front windshield
    # keeps its measured shoulder clearance and exact canopy contact line.
    cabin=[s for s in tangent.T["sections"] if .4<=s[0]<=3.9]
    shape=samples(d["aft"]+cabin+d["bow"],2)
    ring=32
    def point(sec,a,off=0):
        y,w,top,belly,k=sec
        return V(((w+off)*signed(sin(a),2/k),y,
                  .5*(top+belly)+(.5*(top-belly)+off)*signed(cos(a),2/k)))
    def paint(i,j):
        y=shape[i][0]
        m=min(j,ring-j-1)
        if y>d["bow"][-4][0]:return dark if y<d["bow"][-2][0] else "Blacksteel"
        if y>d["bow"][0][0]:return bright if y<d["bow"][1][0] else trim
        if i<3:return "Titanium" if i==2 else dark
        if m<2:return dark
        if m<6:return base
        if m==6:return bright
        if m==7:return trim
        if m<11:return dark
        return "Porcelain" if i%9!=0 else base
    g.rows(paint,[[point(sec,tau*j/ring) for j in range(ring)] for sec in shape],
           uv=lambda j,i,p:(j*2/ring,p[1]/M),caps=("Blacksteel","Graphite"))
    for i in (3,6,11,15,20,27,31,34):
        g.line("Titanium",[point(shape[i],tau*j/ring,.0021) for j in range(ring)],.0091,n=4,loop=True)
    for side,s in SIDES:
        # Recessed pressure belt, exposed latches, capped probes and a leaf flash.
        g.box("Titanium",(side*.732,2.08,.397),(.14,1.65,.083),bevel=.021)
        g.box(base,(side*.742,2.18,.43),(.13,1.25,.024))
        for k in range(3):
            g.box(bright,(side*.795,1.68+k*.164,.442),(.108,.063,.012))
        g.oval(dark,(side*.71,2.64,.141),(.197,.627,.185),14,8)
        g.tube("Titanium",(side*.733,2.95,.16),(side*.733,3.39,.14),(.096,.081),12)
        g.tube("Shadow",(side*.733,3.38,.14),(side*.733,3.41,.14),.064,10)
        for k,shade in enumerate((dark,bright,trim)):
            rows=[]
            for j,sec in enumerate(shape[6:24]):
                a=(j-5)*.031+k*.078+.683
                rows.append([point(sec,side*(a+t),.012) for t in (-.023,.023)])
            g.rows(shade,rows,closed=False,flip=side<0)
    # The upper lip follows a single brake hinge, with the crest clear of
    # the inner edges of the Pulp Wagon's intake pods.
    p=V(d["brake"])
    g.bone="airbrake"
    g.box(dark,p-Y*.64+Z*.018,(.835,1.266,.068),bevel=.028)
    g.box(trim,p-Y*1.055+Z*.056,(.799,.23,.019))
    for k in range(5):
        q=p+X*((k-2)*.136)-Y*.493+Z*.061
        g.box("Graphite",q,(.084,.677,.027))
        g.box("Titanium",q+Y*.299+Z*.013,(.1,.041,.011))
    g.bone="root"


def wing(g,d,side,s):
    base,dark,bright,trim=d["paints"]
    rows=d["wings"]
    half=rows[-1][0]
    hinge=d["hinge"]
    bands=[(end*half,d["paints"][shade]) for end,shade in d["wing_bands"]]
    stops=[x for x,_ in bands]
    stops=sorted(stops+[row[0] for row in rows if min(abs(x-row[0]) for x in stops)>.038])
    def upper(x):
        _,nose,tail,z,h=interpolate(rows,x)
        span=nose-hinge
        # The terminal nose wraps underneath. A blunt, capped rear spar
        # leaves room for the separate elevator and flap shells to move.
        stripe=[(k,1-.48*(k-.338)/.633) for k in d["stripe"]]
        return [(side*x,nose-k*span,z+t*h) for k,t in (
            (0,.041),(.028,.473),(.098,.841),(.338,1),*stripe,(.971,.52),
            (.971,-.482),(.339,-.655),(.104,-.571),(.026,-.31))]
    def paint(i,j):
        x=.5*(stops[i]+stops[i+1])
        panel=next(color for edge,color in bands if x<=edge)
        if j in (0,11):return "Titanium"
        if j==1:return trim
        if j in (4,5) and x<half*.944:return d["stripe_paint"][j-4]
        if j==7:return "Graphite"
        if j==9 and panel==base:return dark
        return panel
    begin=len(g.faces)
    uv=lambda j,i,p:(abs(p[0])/M,p[1]/M)
    rings=g.rows(paint,[upper(x) for x in stops],flip=side<0,smooth=False,uv=uv)
    # Each stripe adds collinear vertices. Fan the two caps from the spar
    # centre so no diagonal can create a zero-area triangle along the paint.
    for ring,mat,flip in ((rings[0],dark,side>0),(rings[-1],"Titanium",side<0)):
        point=g.vertex(sum((V(g.verts[i]) for i in ring),V((0,0,0)))/len(ring))
        for i,j in zip(ring,ring[1:]+ring[:1]):
            g.face(mat,[point,i,j],flip=flip)
    shell=BVHTree.FromPolygons(g.verts,g.faces[begin:])
    for key in ("flap","elevon"):
        a,b=d[key]
        g.bone=key+"_"+s
        def trailing(x):
            _,_,rear,z,h=interpolate(rows,x)
            return [(side*x,hinge+t*(rear-hinge),z+h*v) for t,v in (
                (0,.344),(.173,.536),(.922,.18),(1,.116),(1,-.152),(.196,-.426),(0,-.312))]
        xs=[a,a+.12,b-.291,b-.183,b]
        g.rows(lambda i,j:"Titanium" if j in (3,6) else bright if i==2 else
               trim if i==3 else base if key=="flap" else dark,
               [trailing(x) for x in xs],caps=("Graphite","Graphite"),
               flip=side<0,smooth=False,uv=uv)
        g.bone="root"
        for x in (a+.216,b-.363):
            _,_,_,z,h=interpolate(rows,x)
            g.tube("Titanium",(side*x-.091,hinge,z),(side*x+.091,hinge,z),h*.545,8)
            g.box(dark,(side*x,hinge+.128,z),(.09,.216,h*1.254),bevel=.014)
    # Formation lamp and two conformal squadron markings, visible in chase.
    tip=V((side*(half-.078),rows[-1][1]-.105,rows[-1][3]))
    g.oval("Starboard" if side>0 else "Port",tip,(.071,.192,.074),12,6)
    x,y,r=d["mark"]
    center=V((side*x,y,.18))
    first=len(g.verts)
    if side<0:
        detail.badge(g,center,X,Y,r)
    else:
        g.label(d["ink"],d["number"],center,d["letter_width"],X,Y)
    tangent.project(g,first,shell,Z,detail)
    # A paired line of recessed, screw-capped service access covers.
    for j in range(3):
        x=d["flap"][0]+.078+j*.233
        first=len(g.verts)
        p=V((side*x,hinge+.353,.156))
        g.poly(dark,[p+X*i+Y*k for i,k in ((-.079,-.087),(.079,-.087),(.079,.087),(-.079,.087))])
        for k in (-1,1):
            q=p+Y*(k*.112)
            g.poly("Butter",[q+X*i+Y*j for i,j in ((-.027,-.009),(.027,-.009),(.027,.009),(-.027,.009))])
        tangent.project(g,first,shell,Z,detail)
    # The forked marking wraps continuously from the top to the underside.
    # Keep it readable past both hot nozzles with the load completely gone.
    stab=d["stabilizer"]
    ends=[stab[-1][0]*u for u in (.68,.814,.855,.94)]
    columns=sorted(ends+[x for x,*_ in stab if min(abs(t-x) for t in ends)>.049])
    def tailpaint(i,j):
        x=.5*(columns[i]+columns[i+1])
        if j in (0,3):return dark
        if ends[0]<=x<ends[1]:return d["stripe_paint"][0]
        if ends[1]<=x<ends[2]:return d["stripe_paint"][1]
        if x>=ends[3]:return bright
        return base
    tail=[interpolate(stab,x) for x in columns]
    g.rows(tailpaint,
           [[(side*x,y,z+t*h) for y,t in ((lead,0),(lead-.147,.78),(aft,.171),(aft,-.169),(lead-.143,-.626))]
            for x,lead,aft,z,h in tail],
           caps=("Titanium",trim),flip=side<0,smooth=False,uv=uv)


def rudders(g,d):
    base,dark,bright,trim=d["paints"]
    hinge=d["rudder_axis"]
    fins=d["fins"]
    unit=len(d["engines"])==1
    def vertical(z,x,front,aft,r,side):
        span=front-aft
        return [(side*(x+k*r),front-span*t,z) for t,k in (
            (0,0),(.062,-.653),(.277,-1),(.84,-.836),(1,-.476),(1,.477),(.281,1),(.062,.65))]
    for side in ((1,) if unit else (1,-1)):
        begin=len(g.faces)
        def paint(i,j):
            if i==len(fins)-2:return trim
            if i==len(fins)-3:return bright
            if i==len(fins)-4:return base if unit else "Butter"
            if j==4:return "Graphite"
            if j in (0,7):return bright
            return dark if unit else base
        g.rows(paint,[vertical(z,x,front,hinge+.042,w,side) for z,x,front,w in fins],
               flip=side<0,caps=("Titanium",dark),smooth=False,uv=lambda j,i,p:(p[1]/M,p[2]/M))
        surface=BVHTree.FromPolygons(g.verts,g.faces[begin:])
        z=(1.754 if unit else .621)
        _,x,nose,w=interpolate(fins,z)
        y=hinge+.49*(nose-hinge)
        for sign in ((-1,1) if unit else (side,)):
            start=len(g.verts)
            point=V((side*x+sign*w,y,z))
            detail.badge(g,point,Y*sign,Z,.471 if unit else .313)
            tangent.project(g,start,surface,X*sign,detail)
    # The interceptor has one continuous fixed spar with two hinged tabs.
    # On the strike pair both tips carry a full-height moving panel.
    for index,s in enumerate(("L","R")):
        side=1 if unit or s=="R" else -1
        low,high=d["rudders"][index]
        g.bone="rudder_"+s
        def tab(t):
            z=low+(high-low)*t
            _,x,nose,w=interpolate(fins,z)
            chord=(.786-.101*z) if unit else (.44-.073*z)
            return vertical(z,x,hinge,hinge-chord,.631*w,side)
        g.rows(lambda i,j:bright if i==1 else trim if i==2 else base if unit else dark,
               [tab(t) for t in (0,.641,.717,.873,1)],
               flip=side<0,caps=("Titanium","Titanium"),smooth=False)
        g.bone="root"
        for t in (.178,.815):
            z=low+(high-low)*t
            a,b=(V((side*interpolate(fins,z+k)[1],hinge+.021,z+k)) for k in (-.069,.069))
            g.tube("Titanium",a,b,.047,8)


def intake(g,p,outer,width,height,base,edge):
    """Rolled leading edge with a recessed fan and swept stator blades."""
    def loop(y,r):
        return [p+V((r*width*sin(tau*k/24),y,r*height*cos(tau*k/24))) for k in range(24)]
    g.rows(lambda i,j:(base,edge,"Titanium","Graphite","Blacksteel")[i],
           [loop(y,r) for y,r in ((-.21,outer),(-.057,1),(.023,.946),(.042,.857),(-.093,.806),(-.439,.727))])
    g.poly("Shadow",loop(-.456,.732))
    for k in range(16):
        c=tau*k/16
        def at(r,a):
            return p+V((width*r*sin(c+a),-.413+.048*r,height*r*cos(c+a)))
        g.poly("Titanium" if k%2 else "Blacksteel",
               [at(.14,-.121),at(.18,.099),at(.667,.299),at(.688,.062)])
    g.tube("Titanium",p-Y*.436,p-Y*.192,(width*.174,width*.066),14)
    g.tube(edge,p-Y*.193,p-Y*.137,(width*.068,width*.018),10)


def pods(g,d):
    """Twin shoulder pods over a ribbed crate keel and riveted loading ramp."""
    base,dark,bright,trim=d["paints"]
    for x,y,z,k in d["engines"]:
        nose=V((x,-1.182,z))
        intake(g,nose,1.032,.793,.796,base,trim)
        rows=[(-5.611,.588),(-5.392,.633),(-5.048,.714),(-4.986,.731),(-4.738,.744),
              (-4.092,.783),(-3.929,.793),(-3.521,.82),(-2.437,.84),(-2.298,.84),(-1.393,.818)]
        g.rows(lambda i,j:"Blacksteel" if i<2 else bright if i in (2,5,8) else trim if i in (3,4) or j in (0,23)
               else dark if 8<=j<16 else base,
               [[(x+r*sin(tau*j/24),v,z+r*cos(tau*j/24)) for j in range(24)] for v,r in rows],
               uv=lambda j,i,p:(2*j/24,p[1]/M))
        for i in (2,6,8):
            at,r=rows[i]
            g.ring("Titanium",(x,at,z),Y,r,.013,24,4)
        g.box(dark,(x,-3.057,.774),(.528,3.014,.584),bevel=.147)
        for q in (-1,1):
            for i in range(4):
                a=V((x+q*(.811-.007*i),-2.601-i*.143,z+.134))
                g.box("Graphite",a,(.037,.061,.353),orient=rot(X,-.293))
                g.box(bright,a+Y*.042,(.044,.024,.359),orient=rot(X,-.293))
        g.box(dark,(x,-3.246,z+.819),(.249,1.611,.084),bevel=.031)
        g.box(bright,(x,-3.414,z+.863),(.08,1.044,.024))
    for side,s in SIDES:
        # Folded vertical cargo braces, with steel feet and matching belly rails.
        g.box(dark,(side*1.341,-2.819,-.438),(.246,4.531,.626),bevel=.17)
        g.box(trim,(side*1.392,-2.923,-.543),(.207,3.975,.18),bevel=.05)
        g.box("Titanium",(side*.773,-2.662,-.973),(.061,4.583,.149))
        for i in range(6):
            y=-4.686+.673*i
            g.box(base,(side*1.422,y,-.361),(.193,.119,.812),bevel=.032)
            g.box("Titanium",(side*1.45,y,-.74),(.136,.176,.108))
            g.tube("Blacksteel",(side*1.504,y,-.74),(side*1.545,y,-.74),.033,8)
    # Rear access ramp with rubber compression strip and twin amber position lamps.
    for side in (-1,1):
        g.box("Graphite",(side*.62,-5.907,-.232),(.171,1.321,.196),orient=rot(X,-.631))
        g.oval("Tangerine",(side*.421,-6.539,.154),(.085,.038,.073),12,6)
    for i in range(5):
        g.box(dark if i%2 else "Titanium",(0,-6.138+i*.149,-.174-i*.124),
              (1.131+.103*i,.18,.124),orient=rot(X,-.631))


def ducts(g,d):
    """The long centreline motor takes air through two flared cheek scoops."""
    base,dark,bright,trim=d["paints"]
    for side,s in SIDES:
        nose=V((side*.914,1.46,-.187))
        intake(g,nose,.984,.37,.432,base,bright)
        sections=[(-4.311,.607,.231,.253),(-3.046,.773,.33,.317),(-2.831,.809,.342,.341),
                  (-1.449,.917,.373,.407),(-.771,.969,.391,.439),(.823,.947,.378,.437),
                  (1.25,.914,.364,.425)]
        g.rows(lambda i,j:dark if i==0 or 5<=j<10 else trim if i==1 else base,
               [[(side*(x+w*sin(tau*j/16)),y,nose.z+h*cos(tau*j/16)) for j in range(16)]
                for y,x,w,h in sections],flip=side<0,uv=lambda j,i,p:(j/16,p[1]/M))
        g.oval(dark,(side*.702,-4.473,.341),(.301,1.574,.271),15,8)
        g.oval(bright,(side*.728,-4.647,.486),(.126,1.271,.137),12,6)
        for i in range(5):
            p=V((side*.602,-3.043-i*.178,.694-i*.008))
            g.box("Graphite",p,(.388,.123,.052),orient=rot(Y,side*.456))
            g.box("Titanium",p+Y*.053+Z*.035,(.39,.024,.02),orient=rot(Y,side*.456))
        g.box("Titanium",(side*.381,-6.902,.577),(.076,1.028,.179),bevel=.032)
        g.box(trim,(side*.381,-6.959,.642),(.094,.617,.071))


def exhaust(g,index,setup):
    """Each iris scales about its own centre. The diffuser and igniter stay fixed."""
    x,y,z,k=setup
    center=V((x,y,z))
    def plate(angle,depth,radius):
        return center+k*V((sin(angle)*radius,depth,cos(angle)*radius))
    def ring(depth,radius,segments=32):
        return [plate(j*tau/segments,depth,radius) for j in range(segments)]
    g.rows(lambda i,j:"Blacksteel" if i==0 else "Titanium" if i==2 else "Midnight",
           [ring(depth,r) for depth,r in ((.241,.46),(.683,.495),(.72,.611),(.542,.683),(.461,.711))],flip=True)
    g.bone=nozzle(index)
    for i in range(16):
        a=tau*i/16
        g.rows(lambda j,c:"Titanium" if c==1 and i%2 else "Blacksteel",
               [[plate(a+t*.183,depth,r+(.026 if abs(t)<.99 else 0)) for t in (-1,-.4,.4,1)]
               for depth,r in ((0,.557),(.093,.577),(.384,.671),(.508,.696))],
               closed=False,smooth=False)
    g.tube("Graphite",center+Y*.013*k,center+Y*.501*k,(.547*k,.587*k),24,caps=False)
    g.ring("Titanium",center+Y*.027*k,Y,.521*k,.019*k,24,5)
    g.bone="root"
    g.tube("Blacksteel",center+Y*.256*k,center+Y*.347*k,.517*k,24)
    g.ring("Incandescent",center+Y*.236*k,Y,.381*k,.037*k,24,5)
    g.ring("Copper",center+Y*.227*k,Y,.297*k,.016*k,24,4)
    for i in range(12):
        a=tau*i/12
        g.tube("Copper",plate(a,.211,.122),plate(a,.215,.376),.014*k,5)
        g.tube("Titanium",plate(a,.431,.681),plate(a,.721,.739),.025*k,6)
    g.tube("Titanium",center+Y*.036*k,center+Y*.244*k,(.12*k,.192*k),16)
    g.tube("Graphite",center+Y*.024*k,center+Y*.082*k,.094*k,14)


def stores(g,d):
    for key,p,weapon in stations(d):
        _,_,_,z,h=interpolate(d["wings"],abs(p.x))
        base=p.z+(.85*R if weapon=="orange" else .111)
        top=z-.244*h
        g.box("Blacksteel",(p.x,p.y,.5*(top+base)),(.106,.41,top-base))
        g.box("Titanium",(p.x,p.y,base),(.128,.419,.046))
        g.bone=key
        if weapon=="orange":
            g.oval("Orange",p,(R,)*3,12,8)
            g.tube("Leaf",p+Y*.227,p+Y*.318,(.063,.029),6)
        else:
            a=p-Y*.75
            g.tube("Tangerine",a,a+Y*1.57,(.141,.045),14)
            g.tube("Orange",a+Y*1.57,a+Y*1.74,(.047,.008),14)
            g.tube("Butter",a+Y*.193,a+Y*.288,(.139,.131),14)
            g.tube("Titanium",a-Y*.079,a,(.102,.145),14)
            for j in range(4):
                axis=X*cos(j*pi*.5)+Z*sin(j*pi*.5)
                g.box("Leaf",a+axis*.126,(.039,.424,.186),orient=rot(Y,pi/2-j*pi/2))
                q=a+axis*.242
                g.tube("Leaf",q-Y*.193,q+Y*.125,(.027,.037),6)
        g.bone="root"


class Aircraft:
    def __init__(self,name):
        self.config=d=DESIGNS[name]
        self.interceptor=name=="zephyr_peel"
        self.load=list(stations(d))
        assert sum(w=="orange" for _,_,w in self.load)==LOADS["orange"]["carried"][name]
        assert sum(w=="missile" for _,_,w in self.load)==LOADS["missile"]["carried"]
        for color,value in d["palette"].items():
            DESIGN["palette"][color]=[value,.34,.373,"skin"]

    def airframe_bones(self):
        joints=tangent.airframe_bones()
        d=self.config
        for key,p,_ in self.load:
            joints[key]=("root",p)
        for index,(x,y,z,k) in enumerate(d["engines"]):
            joints[nozzle(index)]=("root",(x,y+d["nozzle_pivot"]*k,z))
        for i,(s,side) in enumerate((("L",-1),("R",1))):
            for part in ("flap","elevon"):
                x=sum(d[part])*.5
                z=interpolate(d["wings"],x)[3]
                joints[part+"_"+s]=("root",(x*side,d["hinge"],z))
            z=sum(d["rudders"][i])*.5
            x=interpolate(d["fins"],z)[1]
            joints["rudder_"+s]=("root",(x*side,d["rudder_axis"],z))
        joints["airbrake"]=("root",d["brake"])
        return joints

    def airframe(self,finish):
        if not finish:
            raise ValueError("Use the flight material library")
        d=self.config
        # Keep the flight-deck mesh name stable for the engine's atlas lookup.
        g=Mesh("Tangent.Airframe")
        hull(g,d)
        for side,s in SIDES:
            wing(g,d,side,s)
        rudders(g,d)
        if self.interceptor:
            ducts(g,d)
        else:
            pods(g,d)
        for i,engine in enumerate(d["engines"]):
            exhaust(g,i,engine)
        tangent.landing(g)
        stores(g,d)
        tangent.cockpit(g,detail)
        detail.cabin(g)
        tangent.hood(g,detail)
        detail.trim(g)
        return g


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("type",choices=("pulp_wagon","zephyr_peel"))
    parser.add_argument("--publish",action="store_true")
    parser.add_argument("--study",action="store_true")
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    plane=Aircraft(args.type)
    rig=build.aircraft(airframe=plane)
    rig["airframe"]=plane.config["name"]
    bpy.context.scene.name=plane.config["name"]
    build.publish(args.publish,args.type)
    if args.study:
        from mesh import save
        save("out/art/"+args.type+".blend")
