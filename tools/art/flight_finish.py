"""Mapped flight finishes for the Tangent. The cinema build keeps its own grade."""
import json
from math import sin,cos,radians,pi,tau
import numpy as np

import materials
from materials import noise
from mesh import DESIGN, ROOT, V, X,Y,Z, rot

F=json.loads((ROOT/"data/art/finish.json").read_text())
D=F["instruments"]


def maps(albedo,roughness,height):
    """Generate a periodic tangent normal field from the same wear that marks the paint."""
    x=np.roll(height,1,axis=1)-np.roll(height,-1,axis=1)
    y=np.roll(height,1,axis=0)-np.roll(height,-1,axis=0)
    n=np.stack((x,y,np.ones_like(y)),axis=2)
    n/=np.linalg.norm(n,axis=2,keepdims=True)
    return albedo,roughness,.5+.5*n


def interior(kind):
    rng=np.random.default_rng(F["powder"]["seed"])
    n=F["powder"]["size"]
    peaks=noise(rng,n,78)
    rub=noise(rng,n,17)+noise(rng,n,11,3)
    sand=rng.uniform(-1,1,(n,n))
    bristle=noise(rng,n,112,.072)
    scratch=np.clip((bristle-1.27)*np.maximum(.018,noise(rng,n,24,.32)),0,1)
    if kind=="polished":
        return maps(1+.022*peaks+.035*rub+.113*scratch,
                    .112+.002*peaks+.016*rub+.036*scratch,
                    .001*peaks+.004*rub-.013*scratch)
    # Bead-blasted aluminium showing through the anti-glare coating.
    chips=np.clip((peaks+.27*bristle+.65*sand+.4*rub-2.31)*2,0,1)
    wear=.081*peaks+.043*sand+.061*rub
    return maps(.97+wear+.24*scratch+.4*chips,.542+wear*.53-.12*chips-.097*scratch,
                .058*peaks+.031*sand+.007*bristle-.105*scratch-.14*chips)


def panels(kind):
    config=F["panels"]
    n=DESIGN["Tangent"]["texels"]
    rng=np.random.default_rng(config["seed"])
    v,u=(np.indices((n,n))+.5)/n
    pix=u*n
    line=v*n
    row=v*config["rows"]
    col=u*config["columns"]+(row.astype(int)%2)*.5
    # The outer skin wraps at x=0 and y=0. Rows stagger so T-joints
    # meet fasteners and the leading edge carries no four-corner joins.
    dx=abs((col+.5)%1-.5)*n/config["columns"]
    dy=abs((row+.5)%1-.5)*n/config["rows"]
    seam=np.minimum(dx,dy)
    pitch=config["rivet_gap"]
    margin=config["rivet_margin"]
    rev_x=(pix%pitch)-pitch/2
    rev_y=(line%pitch)-pitch/2
    screw=np.minimum(np.hypot(dx-margin,rev_y),np.hypot(dy-margin,rev_x))
    slot=np.minimum(abs(rev_x+dy-margin),abs(rev_y+dx-margin))
    seal=np.zeros_like(u)
    fleck=seal.copy()
    for x,y,w,h in config["hatches"]:
        a,b=abs(u-x)*n,abs(v-y)*n
        m,p=w*n,h*n
        cut=np.maximum(np.maximum(a-m,b-p),(a+b-(m+p-17))*.707)
        lip=np.exp(-np.square((cut+5)*.79))
        seal=np.maximum(seal,.31*lip+.10*np.minimum(1,np.maximum(0,-cut*.175)))
        seam=np.minimum(seam,abs(cut))
        around=np.hypot(a-m+14,b-p+14)
        face=around<screw
        screw=np.minimum(around,screw)
        slot=np.where(face,abs(a+b-m-p+28)*.65,slot)
        # A recessed crescent handle and a worn rectangular thumb pad.
        pull=np.abs(np.hypot(a,b)-.246*m)
        pull=np.maximum(pull,abs((u-x)*n+.179*m)-.122*m)
        pull=np.maximum(pull,b-.243*m)
        seam=np.minimum(seam,pull)
        key=np.maximum(a-.125*m,b-.248*p)
        fleck=np.maximum(fleck,np.clip(.6-key,0,.63))
    x,y,w,h=config["stencil"]
    marks=(abs(u-x)<w)&(abs(v-y)<h)&(((u-x)*config["stripes"]/(2*w)+10)%1<.61)
    tile=rng.uniform(-.086,.064,(config["rows"],config["columns"]))
    metal=tile[row.astype(int),col.astype(int)%config["columns"]]
    coarse=noise(rng,n,12)+noise(rng,n,46)*.67
    run=noise(rng,n,23,8.4)
    sand=rng.uniform(-1,1,(n,n))
    streak=noise(rng,n,42,.36)*.013+run*.016
    chip=np.clip((coarse+.72*sand+run*.32-1.56)*1.74,0,1)*np.exp(-seam*.205)
    seam_rim=np.exp(-np.square((seam-2)*1.13))
    joint=np.exp(-np.square(seam*1.15))
    pit=np.exp(-np.square((screw-config["rivet_radius"])*1.69))
    center=np.clip((config["rivet_radius"]-.30-screw)*2,0,1)
    groove=np.exp(-np.square(slot*1.13))*center
    grit=np.exp(-seam*.174)*(.104+.027*coarse+.023*run)
    wear=chip*.253+pit*.37+groove*.468+joint*.549+seal+fleck*.738
    color=.997+metal+coarse*.019+sand*.014+streak+seam_rim*.057-grit-wear
    color-=marks*np.clip(.551+coarse*.065+sand*.068,0,1)
    rough=.474+metal*.61+coarse*.026+sand*.018+streak+grit+wear*.17-.14*center
    bump=.025*seam_rim-.189*joint-.091*pit+.078*center-.063*groove-.065*seal
    bump+=.015*sand+.006*run-.094*chip-.197*fleck
    return maps(color,rough,bump)


