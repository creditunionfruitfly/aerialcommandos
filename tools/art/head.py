"""A shared capybara head cage, eye rims, muzzle, expression library and helmet."""
from materials import face_finish
from math import sin, cos, pi, exp, sqrt, tau, atan2
from random import Random
import json

import bpy
import numpy as np
from mathutils import Matrix

from mesh import DESIGN, ROOT, Mesh, V, X,Y,Z, hermite, samples, rot, signed
from tangent import SIDES, winged_slice

H = json.loads((ROOT/"data/art/head.json").read_text())


def head_bones(offset, scale=1):
    h=V(offset)
    poses={"head":("neck",h), "jaw":("head",h+scale*V(H["jaw"]))}
    for side,s in SIDES:
        for key,point in (("eye",H["eye"]),("ear",H["ear"]),("cheek",(.129,.162,-.033))):
            poses[f"{key}_{s}"]=("head",h+V((side*point[0],point[1],point[2]))*scale)
    return poses


def surface(t,a,lower=False,flight=False):
    """Catmull-Rom profiles with recessed sockets, rising brow and cleft muzzle."""
    y,w,z0,z1,e = hermite(H["chin" if lower else "skull"],t)
    x = w*signed(sin(a),2/e)
    z = (z0+z1)/2 + (z0-z1)/2*signed(cos(a),2/e)
    if not lower:
        def ridge(centre,depth,width,height):
            return exp(-((y-centre)/width)**2 - ((z-depth)/height)**2)
        ax=abs(x)
        socket = ridge(.093,.080,.042,.021) * min(1,ax*8)
        brow = ridge(.084,.105,.054,.018)
        cheek = ridge(.085,-.02,.09,.061)
        whiskers = ridge(.249,-.021,.043,.047)
        x *= 1-.10*socket+.068*brow+.054*cheek+.038*whiskers
        z += .007*brow-.006*socket-.006*whiskers
        if y>.21:
            y -= (H["flight"]["cleft"] if flight else .009)*exp(-(ax/.012)**2-((z+.034)/.045)**2)*((y-.21)/.112)**2
    elif flight:
        x*=H["flight"]["jaw_width"]
        z+=H["flight"]["jaw_rise"]*min(1,max(0,(y-.04)/.103))
        # A raised cheek beside each hinge keeps the lip seated at full gape.
        centre,spread,height=H["flight"]["jaw_fold"]
        outside=min(1,abs(x)/.078)
        plane=max(0,min(1,(z+.141)/.067))
        z+=height*exp(-((y-centre)/spread)**2)*outside*plane
    return V((x,y,z))


def socket_uv(j,i,point):
    """Project the lid seam onto the same painted orbit as the skull."""
    lo,hi=0.,1.
    for _ in range(14):
        t=(lo+hi)*.5
        y,width,top,bottom,power=hermite(H["skull"],t)
        if y<point.y:
            lo=t
        else:
            hi=t
    a=signed(point.x/width,power*.5)
    b=signed((2*point.z-top-bottom)/(top-bottom),power*.5)
    return ((atan2(a,b)/tau)%1,t)


