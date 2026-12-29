"""The Tangent. Original, short cranked-delta single with a split, canted tail."""
from math import cos, sin, pi, tau
from mathutils.bvhtree import BVHTree
from mesh import DESIGN, Mesh, V, X, Y, Z, rot, samples, signed

T = DESIGN['Tangent']
M = T['paint_repeat_m']
SIDES = [(1, "R"), (-1, "L")]


def airframe_bones():
    root = "root"
    bones = {
        root: (None, (0,0,0)),
        "airbrake": (root,(0,-1.29,.92)),
        "gear": (root,(0,0,-.53)), "gear_doors": (root,(0,0,-.68)),
        "canopy": (root,(0,.98,.61)), "nozzle": (root,(0,-5.5,0)),
        "belt": (root,(0,2.21,.8)), "stick": (root,T["stick"]),
        "throttle": (root,T["throttle"]), "pedals": (root,(0,2.84,.53))
    }
    for i, (x,y) in enumerate(((1.52, .43), (2.29,-.15), (2.98,-.99), (3.58,-1.18),
                              (4.26,-2.09), (4.92,-2.47), (1.56,-1.42), (2.28,-2.03),
                              (2.91,-2.35), (3.47,-2.54),(1.66,-2.65),(2.25,-2.77))):
        for side, s in SIDES:
            bones[f'rack_{i*2+(1 if side < 0 else 2):02d}'] = (root,(side*x,y,-.24))
    for side, s in SIDES:
        bones[f"elevon_{s}"] = (root,(side*4.05,-3.04,-.035))
        bones[f"flap_{s}"] = (root,(side*2.41,-2.95,0))
        bones[f"rudder_{s}"] = (root,(side*1.39,-4.08,1.24))
    for key, p in gauges().items():
        bones['needle_'+key] = (root,p)
    return bones


def gauges():
    return {"speed":(-.326,2.949,.813),"height":(-.183,2.949,.813),
            "heading":(.183,2.949,.813),"rpm":(.326,2.949,.813)}