def cards():
    """Six engraved instrument inserts on one padded atlas, including the hood repeater."""
    n=D["size"]
    w=n-2*D["padding"]
    v,u=2*(np.indices((w,w))+.5)/w-1
    rng=np.random.default_rng(D["seed"])
    radius=np.hypot(u,v)
    heading=np.arctan2(u,v)
    cell=2/w
    def color(key):
        return np.array(materials.srgb(D[key]))
    def stamp(field,distance,ink):
        a=np.clip(.5-distance/cell,0,1)[...,None]
        field+=a*(ink-field)
    def base(centre,edge,p):
        t=np.minimum(1,radius**p)[...,None]
        return color(centre)+(color(edge)-color(centre))*t
    def radial(field,angle,a,b,weight,ink):
        x=u*cos(angle)-v*sin(angle)
        y=u*sin(angle)+v*cos(angle)
        stamp(field,np.maximum(abs(x)-weight,np.maximum(a-y,y-b)),ink)
    def arc(field,d,w,ink):
        stamp(field,abs(radius-d)-w,ink)
    def field():
        canvas=base("face","shade",4)
        arc(canvas,.937,.009,color("blue"))
        arc(canvas,.983,.016,color("shade"))
        return canvas
    # Single-stroke seven segments at an apparent height of five to ten
    # pixels on the live cockpit camera. N/E/S/W use their own strokes.
    strokes=[((0,2),(1,2)),((1,2),(1,1)),((1,1),(1,0)),((0,0),(1,0)),
             ((0,0),(0,1)),((0,1),(0,2)),((0,1),(1,1)),((0,2),(1,0)),
             ((0,0),(.5,.81)),((.5,.81),(1,0))]
    glyphs={"0":"012345","1":"12","2":"01643","3":"01623","4":"5612",
            "5":"05623","6":"056234","7":"012","8":"0123456","9":"012356",
            "N":"45712","E":"05643","S":"05623","W":"548921"}
    def print_number(canvas,text,x,y,height,ink):
        unit=height*.5
        cx=x-unit*(len(text)*1.65-.65)*.5
        for digit in text:
            # Only work in the small patch occupied by the printed number.
            i,j=np.round((np.array((cx,y))+1)*w*.5).astype(int)
            r=round(height*w*.36)
            patch=np.s_[max(0,j-r):j+r,max(0,i-3):i+r]
            X=(u[patch]-cx)/unit
            Y=(v[patch]-y)/unit+1
            for k in glyphs[digit]:
                (a,b),(c,d)=strokes[int(k)]
                t=np.clip(((X-a)*(c-a)+(Y-b)*(d-b))/((c-a)**2+(d-b)**2),0,1)
                dist=np.hypot(X-a-(c-a)*t,Y-b-(d-b)*t)
                stamp(canvas[patch],(dist-.104)*unit,ink)
            cx+=1.65*unit
    sweep=radians(D["needle_span_deg"])
    max_knots=D["airspeed_max_mps"]*3600/D["nautical_mile"]
    segments=[
        [(i*sweep/max_knots,str(i)) for i in range(0,int(max_knots),100)],
        [(i*2*np.pi/D["altitude_lap_m"],str(i)) for i in range(0,D["altitude_lap_m"],100)],
        [(i*np.pi*.5,s) for i,s in enumerate("NESW")],
        [(sweep*i/100,str(i)) for i in range(0,101,25)]]
    panels=[]
    for j,stations in enumerate(segments):
        f=field()
        for k,(a,label) in enumerate(stations):
            if k+1<len(stations):
                b=stations[k+1][0]
            elif j in (1,2):
                b=2*np.pi
            elif j==0:
                b=a+100*sweep/max_knots
            else:
                b=sweep
            ticks=9 if j==2 else 5
            for t in range(ticks):
                if b<=a and t:
                    continue
                angle=a+(b-a)*t/ticks
                if j==0 and angle>sweep:
                    break
                radial(f,angle,.773 if t else .705,.923,.009 if t else .017,
                       color("type")*(.69 if t else 1))
            # Pull the longest numbers away from their registration marks.
            ring=.544 if len(label)>2 and abs(sin(a))>.67 else .589
            print_number(f,label,ring*sin(a),ring*cos(a),.106 if len(label)>2 else .132,
                         color("type") if k else color("priority"))
        arc(f,.202,.008,color("blue"))
        if j in (0,3):
            stamp(f,np.maximum(abs(radius-.963)-.016,
                    np.maximum(sweep*.815-(heading%(2*np.pi)),heading%(2*np.pi)-sweep)),color("priority"))
        panels.append(f)
    scan=base("blue","face",1.25)
    # Calibrated screen reticle. No faux returns or navigational contacts.
    x=abs((u+.125)%.25-.125)
    y=abs((v+.125)%.25-.125)
    stamp(scan,np.minimum(x,y)-.0035,color("scan")*.381)
    for j in range(36):
        radial(scan,j*np.pi/18,.769 if j%3 else .687,.815,.008,color("scan"))
    for r in (.234,.66,.946):
        arc(scan,r,.004,color("scan")*.773)
    sweep=np.exp(-((.842-heading)%(2*np.pi))*2.6)
    scan+=np.clip((.788-radius)*12,0,1)[...,None]*sweep[...,None]*color("scan")*.34
    scan*=1+np.cos(v*96*np.pi)[...,None]*.055
    panels.append(scan)
    repeater=base("blue","shade",2)
    for j in range(32):
        radial(repeater,j*np.pi/16,.766 if j%4 else .685,.907,.013,
               color("type") if j%4 else color("priority"))
    for j,label in enumerate("NESW"):
        a=j*np.pi*.5
        print_number(repeater,label,.51*sin(a),.51*cos(a),.153,color("type"))
    arc(repeater,.237,.011,color("green"))
    panels.append(repeater)
    assert len(panels)==D["rows"]*D["columns"]
    atlas=np.zeros((n*D["rows"],n*D["columns"],3))
    for j,art in enumerate(panels):
        art*=1+.046*rng.uniform(-1,1,(w,w,1))
        x=(j%D["columns"])*n
        y=(j//D["columns"])*n
        p=D["padding"]
        atlas[y:y+n,x:x+n]=np.pad(art,((p,p),(p,p),(0,0)),mode="edge")
    display=np.where(atlas<.0031308,atlas*12.92,1.055*atlas**(1/2.4)-.055)
    bitmap=materials.bitmap("Instruments",np.round(display*127)/127)
    mat=materials.studio_material("Card","ffffff",.321,.087)
    mat.use_backface_culling=True
    tree=mat.node_tree
    bs=tree.nodes.get("Principled BSDF")
    source=materials.texture(tree,bitmap,(-571,236))
    tree.links.new(source,bs.inputs["Base Color"])
    tree.links.new(source,bs.inputs["Emission Color"])
    bs.inputs["Emission Strength"].default_value=D["emission"]


def place(g,index,tile,center,plane="xz"):
    """Project one flat face into the padded tile. All moving needles stay geometric."""
    n=D["size"]
    p=D["padding"]/n
    size=D["radar_m"] if tile==4 else (2*D["repeater_radius_m" if tile==5 else "card_radius_m"],)*2
    def uv(v):
        pos=g.verts[v]
        u=(pos[0]-center[0])/size[0]
        j=1 if plane=="xy" else 2
        w=(pos[j]-center[j])/size[1]
        return ((tile%D["columns"]+.5+(1-2*p)*u)/D["columns"],
                (tile//D["columns"]+.5+(1-2*p)*w)/D["rows"])
    g.shaders[index]="Card"
    g.uv[index]=tuple(uv(v) for v in g.faces[index])


def library():
    DESIGN["palette"].update(F["helmet"]["flight_palette"])
    materials.library(finishes=F["maps"],patterns={"skin":panels,"powder":interior,"polished":interior})
    cards()


def canopy(g,curves,arch):
    """Fasteners, brow rail, joint sleeves and the pressure seal inside the glass."""
    count=F["canopy"]["segments"]
    bow=curves[13]
    def rail(radius,depth):
        return [arch(bow,pi*(i/count-.5),radius)-Y*depth for i in range(count+1)]
    g.line("Rubber",rail(-.024,.016),.0087,6)
    g.line("Blacksteel",rail(.002,.028),.0089,6)
    g.line("Titanium",rail(-.016,.026),.0024,5)
    for s in (-1,1):
        for i,a in enumerate(F["canopy"]["stud_angles"]):
            p=arch(bow,s*a,-.006)-Y*.026
            g.tube("Blacksteel",p,p-Y*.008,.0094,9)
            g.tube("Titanium",p-Y*.007,p-Y*.010,.0062,8)
            g.box("Shadow",p-Y*.0105,(.0086,.0015,.00181),orient=rot(Y,s*a))
        # Copper sleeves sit in front of short plugs on the demister loom.
        start=arch(bow,s*.94,-.023)-Y*.022
        stop=arch(bow,s*1.144,-.023)-Y*.021
        axis=(stop-start).normalized()
        g.line("Harness",[start,start.lerp(stop,.49)-Y*.016,stop],.012,7,steps=4)
        for a in (start,stop):
            g.tube("Titanium",a-axis*.021,a+axis*.021,.015,8)
            g.tube("Copper",a-axis*.008,a+axis*.008,.0165,8)
        a=arch(bow,s*1.264,-.014)-Y*.014
        angle=rot(Y,s*1.264)
        g.box("Cabin",a,(.108,.066,.062),bevel=.012,orient=angle)
        g.box("Blacksteel",a-Y*.035,(.086,.014,.044),bevel=.004,orient=angle)
        for k in (-1,0,1):
            p=a+angle@(X*.023*k-Y*.044)
            g.box("Trim legend" if k else "Butter",p,(.013,.003,.031),orient=angle@rot(Y,.41))


def cabin(g):
    """Embossed coaming, instrument retainers, blanket stitching and console hardware."""
    g.bone="root"
    # The repeater is inset in the top of the glare shield.
    top=V((0,3.013,1.047))
    g.ring("Blacksteel",top,Z,.046,.0042,28,6)
    for s in (-1,1):
        for z in (-1,1):
            p=top+V((s*.059,z*.048,-.006))
            g.tube("Titanium",p-Z*.005,p+Z*.002,.0041,7)
            g.box("Shadow",p+Z*.0025,(.0059,.0012,.0014),orient=rot(Z,s*z*.414))
    # The headrest's perimeter welt wraps over its rolled shoulder.
    tilt=rot(X,.103)
    back=V((0,1.951,.854))
    for s in (-1,1):
        def at(x,y,z):
            return back+tilt@V((s*x,y,z))
        g.line("Harness",[at(.324,.061,-.209),at(.324,.061,.245),
                          at(.293,.067,.321),at(.238,.073,.353),
                          at(.091,.073,.353)],.011,n=7,steps=3)
        g.line("Leather",[at(.281,.084,-.189),at(.287,.084,.241),
                          at(.284,.088,.314),at(.144,.083,.34)],.008,n=6,steps=3)
        for k in range(9):
            g.box("Kapok",at(.287,.092,.104+k*.022),(.0018,.0022,.0115),orient=tilt)
        # Vent clamping strips and each retaining bolt sit above the pressed slots.
        for y in (3.047,3.163):
            p=V((s*.273,y,1.023))
            g.box("Blacksteel",p,(.282,.012,.009),bevel=.003)
            for x in (-.127,.127):
                a=p+X*x+Z*.004
                g.tube("Titanium",a-Z*.003,a+Z*.003,.005,8)
                g.box("Graphite",a+Z*.0034,(.007,.0016,.001),orient=rot(Z,.783*s))
        # Flat countersunk strap and white highlight on the forward leather roll.
        g.line("Leather",[(s*.479,2.857,.964),(s*.433,2.838,.978),
                           (s*.135,2.838,.978),(s*.095,2.853,.971)],.008,6,steps=3)
        g.line("Kapok",[(s*.164,2.832,.982),(s*.405,2.832,.982)],.00109,5)
        for i in (-1,1):
            p=V((s*(.277+i*.128),2.839,.979))
            g.box("Blacksteel",p,(.012,.025,.034),bevel=.004)
            g.box("Titanium",p-Y*.0137,(.003,.004,.017))
        # Machined control panel beside each wrist. The toggles never intrude
        # on the envelope of either hand at the end of its simulated travel.
        c=V((.445*s,2.651,.812))
        g.box("Cabin",c,(.123,.021,.178),bevel=.009)
        g.box("Blacksteel",c-Y*.012,(.106,.009,.161),bevel=.003)
        for dx in (-.043,.043):
            for dz in (-.067,.067):
                p=c+V((dx,-.019,dz))
                g.tube("Titanium",p+Y*.005,p-Y*.001,.0052,7)
                g.box("Graphite",p-Y*.0012,(.007,.001,.0017),orient=rot(Y,dx*9))
        for k in range(2):
            p=c+V((s*(.032-.064*k),-.021,.042))
            g.tube("Shadow",p+Y*.006,p-Y*.006,.019,12)
            g.tube("Copper" if k else "Titanium",p-Y*.003,p-Y*.013,.014,10)
            g.tube("Graphite",p-Y*.008,p-Y*.028,.011,10)
            g.box("Tangerine" if k else "Butter",p-Y*.027,(.004,.004,.019),orient=rot(Y,s*(k+.24)))
        p=c+V((0,-.019,-.033))
        g.tube("Titanium",p+Y*.004,p-Y*.008,.028,16)
        g.tube("Rubber",p-Y*.006,p-Y*.023,.022,16)
        g.tube("Graphite",p-Y*.022,p-Y*.026,.018,16)
        for k in range(12):
            a=k*tau/12
            g.box("Cabin",p+(X*sin(a)+Z*cos(a))*.022-Y*.015,(.004,.012,.004),orient=rot(Y,a))
        g.box("Trim legend",p-Y*.026,(.007,.004,.029),orient=rot(Y,.371*s))
        # Bronze cable retainer and a woven return to the equipment bay.
        a=V((.492*s,2.672,.901))
        b=V((.558*s,2.961,.776))
        g.line("Rubber",[a,a+V((s*.057,.024,.038)),b+Z*.062,b],.0114,7,steps=4)
        g.line("Copper",[a-X*s*.009,a+V((s*.049,.028,.046)),b+Z*.073,b+X*s*.009],.0042,6,steps=4)
        g.box("Titanium",a,(.061,.028,.028),bevel=.005)
        g.box("Butter",a-Y*.015,(.052,.004,.006))
    # The two corrugated boots stay with their lever roots.
    for name in ("stick","throttle"):
        g.bone=name
        foot=V(DESIGN["Tangent"][name])
        for i in range(4):
            p=foot+Z*(.031+i*.013)
            g.tube("Rubber",p-Z*.007,p+Z*.007,(.048-i*.003,.039-i*.003),12)
        g.ring("Titanium",foot+Z*.078,Z,.031,.003,16,5)
    g.bone="root"


def trim(g):
    # Give flat powder-coated faces a consistent 16 cm texture repeat.
    # Long thin circumferential faces already have their own angular unwrap.
    repeat=F["powder"]["paint_repeat_m"]
    for i,uv in enumerate(g.uv):
        if g.shaders[i] not in ("Graphite","Cabin","Rubber","Shadow"):
            continue
        u,v=zip(*uv)
        if max(u)-min(u)<.97 and max(v)-min(v)<.97:
            g.uv[i]=tuple((x/repeat,y/repeat) for x,y in uv)

def earcup(g,side):
    """Cup pivots, stepped anodised bezel, padded return and an enamel citrus badge."""
    spec=F["helmet"]
    k=spec["joint_segments"]
    n=spec["cup_segments"]
    axis=side*X
    def point(seq):
        return V((seq[0]*side,seq[1],seq[2]))
    hub=point(spec["hub"])
    g.oval("Harness",point(spec["foam"]),spec["foam_radius"],k,12)
    g.oval("Patina",point(spec["cup"]),spec["cup_radius"],k,14)
    # The padded welt sits in the gap between the two pressed halves.
    for x,a,b,w,mat in ((.191,.112,.129,.0041,"Leather"),(.205,.104,.119,.0024,"Blacksteel")):
        rim=[point((x,-.072+a*sin(i*tau/n),.013+b*cos(i*tau/n))) for i in range(n)]
        g.line(mat,rim,w,n=6,loop=True)
    r=spec["cup_radius_m"]
    section=[(-.043,.067),(-.030,.083),(-.019,.083),(-.015,.077),
             (-.015,r),(-.006,r),(-.004,.065),(-.002,.065),
             (.001,.061),(.001,.055),(.003,.054),(.006,.051)]
    pigments=["Blacksteel","Titanium","Patina","Blacksteel","Rubber","Blacksteel",
              "Titanium","Blacksteel","Graphite","Chrome","Patina"]
    def radial(a):
        return Y*(cos(a)*side)+Z*sin(a)
    rings=[[hub+axis*x+radial(i*tau/n)*radius for i in range(n)] for x,radius in section]
    g.rows(lambda i,j:pigments[i],rings,caps=("Graphite","Patina"),smooth=False)
    g.ring("Copper",hub-axis*.017,axis,.078,.0017,n,5)
    g.ring("Graphite",hub+axis*.0054,axis,.048,.0019,n,5)
    badge(g,hub+axis*.007+Z*.007,side*Y,Z,spec["badge_radius"])
    for i in range(6):
        p=hub+axis*.001+radial((i+.5)*tau/6)*.0582
        g.tube("Titanium",p-axis*.001,p+axis*.0008,.0015,7)
    # Forked shield support bolts into a keyed pivot, with the cable on
    # its rear side. This assembly is conspicuous in the shoulder camera.
    fork=[point(a) for a in ((.215,.084,.112),(.213,.049,.094),(.212,.022,.058),
            (.209,.021,-.046),(.201,.022,-.079),(.189,.025,-.103))]
    g.line("Blacksteel",fork,.013,n=10,steps=3)
    g.line("Leather",[a+Y*.014-axis*.004 for a in fork],.0055,n=7,steps=3)
    g.line("Copper",[a+Y*.013+axis*.003 for a in fork[1:]],.0026,n=6,steps=3)
    for j,(y,z) in enumerate(spec["screws"]):
        c=point((.231,y,z))
        angle=rot(X,radians(spec["bolt_pitch_deg"])*(j+1))
        g.tube("Rubber",c-axis*.038,c-axis*.012,.015,k)
        g.tube("Titanium",c-axis*.012,c-axis*.0025,(.013,.011),k)
        g.tube("Blacksteel",c-axis*.0032,c-axis*.001,.0089,k)
        g.tube("Chrome",c-axis*.0017,c,(.0079,.0063),k)
        g.box("Graphite",c+axis*.0003,(.0008,.011,.0019),orient=angle)
    hinge=point(spec["hinge"])
    g.tube("Blacksteel",hinge-axis*.037,hinge-axis*.013,.024,k)
    g.tube("Patina",hinge-axis*.013,hinge,(.023,.021),k)
    g.ring("Titanium",hinge,axis,.018,.0028,k,6)
    g.tube("Graphite",hinge-axis*.001,hinge+axis*.003,.015,k)
    g.tube("Chrome",hinge+axis*.002,hinge+axis*.006,(.012,.009),k)
    for a in (0,pi/2):
        c=hinge+axis*.0061
        g.box("Blacksteel",c,(.0007,.014,.0027),orient=rot(X,a+.652))
    g.box("Butter",hinge+axis*.0036+Z*.013,(.001,.0011,.005))


def valve(g):
    """Threaded receiver, vent slats and loose mask at the right shoulder."""
    spec=F["helmet"]
    p=V(spec["filter"])
    n=spec["joint_segments"]
    g.tube("Titanium",p-Y*.031,p+Y*.002,.043,n)
    g.tube("Blacksteel",p-Y*.001,p+Y*.006,(.042,.039),n)
    g.ring("Copper",p+Y*.006,Y,.036,.0014,n,6)
    g.tube("Shadow",p+Y*.004,p+Y*.0067,.033,n)
    for j in range(-3,4):
        r=.0318
        h=.0083*j
        w=2*(r*r-h*h)**.5
        g.box("Patina",p+V((0,.008,h)),(w,.0036,.0031),orient=rot(X,-.372))
    for i in range(12):
        a=tau*i/12
        q=p-Y*.008+(X*sin(a)+Z*cos(a))*.0432
        g.box("Titanium",q,(.0042,.013,.0026),orient=rot(Y,a))
    g.ring("Graphite",p-Y*.016,Y,.0432,.003,n,6)
    g.ring("Blacksteel",p-Y*.013,Y,.044,.0016,n,5)

def badge(g,center,u,v,r):
    """A single conformal surface per badge. Even the five slices share edges."""
    def point(x,y):
        return center+r*(u*x+v*y)
    for i in (-1,1):
        for j in (0,1):
            a=.28-.26*j
            for x0,x1,b,c in ((.88,1.04,.038,.082),(1.04,1.28,.082,.171)):
                strip=[(x0,a+b-.149),(x1,a+c-.149),(x1,a+c),(x0,a+b)]
                g.poly("Butter",[point(i*x,y) for x,y in (strip if i>0 else reversed(strip))])
    # Rows ascend from the hub to the rind. Extra radial segments let the
    # printed edge follow the crank in the wing instead of bridging it.
    angles=[pi]
    for j in range(5):
        a=pi+j*pi/5
        angles.extend(a+d for d in (.065,.175,.314,.454,pi/5-.065,pi/5))
    def arc(radius):
        return [point(radius*cos(a),radius*sin(a)+.29) for a in angles]
    def ink(i,j):
        return "Midnight" if i==5 else "Butter" if i==4 or j%6 in (0,5) else "Tangerine"
    rows=[arc(value) for value in (.129,.251,.379,.501,.648,.784,.865)]
    g.rows(ink,rows,closed=False,flip=True)
    g.poly("Butter",rows[0])


def tail(g):
    """Bolted actuation links, pressed hot-end shoes, diffuser vanes and roller hinges."""
    spec=F["exhaust"]
    def radial(a):
        return V((sin(a),0,cos(a)))
    g.bone="nozzle"
    for i in range(spec["petals"]):
        angle=i*tau/spec["petals"]
        axis=radial(angle)
        side=radial(angle+pi/2)
        def ridge(y,r,x,h):
            return (Y*y+axis*r+side*x+axis*h)
        # Folded, embossed petal. Its turned lip stops before the rim.
        rows=[]
        for y,r,w in ((-6.132,.573,.019),(-6.055,.596,.044),(-5.83,.661,.055),(-5.742,.681,.042)):
            rows.append([ridge(y,r,x*w,z) for x,z in ((-1,0),(-.61,.015),(.61,.015),(1,0))])
        g.rows("Blacksteel" if i%2 else "Titanium",rows,closed=False,smooth=False)
        p=axis*.694-Y*5.808
        g.tube("Graphite",p-axis*.021,p+axis*.006,.022,8)
        g.tube("Titanium",p+axis*.004,p+axis*.011,(.017,.014),8)
        g.box("Graphite",p+axis*.011,(.017,.005,.004),orient=rot(Y,angle))
    g.ring("Blacksteel",Y*-6.166,Y,spec["throat"]-.032,.0073,40,5)
    g.ring("Titanium",Y*-6.156,Y,spec["throat"]-.055,.0089,40,5)
    g.bone="root"
    for i in range(spec["supports"]):
        a=tau*(i+.5)/spec["supports"]
        p=radial(a)
        g.tube("Titanium",p*.718-Y*5.502,p*.704-Y*5.715,.022,7)
        g.tube("Blacksteel",p*.723-Y*5.427,p*.716-Y*5.584,.034,7)
        g.tube("Copper",p*.718-Y*5.521,p*.714-Y*5.547,.037,7)
    for i in range(spec["baffles"]):
        a=tau*i/spec["baffles"]
        b=a+.115
        p=radial(a)
        q=radial(b)
        g.poly("Copper" if i%7==0 else "Blacksteel",
               [p*.189-Y*5.959,p*.265-Y*5.959,q*.266-Y*5.979,q*.212-Y*5.979])
        g.tube("Titanium",p*.447-Y*5.921,p*.456-Y*5.959,.012,6)
    g.ring("Blacksteel",Y*-5.946,Y,spec["burner"]+.057,.017,40,6)
    g.ring("Chrome",Y*-6.146,Y,.098,.009,24,6)
    # A contoured central brake panel with two latches and three rows of
    # fasteners. All parts remain bound to the existing airbrake hinge.
    g.bone="airbrake"
    for sign in (-1,1):
        center=V((sign*.369,-1.987,.958))
        g.box("Blacksteel",center,(.081,.493,.018),bevel=.006)
        for y in (-.169,.157):
            p=center+Y*y
            g.tube("Patina",p+Z*.005,p+Z*.013,.024,9)
            g.box("Graphite",p+Z*.013,(.027,.006,.004),orient=rot(Z,sign*.468))
        for y in (-1.401,-2.318):
            g.box("Butter",V((sign*.238,y,.965)),(.211,.027,.009))
        for i in range(4):
            g.box("Graphite",V((sign*(.168+i*.056),-2.405,.956)),(.023,.171,.012),orient=rot(Z,sign*.35))
    g.bone="root"