def face(character="Commando", helmet=False, dense=False, flight_cage=False):
    g=Mesh("Capybara.Face","head")
    patches = {}
    pilot = H["pilot"] if helmet and not dense else None
    pelt = face_finish(character,dense,pilot)
    coat = "Tanned" if character=="Marmalade" else "Ginger"
    flight=(helmet or flight_cage) and not dense
    n = 48 if dense else H["flight"]["sections"]
    for lower,key in [(False,"skull"),(True,"chin")]:
        rows = (len(H[key])-1)*(5 if dense else H["flight"]["stations"])
        g.bone = "jaw" if lower else "head"
        first = len(g.verts)
        def surface_mat(i,j):
            edge = min(j,n-1-j)/n
            if lower:
                if flight: return "Flyaway" if edge>.105 else "Scruff"
                return "Biscuit" if edge>.16 else "Tanned"
            return pelt
        g.rows(surface_mat, [[surface(i/rows,j*tau/n,lower,flight) for j in range(n)]
                           for i in range(rows+1)],caps=(coat,"Ginger" if lower else "Tanned"))
        patches[key]=(first,len(g.verts))

    # Soft palate, lower lip and a separate tongue, so an open jaw reads even in profile.
    g.bone="jaw"
    if flight:
        # Carry the lower gums with the jaw and its expressions, with a
        # shallow hollow for the tongue. The upper palate stays with the head.
        first=len(g.verts)
        g.oval("Lid",(0,.196,-.057),(.091,.079,.019),16,6)
        patches["floor"]=(first,len(g.verts))
    else:
        g.oval("Lid",(0,.198,-.075),(.099,.09,.018),18,7)
    first = len(g.verts)
    if flight:
        g.oval("Tongue",(0,.195,-.045),(.062,.06,.014),16,7,
               deform=lambda x,y,z:(x,y,z-.313*x*x-.139*exp(-(x/.18)**2)))
    else:
        g.oval("Tongue",(0,.217,-.060),(.074,.082,.015),16,7)
    patches["tongue"]=(first,len(g.verts))
    first=len(g.verts)
    g.bone="head"
    if flight:
        stage,radius,width=H["flight"]["gum"]
        g.oval("Lid",(0,stage,-.082),(width,radius,.058),18,8,power=.873)
        g.oval("Lid",(0,.203,-.052),(.089,.075,.023),18,7,
               deform=lambda x,y,z:(x,y,z-.251*x*x-.124*y))
    else:
        g.oval("Lid",(0,.197,-.07),(.098,.09,.015),16,6)
    for side,s in SIDES:
        g.box("Teeth",(side*.013,.28,-.058),(.023,.016,.033),
              bevel=.005, orient=rot(X,-.19))
    patches["palate"]=(first,len(g.verts))
    for side,s in SIDES:
        g.bone="head"
        # Compressed, moist nostrils near the top of the long blunt snout.
        first=len(g.verts)
        folds=[]
        stations=[(1.52,-.004),(1.32,.002),(1.11,.006),(.94,.0084),(.788,.007),
                  (.611,.003),(.42,.001),(.145,.0013),(.006,.0014)]
        if flight:
            stations=[(1.83,-.0041),(1.54,.0007),(1.235,.0038),(.988,.0056),(.776,.0061),
                      (.621,.0034),(.47,.0007),(.246,.0009),(.012,.0011)]
        count=32 if dense else 22
        for radius,lift in stations:
            ring=[]
            for j in range(count):
                u=cos(tau*j/count)*radius
                v=sin(tau*j/count)*radius*(1-.23*u)-.087*u*u
                t=.863-.030*u+.023*v
                a=side*(.707+.221*u+.114*v)
                if flight:
                    v=sin(tau*j/count)*radius*(1-.199*u)-.112*u*u
                    t=.863-.0304*u+.0134*v
                    a=side*(.723+.226*u+.119*v+.046*u*u)
                centre=surface(t,a,flight=flight)
                normal=(surface(t,a+.001,flight=flight)-centre).cross(surface(t+.001,a,flight=flight)-centre).normalized()
                ring.append(centre+normal*lift*(1+.226*v if flight else 1))
            folds.append(ring)
        def lining(i,j):
            return "Nose" if i<3 else ("Lid" if i<5 else "Shadow")
        g.rows(lining,folds,flip=side<0,caps=(None,"Shadow"))
        patches["nostril_"+s]=(first,len(g.verts))

        # High lateral dark eyes. The eyelid border runs from the inside corner out.
        eye=V(H["eye"])
        eye.x*=side
        out=V((side*.797,.49,.30)).normalized()
        across=V((side*.49,-.797,0)).normalized()
        up=V((-out.z*side,-out.z*.6,.95)).normalized()
        up=out.cross(across)*(-side)
        first=len(g.verts)
        g.bone="eye_"+s
        orient=Matrix((across*side,out,up)).transposed().to_quaternion()
        g.oval("Obsidian",eye,(.031 if flight else .035,.020,.019),18,9,orient=orient)
        # The Zephyr's paint chart already has a completely different Iris.
        g.oval("PilotIris" if pilot else "Iris",eye+out*.015,
               pilot["iris_radii"] if pilot else (.017,.006,.013),14,8,orient=orient)
        g.oval("Obsidian",eye+out*.019,(.011,.004,.010),14,6,orient=orient)
        g.oval("Glint",eye+out*.022+up*.003-across*.006,
               pilot["glint_radii"] if pilot else (.0027,.0014,.0018),8,4,orient=orient)
        patches["eye_"+s]=(first,len(g.verts))
        g.bone="head"
        for sign, name in ((1,"upper"),(-1,"lower")):
            first=len(g.verts)
            rim=[]
            sleeve=[]
            segments=18 if dense else 14
            for i in range(segments+1):
                c = 2*i/segments-1
                w = sqrt(max(0,1-c*c))
                dz = sign*w*(.012 if sign>0 else .014)
                p=eye+across*(.033*c)+out*(.0205*w)+up*(dz-.003*c)
                rim.append(p)
                sleeve.append([p,p+out*.002+up*(sign*.006),
                               p-out*(.016*w+.005)+up*(sign*(.028*w+.006)),
                               p-out*(.043*w+.009)+up*(sign*(.039*w+.009))])
                if flight:
                    # The sleeve tapers into the skull and meets the opposing
                    # sleeve on both sides of the cornea, with no loose flap.
                    for j,(wide,high,rise) in enumerate(((0,0,0),(.003,-.006,-.001),
                                                          (.013,-.006,-.001),(.021,-.009,-.014))):
                        sleeve[-1][j]+=across*(c**3*wide)+up*sign*(c**4*high)+out*(c**2*rise)
            g.rows(lambda i,j:"Lid" if j==0 else (pelt if flight else coat),
                   sleeve,closed=False,flip=(side*sign)<0,uv=socket_uv if flight else None)
            g.line("Lid",rim,[.0018+.0019*sin(pi*i/segments) for i in range(segments+1)],n=6)
            patches[name+"_"+s]=(first,len(g.verts))
        first=len(g.verts)
        if not helmet:
            # Rounded upper ears have a scooped outer rim and two fleshy ridges.
            g.bone="ear_"+s
            p=V((.146*side,-.091,.14))
            q=rot(Z,-side*.71)@rot(Y,.35*side)
            g.oval("Scruff" if flight else "Soot",p,(.043,.023,.054),18,10,orient=q)
            g.oval("Leather",p+q@V((0,.017,.002)),(.031,.009,.041),16,9,orient=q)
            rim=[p+q@V((.036*cos(tau*j/24),.017,.045*sin(tau*j/24))) for j in range(24)]
            g.line("Scruff" if flight else "Tanned",rim,.004 if flight else .005,n=6,loop=True)
            g.line("Tanned",[p+q@V((x,.025,z)) for x,z in ((-.019,-.018),(.011,-.012),(.019,.002))],.004,6,steps=3)
        if pilot:
            # A folded tip peeks out of the pad. Its lower edge stays tucked
            # under the cup when the ear joint flicks during the silent hold.
            g.bone="ear_"+s
            outer=V(pilot["ear_center"])
            outer.x*=side
            fold=V(pilot["ear_fold"])
            fold.x*=side
            tilt=rot(Z,-side*pilot["ear_flare_rad"])
            g.oval("Tanned",outer,pilot["ear_outer"],12,6,orient=tilt)
            g.oval("Lid",outer+tilt@fold,pilot["ear_inner"],10,5,orient=tilt)
        patches["ear_"+s]=(first,len(g.verts))
        g.bone="cheek_"+s
        first=len(g.verts)
        # Each whisker starts in a follicle and tapers past the outer cheek.
        rng=Random(DESIGN['seed']+side)
        for j in range(21 if dense else H["flight"]["whiskers"]):
            if pilot:
                # Anchor both ends of the arc to the same comb direction.
                # A continuous taper survives the close-up at web resolution.
                t,angle,x,y,z=pilot["whiskers"][j]
                p=surface(t,side*angle,flight=True)-X*(side*pilot["whisker_root"])
                bow=V(pilot["whisker_bow"])
                bow.x*=side
                end=p+V((side*x,y,z))
                g.line("Ginger" if j%2 else "Tanned",[p,p.lerp(end,.5)+bow,end],
                       pilot["whisker_radii"],6,steps=3,caps=True)
                continue
            t=.615+.194*rng.random()
            a=side*(1.422+.71*rng.random())
            p=surface(t,a,flight=flight)
            end=p+V((side*rng.uniform(.062,.125),rng.uniform(.058,.134),rng.uniform(-.074,.046)))
            mid=p.lerp(end,.46)+V((side*.008,.016,.006))
            if flight:
                g.line("Kapok" if j%3 else "Tanned",[p,mid,end],
                       [.00087,.00061,H["flight"]["tip_radius"]],6,steps=3,caps=True)
            else:
                g.line("Butter" if j%3 else "Tanned",[p,mid,end],[.00069,.00041,.00007],5,steps=4,caps=False)
            if dense:
                g.oval("Soot",p,(.0011,.0013,.0011),6,4)
        patches["whiskers_"+s]=(first,len(g.verts))
    # A single rounded dewlap deforms with the four travelling gulp keys.
    g.bone="head"
    first=len(g.verts)
    shade="Rush" if character=="Commando" else "Scruff"
    g.oval(shade if flight else "Biscuit",(0,.006,-.157),(.145,.142,.133),24,18)
    patches["throat"]=(first,len(g.verts))
    return g, patches