def shell(g):
    """Side stripes follow the loft. The intake has a recessed tunnel and a roll at its lip."""
    stations = samples(T['sections'],3)
    n = 36
    def at(sec, a, offset=0):
        y, w, top, floor, exponent = sec
        return ((w+offset)*signed(sin(a),2/exponent),y,
                (top+floor)/2 + ((top-floor)/2+offset)*signed(cos(a),2/exponent))
    def finish(i,j):
        y = stations[i][0]
        arc = min(j, n-1-j)
        if y > 4.5:
            return "Midnight" if y < 5.78 else "Graphite"
        if y > 4.23:
            return "Tangerine" if y < 4.4 else "Butter"
        if y < -4.6:
            return "Blacksteel" if arc < 5 else "Titanium"
        if y < -4.1:
            return "Midnight"
        if arc >= 11:
            return "Pine" if arc < 14 else "Midnight"
        if arc == 10:
            return "Tangerine"
        if arc < 2 and y < 2:
            return "Pine"
        return "Porcelain"
    g.rows(finish,[[at(sec,tau*j/n) for j in range(n)] for sec in stations],
           uv=lambda j,i,p:(j*2/n,p[1]/M), caps=("Blacksteel","Graphite"))
    for i in (3,9,12,18,27,33,36,39):
        g.line("Titanium",[at(stations[i],tau*j/n,.003) for j in range(n)],.009,n=4,loop=True)
    for side, s in SIDES:
        for angle,shade in [(5,"Porcelain"), (6,"Pine"), (7,"Midnight"), (8,"Tangerine")]:
            g.rows(shade, [[at(sec,side*(angle*.145+.02*t+.025*idx),.011) for t in (-1,1)]
                    for idx,sec in enumerate(stations[9:31])], closed=False, flip=side<0)
        # Four banks of cooling gills, each with a brushed hinge lip.
        for i in range(5):
            y = -3.15 + i*.214
            g.box("Graphite",(side*.652,y,.79),(.295,.145,.051),orient=rot(Y,side*.21))
            g.box("Titanium",(side*.652,y+.056,.822),(.30,.023,.021),orient=rot(Y,side*.21))
        g.box("Titanium",(side*.732,2.08,.397),(.14,1.65,.083),bevel=.021)
        g.box("Tangerine",(side*.742,2.18,.43),(.13,1.25,.024))
        for i in range(3):
            g.box("Butter",(side*.795,1.68+i*.164,.442),(.108,.063,.012))
    # A retracted flush dorsal spoiler. Opening follows the airbrake bone.
    g.bone = "airbrake"
    g.box("Midnight",(0,-1.94,.913),(.91,1.29,.072),bevel=.034,orient=rot(X,.031))
    g.box("Tangerine",(0,-2.41,.941),(.84,.24,.026))
    for i in (-1,0,1):
        g.box("Graphite",(i*.225,-1.854,.969),(.082,.65,.032))
    g.bone = "root"
    # Single rounded trapezoid intake under the snub nose.
    def mouth(y,w,h,z):
        return [(w*signed(sin(i*tau/28),.69)*(1+.09*cos(i*tau/28)),y,
                 z+h*signed(cos(i*tau/28),.74)) for i in range(28)]
    g.rows("Pine",[mouth(.7,.73,.41,-.61),mouth(2.2,.725,.392,-.682),mouth(3.97,.57,.316,-.61)])
    g.rows("Tangerine",[mouth(3.97,.57,.316,-.61),mouth(4.075,.55,.292,-.61),
                        mouth(4.06,.50,.242,-.61)])
    g.rows("Graphite",[mouth(4.06,.50,.242,-.61),mouth(3.62,.403,.183,-.628)])
    g.poly("Shadow",list(reversed(mouth(3.63,.407,.19,-.628))))
    for i in (-1,0,1):
        g.box("Blacksteel",(i*.203,3.848,-.63),(.022,.35,.40))
    # Narrow keel and bilateral sensor housings.
    for side,s in SIDES:
        g.oval("Midnight",(side*.71,2.64,.141),(.197,.627,.185),14,8)
        g.tube("Titanium",(side*.733,2.95,.16),(side*.733,3.39,.14),(.096,.081),14)
        g.tube("Shadow",(side*.733,3.38,.14),(side*.733,3.41,.14),.064,12)


def wing(g,side,s,detail=None):
    badge=detail.badge if detail else winged_slice
    # Airfoil stations run from the centre out. Chord and taper at the crank are independent.
    raw = T["wings"]
    def section(x):
        for a,b in zip(raw,raw[1:]):
            if a[0] <= x <= b[0]+.0001:
                t = (x-a[0])/(b[0]-a[0])
                return [p+(q-p)*t for p,q in zip(a,b)]
        raise ValueError(x)
    rear_plane = lambda x: -2.95 if x < 3.25 else -3.04
    def deck(x):
        _,lead,trail,z,h=section(x)
        hinge = rear_plane(x)
        return [(side*x, y, z + t*h) for y,t in (
            (lead,.09), (lead-.10,.55), (lead-.23,.89), (.68*lead+.32*hinge,1),
            (hinge+.055,.57), (hinge+.055,-.53), (.40*lead+.60*hinge,-.65),
            (lead-.195,-.57), (lead-.052,-.31))]
    stops = [.65,1.28,1.43,1.525,1.632,2.55,3.20,3.25,3.44,3.51,4.45,4.59,4.70,4.83,5.04,5.26,5.40]
    def paint(i,j):
        x=stops[i]
        if j in (0,8):
            return "Tangerine" if x <4.71 else "Butter"
        if j == 1:
            return "Midnight" if x <4.59 else "Tangerine"
        if j == 4:
            return "Graphite"
        if x<1.43: return "Pine"
        if x<1.525: return "Butter"
        if x<1.632: return "Tangerine"
        if 3.44<=x<3.51 or 4.59<=x<4.70: return "Midnight"
        if 4.70<=x<4.83: return "Butter"
        if 4.83<=x<5.26: return "Tangerine"
        if 5.26<=x: return "Midnight"
        return "Porcelain" if j not in (6,7) else "Pine"
    wings = len(g.faces)
    g.rows(paint,[deck(x) for x in stops], caps=("Pine","Midnight"),flip=side<0, smooth=False,
           uv=lambda j,i,p:(abs(p[0])/M,p[1]/M))
    surface = BVHTree.FromPolygons(g.verts, g.faces[wings:])
    # Segmented trailing surfaces around a hard hinge with capped ends.
    for part, edge, a,b in (("flap",-2.95,1.52,3.225),("elevon",-3.04,3.268,5.31)):
        g.bone = part + "_" + s
        def trailing(x):
            _,lead,tail,z,h=section(x)
            return [(side*x,y,z+t*h) for y,t in ((edge, .48),(edge-.083,.55),
                    (tail,.15),(tail,-.16),(edge-.083,-.43),(edge,-.36))]
        xs = [a,a+.12,b-.18,b]
        g.rows(lambda i,j: "Graphite" if j in (2,5) else "Tangerine" if i==2 else
               "Pine" if part=="flap" else "Midnight",[trailing(x) for x in xs], smooth=False,
               caps=("Graphite","Graphite"),flip=side<0,uv=lambda j,i,p:(p[0]/M,p[1]/M))
        g.bone = "root"
        for x in (a+.22,b-.22):
            z = section(x)[3]
            g.tube("Titanium",(side*x-.11,edge,z),(side*x+.11,edge,z), .046)
    # Reading lights in the dog-ear tips.
    g.oval("Starboard" if side>0 else "Port",(5.35*side,-2.20,.003),(.053,.174,.054),10,6)
    # An orange segment on the port wing, the painted flight number on starboard.
    start = len(g.verts)
    if side < 0:
        badge(g,V((-2.657,-1.49,.188)),X,Y,.516)
    else:
        g.label("Midnight",T["wing_number"],(2.667,-1.55,.174),1.06,X,(0,1,.03))
        for i in range(4):
            c=V((2.433+i*.144,-2.072,.176))
            g.poly("Tangerine",[c+rot(Z,-.48)@V((x,y,0)) for x,y in
                                ((-.0415,-.068),(.0415,-.068),(.0415,.068),(-.0415,.068))])
    project(g,start,surface,Z,detail)
    # Fin-roots carry a pronounced three-axis dogleg so their silhouettes differ from the main wing.
    g.oval("Pine",(side*1.07,-3.15,.275),(.55,2.154,.39),16,10,power=.87)
    g.oval("Porcelain",(side*1.07,-3.47,.466),(.38,1.61,.265),14,9,power=.84)
    def vertical(z,front,rear,width):
        cx = 1.015 + .301*z
        return [(side*(cx+u*width),y,z) for u,y in
                ((0,front),(-.59,front-.09),(-1,front-.255),(-.82,rear),(.82,rear),(1,front-.255),(.59,front-.09))]
    fin = [(.338,-1.64,-4.053,.178),(.74,-2.15,-4.115,.15),(1.68,-2.90,-4.219,.112),
           (1.89,-3.088,-4.235,.095),(2.00,-3.185,-4.26,.089),(2.31,-3.422,-4.31,.076),
           (2.40,-3.53,-4.324,.061)]
    fin_faces = len(g.faces)
    g.rows(lambda i,j: "Tangerine" if i==4 or j==0 else "Butter" if i==3 else
           "Midnight" if i in (0,5) else "Pine", [vertical(*row) for row in fin],
           caps=("Pine","Titanium"),smooth=False, flip=side<0,uv=lambda j,i,p:(p[1]/M,p[2]/M))
    surface = BVHTree.FromPolygons(g.verts,g.faces[fin_faces:])
    for sideface in [-1,1]:
        start = len(g.verts)
        normal = V((sideface,0,-sideface*side*.301)).normalized()
        up = V((side*.301,0,1)).normalized()
        center = V((side*1.45+sideface*.131,-3.62,1.424))
        badge(g,center,sideface*Y,up,.265)
        project(g,start,surface,normal,detail)
    g.bone="rudder_"+s
    g.rows(lambda i,j: "Tangerine" if i==2 else "Midnight",
           [vertical(z,rear-.04,rear-.54+.07*z,w*.62) for z,_,rear,w in [fin[i] for i in (0,2,4,6)]],
           caps=("Titanium","Midnight"),flip=side<0,smooth=False)
    g.bone="root"
    # Stub stabilizers bracket a single exhaust.
    g.rows(lambda i,j:"Tangerine" if i==2 else "Midnight" if j in (0,3) else "Porcelain",
           [[(side*x,y,.054+t*h) for y,t in ((lead,0),(lead-.18,.73),(trail,.12),(trail,-.1),(lead-.18,-.64))]
            for x,lead,trail,h in ((.74,-3.71,-5.24,.17),(1.73,-3.82,-5.27,.1),
                                    (2.42,-4.25,-5.21,.056),(2.71,-4.48,-5.14,.05))],
           caps=("Titanium","Tangerine"),flip=side<0,smooth=False,uv=lambda j,i,p:(p[0]/M,p[1]/M))