def controls(ob, parts, reference, offset, scale=1):
    """The same 72 semantic keys drive both bodies. The neutral muzzle is at rest."""
    xyz=np.array(reference)
    x,y,z=xyz.T
    n = len(xyz)
    def region(*names):
        m = np.zeros(n)
        for key in names:
            lo,hi=parts[key]
            m[lo:hi]=1
        return m
    flight="floor" in parts
    chin=region("chin","tongue","floor") if flight else region("chin","tongue")
    skull=region("skull")
    upper=region("skull","palate","nostril_L","nostril_R","whiskers_L","whiskers_R")
    mouth=upper+chin
    tongue=region("tongue")
    mask=np.clip((y-.084)/.20,0,1)
    lower=chin*mask
    if flight:
        start,width=H["flight"]["hinge_mask"]
        t=np.clip((y-start)/width,0,1)
        lower=chin*t*t*(3-2*t)
    lip=mask*upper*np.clip((.095-z)/.134,0,1)
    # Inflating the cheeks stretches the skin and its whiskers. Leave the
    # teeth, tongue and roof of the mouth seated inside the moving cheeks.
    pads=mouth-region("floor","tongue","palate") if flight else mouth
    puffy=pads*np.exp(-((y-.145)/.12)**2-((z+.022)/.095)**2)
    corner=pads*np.exp(-((y-.192)/.078)**2-((z+.066)/.068)**2)
    bridge=region('nostril_L','nostril_R')+skull*np.clip((y-.202)*11,0,1)
    sign=np.tanh(x/.021)
    ob.shape_key_add(name="Basis")
    def store(name, dx=0, dy=0, dz=0):
        delta=np.stack(np.broadcast_arrays(np.zeros(n)+dx,np.zeros(n)+dy,np.zeros(n)+dz),axis=1)
        if flight:
            # Use the displacement of the follicle along the entire bristle.
            # A spatial cheek mask would otherwise fold a whisker into a loop.
            for key in ("whiskers_L","whiskers_R"):
                lo,hi=parts[key]
                strands=delta[lo:hi].reshape(H["flight"]["whiskers"],-1,3)
                strands[:]=np.mean(strands[:,:6],axis=1,keepdims=True)
        shaped=((xyz+delta)*scale+np.array(offset)).astype(np.float32)
        key=ob.shape_key_add(name=name, from_mix=False)
        key.value = 0
        key.data.foreach_set('co',shaped.ravel())

    for name in H['face']:
        side=-1 if name.endswith("Left") else 1
        s="L" if side<0 else "R"
        local=np.maximum(0,sign*side)
        pupil=region("eye_"+s)
        top=region("upper_"+s)
        bottom=region("lower_"+s)
        lids=top+bottom
        pad=skull*local*np.exp(-((y-.09)/.061)**2-((z-.098)/.041)**2)
        if name.startswith("eyeBlink"):
            store(name,dx=-side*.021*pupil,dz=-.011*top+.011*bottom)
        elif name.startswith("eyeSquint"):
            store(name,dx=-side*.006*pupil,dz=.007*bottom-.004*top+.003*pad)
        elif name.startswith("eyeWide"):
            store(name,dx=side*.002*pupil,dz=-.004*bottom+.010*top+.009*pad)
        elif name.startswith("eyeLook"):
            horizontal=("Out" in name)-("In" in name)
            dz=.006*(("Up" in name)-("Down" in name))
            store(name,dx=.003*side*horizontal*pupil,dy=-.005*horizontal*pupil,dz=dz*(pupil+.42*lids))
        elif name.startswith("browInner"):
            store(name,dz=.019*skull*np.exp(-((y-.112)/.055)**2-((z-.121)/.032)**2))
        elif name.startswith("brow"):
            down="Down" in name
            store(name,dz=(-.013 if down else .017)*pad+(-.006 if down else .004)*top+
                  (-.024 if down else .009)*region("ear_"+s))
        elif name.startswith("cheekSquint"):
            store(name,dx=side*.009*local*puffy,dz=.019*local*puffy+.004*bottom)
        elif name=="cheekPuff":
            store(name,dx=.028*sign*puffy,dy=.007*lip)
        elif name.startswith("noseSneer"):
            store(name,dx=.008*side*bridge*local,dz=.017*bridge*local)
        elif name.startswith("jaw"):
            if name=="jawForward": store(name,dy=.022*lower)
            elif name=="jawOpen": store(name,dy=-.035*lower,dz=-.128*lower)
            else: store(name,dx=side*.036*lower)
        elif name=="tongueOut":
            store(name,dy=.086*tongue*mask,dz=-.017*tongue)
        elif name=="mouthClose":
            store(name,dz=.019*lower-.006*lip)
        elif name.startswith("mouthDimple"):
            store(name,dx=-.014*side*local*corner,dy=-.009*local*corner)
        elif name.startswith("mouthFrown"):
            store(name,dz=-.024*local*corner-.026*region("ear_"+s))
        elif name.startswith("mouthSmile"):
            store(name,dy=-.026*local*corner,dz=.029*local*corner+.008*bottom)
        elif name=="mouthFunnel":
            store(name,dx=-.024*sign*(lower+lip),dy=.037*(lower+lip),dz=-.032*lower)
        elif name in ("mouthLeft","mouthRight"):
            store(name,dx=.027*side*(lower+lip))
        elif name.startswith("mouthLowerDown"):
            store(name,dz=-.028*lower*local)
        elif name.startswith("mouthPress"):
            store(name,dz=.011*lower*local-.007*lip*local,dy=-.012*corner*local)
        elif name=="mouthPucker":
            store(name,dx=-.04*sign*(lower+lip),dy=.022*(lower+lip),dz=.009*lower)
        elif name.startswith("mouthRoll"):
            store(name,dy=-.016*(lower if "Lower" in name else lip))
        elif name.startswith("mouthShrug"):
            store(name,dz=.014*(lower if "Lower" in name else lip))
        elif name.startswith("mouthStretch"):
            store(name,dx=.026*local*side*(corner+lip))
        elif name.startswith("mouthUpperUp"):
            store(name,dz=.02*local*lip)
        else:
            raise KeyError(name)
    for phoneme,(gap,rounding,pressure,extend) in H["visemes"].items():
        if flight:
            gap*=H["flight"]["gap_scale"]
        store("viseme_"+phoneme,dx=-rounding*sign*(lower+lip),
              dy=.59*rounding*(lower+lip)+extend*tongue*mask,
              dz=lower*(-gap+pressure)-.32*pressure*lip)
    store("cheeks_full",dx=.059*sign*puffy,dy=.014*lip,dz=-.021*puffy)
    for i in range(4):
        bulge=region("throat")*np.exp(-((z+.102+i*.047)/.037)**2-((y-.112)/.057)**2)
        store(f"gulp_{i+1:02d}",dy=.039*bulge,dx=.009*sign*bulge)
    return ob.data.shape_keys


def add_face(rig, offset, character="Commando", helmet=True, scale=1, dense=False, animate=True,
             flight_cage=False):
    geo,regions=face(character,helmet,dense,flight_cage)
    raw=geo.verts
    geo.verts=[tuple(V(offset)+scale*V(p)) for p in raw]
    ob=geo.build(rig)
    keys=controls(ob,regions,raw,offset,scale)
    if animate:
        for side in ("Left","Right"):
            blink=keys.key_blocks["eyeBlink"+side]
            for frame,value in ((1,0),(52,0),(55,1),(59,0),(121,0)):
                blink.value=value
                blink.keyframe_insert(data_path="value",frame=frame)
    return ob