def project(g, start, surface, outward, detail=None):
    # Decals ride a few millimetres above the exact triangulated surface.
    base=V(g.verts[start])
    for i in range(start,len(g.verts)):
        p=V(g.verts[i])
        pos,_,_,_=surface.ray_cast(p+outward,-outward,2.0)
        if pos is not None:
            h=detail.F['skin_offset_m'] if detail else .004+.20*(p-base).dot(outward)
            g.verts[i]=tuple(pos+outward*max(.001,h))


def winged_slice(g,center,u,v,r):
    """Our decal is a pair of racing ribbons behind a fan of five citrus segments."""
    normal = u.cross(v).normalized()
    def stamp(mat, points, z):
        g.poly(mat,[center + r*(u*x+v*y+normal*z) for x,y in points])
    for i in (-1,1):
        for j in (0,1):
            a = .28-.26*j
            strip = [(.50,a-.18),(1.06,a-.076),(1.28,a+.16),(.53,a+.058)]
            stamp("Butter",[(i*x,y) for x,y in (strip if i>0 else reversed(strip))],0)
    def point(angle, radius):
        return (radius*cos(angle), radius*sin(angle)+.29)
    stamp("Midnight",[point(pi+pi*i/28,.865) for i in range(29)],.001)
    stamp("Butter",[point(pi+pi*i/28,.784) for i in range(29)],.009)
    for i in range(5):
        a = pi + i*pi/5+.065
        b = pi + (i+1)*pi/5-.065
        stamp("Tangerine",[point(a,.129),point(a,.64),point((a+b)/2,.676),point(b,.64),point(b,.129)],.018)


def exhaust(g):
    def section(y,r):
        return [(sin(j*tau/40)*r,y,cos(j*tau/40)*r) for j in range(40)]
    sections = [(-5.95,.49),(-5.44,.54),(-5.44,.60),(-5.66,.687),(-5.75,.702)]
    g.rows(lambda i,j: "Midnight" if i==0 else "Titanium" if i==3 else "Blacksteel",
           [section(y,r) for y,r in sections],flip=True)
    g.bone="nozzle"
    for j in range(20):
        angle = j*tau/20
        rows = []
        for y,r in ((-6.2,.558),(-5.813,.67),(-5.69,.692)):
            rows.append([(sin(angle+a)*r,y,cos(angle+a)*r) for a in (-.145,.145)])
        g.rows("Blacksteel" if j%2 else "Titanium",rows,closed=False,smooth=False)
    g.tube("Graphite",(0,-6.182,0),(0,-5.71,0),(.546,.59),n=40,caps=False)
    g.ring("Titanium",(0,-6.18,0),Y,.536,.024,36,5)
    g.bone="root"
    g.tube("Blacksteel",(0,-5.935,0),(0,-5.84,0),.526,n=32)
    g.ring("Incandescent",(0,-5.957,0),Y,.397,.038,32,6)
    g.ring("Copper",(0,-5.959,0),Y,.303,.021,32,5)
    for j in range(12):
        w = V((cos(tau*j/12),0,sin(tau*j/12)))
        g.tube("Copper",V((0,-5.972,0))+w*.167,V((0,-5.972,0))+w*.369,.013,5)
    g.tube("Titanium",(0,-6.151,0),(0,-5.92,0),(.118,.195),n=22)
    g.tube("Graphite",(0,-6.163,0),(0,-6.112,0),.096,n=14)


def landing(g):
    g.bone = "gear"
    # Nose and mains have separate oleos, torque links and exposed calipers.
    for x,y,r in ((0,T['wheel_y'][0],T['wheel_radius'][0]),
                  (1.1,T['wheel_y'][1],T['wheel_radius'][1]),
                  (-1.1,T['wheel_y'][1],T['wheel_radius'][1])):
        p = V((x,y,T['gear_ground']+r))
        w = .093 if x == 0 else .132
        inner = (1 if x<0 else -1)
        q = p+X*inner*w
        b = V((q.x*.85,q.y-.13,-.41))
        g.tube("Rubber",p-X*w*.75,p+X*w*.75,.92*r,20)
        g.ring("Rubber",p,X,r*.751,r*.249,20,8)
        for side,s in SIDES:
            g.tube("Titanium",p+X*(side*w*.75),p+X*(side*w*.88),.593*r,18)
            g.ring("Graphite",p+X*(side*w*.93),X,r*.398,r*.082,12,5)
            g.tube("Chrome",p+X*(side*.83*w),p+X*(side*1.148*w),.216*r,10)
        g.tube("Titanium",q,b,.049)
        g.tube("Chrome",q,q.lerp(b,.54),.066)
        g.tube("Porcelain",q.lerp(b,.44),b,(.083,.11))
        g.tube("Titanium",q.lerp(b,.38),q.lerp(b,.46),.092)
        brace = b-Y*.51+Z*.159
        g.tube("Titanium",q.lerp(b,.294),brace,.038)
        g.tube("Porcelain",q.lerp(b,.53),brace,.066)
        g.box("Tangerine",q.lerp(b,.67),(.219,.216,.051))
        g.bone = "gear_doors"
        g.box("Midnight",(q.x*.91,q.y-.25,-.641),(.484,.959,.09),bevel=.044)
        g.box("Porcelain",(q.x*.91,q.y-.25,-.704),(.448,.936,.061),bevel=.019)
        g.bone = "gear"
    g.bone="root"


def stores(g):
    for side,s in SIDES:
        ij = (1 if side>0 else 0)
        for pair,(x,y) in enumerate([(1.52,.43),(2.29,-.15),(2.98,-.99),(3.58,-1.18),(4.26,-2.09),(4.92,-2.47)]):
            g.bone = f"rack_{pair*2+ij+1:02d}"
            p = V((side*x,y,-.31))
            g.box("Blacksteel",p+Z*.123,(.123,.71,.314),bevel=.036)
            if pair<4:
                g.oval("Orange",p-Z*.177,(.3,.3,.3),12,8)
                g.tube("Leaf",p-Z*.03+Y*.22,p-Z*.04+Y*.265,.066,6)
            else:
                a = p-Y*.75-Z*.151
                g.tube("Tangerine",a,a+Y*1.57,(.141,.045),14)
                g.tube("Orange",a+Y*1.57,a+Y*1.74,(.047,.008),14)
                g.tube("Butter",a+Y*.193,a+Y*.288,(.139,.131),14)
                g.tube("Titanium",a-Y*.079,a,(.102,.145),14)
                for k in range(4):
                    axis = X*cos(k*pi*.5)+Z*sin(k*pi*.5)
                    g.box("Leaf",a+axis*.126,(.039,.424,.186),orient=rot(Y,pi/2-k*pi/2))
                    p0 = a+axis*.242
                    g.tube("Leaf",p0-Y*.193,p0+Y*.125,(.027,.037),6)
    g.bone="root"


def hood(g,detail=None):
    # A double-curvature, single tinted skin. The opaque frame has a separate inside edge.
    curves = samples(T["canopy"], 2)
    def arch(values,t,expand=0):
        y,w,low,high=values
        return V(((w+expand)*sin(t),y,low+(high-low+expand)*cos(t)))
    g.bone="canopy"
    count=detail.F["canopy"]["segments"] if detail else 24
    rows = [[arch(sec,pi*(i/count-.5)) for i in range(count+1)] for sec in curves]
    g.rows("Canopy", rows, closed=False)
    for end in (0,-1):
        g.poly("Midnight",rows[end],flip=end==0)
    for x in (0,4,13,20,22):
        # The tiny nose arch has a smaller radius of curvature than the overhead bow.
        width=.0197 if detail and x==22 else .031 if x==13 else .043
        reveal=.014 if detail and x==22 else .030
        bead=.0084 if detail and x==22 else .009 if x==13 else .018
        g.line("Graphite",rows[x],width,n=8)
        g.line("Titanium",[arch(curves[x],pi*(i/count-.5),reveal) for i in range(count+1)],bead,n=6)
    for side,s in SIDES:
        g.line("Midnight",[arch(sec,side*1.522) for sec in curves],.065,n=10)
        g.line("Titanium",[arch(sec,side*1.455) for sec in curves],.018,n=6)
        # Pilot and servicing crews can see the fasteners from opposite sides.
        for sec in curves[1:-1:2]:
            a = arch(sec,side*1.501)
            g.tube("Titanium",a+side*X*.040,a+side*X*.072,.016,6)
            g.tube("Chrome",a-side*X*.040,a-side*X*.072,.016,6)
    if detail:
        detail.canopy(g,curves,arch)
    g.bone="root"


def coaming(g,detail=None):
    """Pressed ventilation slots, sunshade, captive screws and a dim annunciator row."""
    g.box("Cabin",(0,3.057,.975),(.932,.337,.039),bevel=.018)
    g.box("Harness",(0,2.858,.979),(.967,.052,.037),bevel=.018)
    g.box("Radar",(0,2.827,.953),(.202,.022,.058),bevel=.009)
    for i in range(6):
        p=V(((i-2.5)*.031,2.812,.949))
        g.box("Blacksteel",p,(.027,.01,.024))
        g.box("Trim legend" if i==1 else "Dial legend" if i in (2,3) else "Gauge face",
              p-Y*.007,(.021,.006,.013))
    # Shallow daylight shield between two fabric-covered demister vents.
    p=V((0,3.013,1.002))
    g.box("Graphite",p,(.209,.191,.043),bevel=.016)
    g.box("Midnight",p+Z*.023,(.171,.148,.019),bevel=.007)
    g.box("Shadow",p+Z*.033,(.155,.124,.012),bevel=.004)
    g.tube("Titanium",p+Z*.037,p+Z*.041,.047,20)
    g.tube("Radar",p+Z*.042,p+Z*.045,.041,20)
    if detail:
        detail.place(g,-1,5,p,"xy")
    g.ring("Trim legend",p+Z*.046,Z,.031,.00142,22,4)
    for sign in (-1,1):
        q=V((.273*sign,3.105,.996))
        g.box("Graphite",q,(.294,.145,.022),bevel=.008)
        g.box("Shadow",q+Z*.014,(.275,.117,.011),bevel=.004)
        for k in range(11):
            x=(k-5)*.023
            g.box("Blacksteel",q+V((x,0,.022)),(.009,.114,.013),orient=rot(Y,.31*sign))
        g.box("Harness",(.279*sign,2.944,.994),(.32,.101,.013),bevel=.005)
        for k in range(12):
            x=(.151+k*.022)*sign
            g.box("Kapok",(x,2.908,1.001),(.011,.0016,.002))
        # A fitted placard on the passenger side of the glare shield.
        q=V((.253*sign,2.946,1.005))
        g.box("Blacksteel",q,(.121,.052,.009),bevel=.004)
        g.label("Dial legend","PORT" if sign<0 else "STBD",q+Z*.005,.079,X,Y)
        for x in (.153,.405):
            q=V((x*sign,2.948,1.002))
            g.tube("Titanium",q-Z*.003,q+Z*.003,.009,9)
            g.box("Shadow",q+Z*.004,(.012,.002,.0015),orient=rot(Z,.76*sign))
        for k in range(3):
            x=(.174+.091*k)*sign
            g.box("Blacksteel",(x,2.824,.944),(.079,.023,.037),bevel=.006)
            g.box("Gauge face",(x,2.81,.945),(.061,.008,.023))
            for j in range(5):
                g.box("Trim legend" if j==4 else "Dial legend" if j<=k else "Midnight",
                      (x+.0095*(j-2),2.804,.945),(.005,.003,.013))
        for y in (2.892,3.106,3.192):
            g.tube("Graphite",(.467*sign,y,.971),(.467*sign,y,.999),.012,10)
            g.tube("Titanium",(.467*sign,y,.998),(.467*sign,y,1.002),.007,8)
        # Raised cable conduit beside the lower instrument tray.
        g.line("Harness",[(.441*sign,2.885,.649),(.421*sign,2.73,.787),
                          (.492*sign,2.756,.909),(.518*sign,2.954,.841)],.011,7,steps=3)


def cockpit(g,detail=None):
    # The cockpit is inset between the chin inlet and turtleback.
    g.box("Graphite",(0,2.344,.468),(1.29,1.933,.089),bevel=.042)
    g.box("Graphite",(0,1.858,.839),(.81,.21,.93),bevel=.092,orient=rot(X,.103))
    g.box("Leather",(0,1.951,.854),(.687,.18,.78),bevel=.084,orient=rot(X,.103))
    g.box("Leather",(0,2.221,.514),(.684,.662,.112),bevel=.032)
    for side,s in SIDES:
        g.line("Blacksteel",[(.356*side,1.75,.523),(.357*side,1.908,1.186),
                            (.258*side,1.877,1.301)],.036,n=8)
        g.box("Cabin",(.498*side,2.418,.565),(.22,1.12,.217),bevel=.026)
        g.box("Shadow",(.498*side,2.464,.683),(.191,.908,.016))
        for i in range(7):
            for j in range(2):
                c = V((side*(.463+.072*j),2.133+.115*i,.702))
                g.box("Titanium",c,(.04,.044,.027))
                g.box("Phosphor" if i in (0,5) else "Tangerine" if j else "Graphite", c+Z*.019,(.036,.031,.014))
        g.box("Graphite",(.445*side,2.801,.813),(.141,.292,.246),bevel=.045)
        g.line("Midnight",[(-.243*side,1.822,1.19),(-.285*side,1.79,1.342),
                            (-.116*side,1.779,1.396), (0,1.788,1.31)],.024,n=6)
        g.bone = "pedals"
        g.box("Graphite",(.141*side,2.802,.60),(.153,.05,.112))
        g.bone = "root"
    g.box("Cabin",(0,3.145,.729),(.988,.361,.415),bevel=.059)
    g.box("Graphite",(0,3.058,.932),(1.048,.468,.104),bevel=.047)
    g.box("Cabin",(0,2.957,.808),(.893,.026,.201),bevel=.01)
    coaming(g,detail)
    # Analog gauges with a separate simulated needle per dial.
    for i,(name,p) in enumerate(gauges().items()):
        p=V(p)
        g.tube("Titanium",p,p-Y*.016,.065,24)
        g.tube("Gauge face",p-Y*.014,p-Y*.021,.055,24)
        if detail:
            detail.place(g,-1,i,p)
        g.ring("Blacksteel",p-Y*.017,Y,.059,.006,24,6)
        g.ring("Chrome",p-Y*.022,Y,.055,.0015,24,5)
        title=("KTS","ALT","HDG","RPM")[i]
        if detail:
            label=p-Y*.012-Z*.077
            g.box("Blacksteel",label,(.084,.014,.023),bevel=.004)
            g.label("Dial legend",title,label-Y*.008,.049)
        else:
            g.label("Dial legend",title,p-Y*.0224-Z*.019,.034)
        for dx,dz in ((1,1),(-1,1),(1,-1),(-1,-1)):
            c=p+V((dx*.055,-.012,dz*.054))
            g.tube("Titanium",c+Y*.008,c-Y*.009,.0051,7)
            g.box("Graphite",c-Y*.0096,(.007,.0013,.0016),orient=rot(Y,.49*dz))
        for k in range(0 if detail else 12):
            a = k*pi/6
            r = X*sin(a)+Z*cos(a)
            g.box("Dial legend" if k%3 else "Trim legend",p+r*.046-Y*.023,(.003,.003,.008 if k%3 else .013),
                  orient=rot(Y,a))
        for k in range(0 if detail else 12):
            a=(k+.5)*pi/6
            r=X*sin(a)+Z*cos(a)
            g.box("Dial legend",p+r*.048-Y*.023,(.0015,.003,.004),orient=rot(Y,a))
        g.bone="needle_"+name
        g.box("Phosphor",p-Y*.026+Z*.019,(.004,.004,.041))
        g.bone="root"
        g.tube("Titanium",p-Y*.027,p-Y*.029,.008,8)
    # Compact radar glass with two etched rings, central cross and a bearing.
    c = V((0,2.918,.812))
    g.box("Cabin", c, (.208,.092,.195),bevel=.012)
    g.box("Radar",c-Y*.049,(.181,.013,.157))
    if detail:
        detail.place(g,-3,4,c)
    for sign in (-1,1):
        for k in range(4):
            g.box("Trim legend" if k==2 else "Gauge face",
                  c+V((.095*sign,-.056,k*.037-.056)),(.012,.017,.021))
        g.box("Titanium",c+V((.039*sign,-.054,-.088)),(.077,.009,.005))
    for radius in (.033,.064):
        g.ring("Phosphor",c-Y*.056,Y,radius,.0012,24,4)
    for d in (X,Z):
        g.tube("Phosphor",c-Y*.056-d*.071,c-Y*.056+d*.071,.0008,4)
    g.tube("Phosphor",c-Y*.058,c-Y*.058 + X*.046+Z*.041,.0017,4)
    g.bone = "stick"
    g.tube("Blacksteel",T["stick"],(.26,2.584,.748),.023)
    g.box("Graphite",(.26,2.586,.78),(.079,.081,.113),bevel=.017)
    g.tube("Port",(.26,2.579,.842),(.26,2.579,.857),.017,9)
    g.bone = "throttle"
    g.tube("Patina",T['throttle'],(-.308,2.547,.773),.036,10)
    g.box("Leather",(-.304,2.549,.768),(.147,.079,.083),bevel=.021)
    g.bone = "root"


def airframe(detail=None):
    g=Mesh("Tangent.Airframe")
    shell(g)
    for side,s in SIDES:
        wing(g,side,s,detail)
    exhaust(g)
    if detail:
        detail.tail(g)
    landing(g)
    stores(g)
    cockpit(g,detail)
    if detail:
        detail.cabin(g)
    hood(g,detail)
    if detail:
        detail.trim(g)
    return g
