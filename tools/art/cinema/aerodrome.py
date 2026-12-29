"""A citrus-packing shed turned into a jet hangar at Fort Loofah."""
from stage import *
from rails import APRON as ST
import coach

W,BACK,H=ST["hall"]
CLEAR=ST["span"]*.5
LEVEL=ST["doors"][2]


def deck():
    g=Mesh("Sheltered concrete")
    g.box("Hangar deck",(0,BACK*.5,-.091),(2*W,-BACK,.18))
    for x in range(-18,19,3):
        g.box("Tar",(x,BACK*.5,-.001),(.021,-BACK,.002))
    for y in range(-30,1,3):
        g.box("Tar",(0,y,-.001),(2*W,.028,.002))
    for s in (-1,1):
        for x in (3.613,3.811):
            g.box("Apron line",(x*s,BACK*.5,.001),(.091,-BACK,.003))
        g.box("Day steel",(10.58*s,-11.543,.001),(.071,19.57,.003))
        for j in range(22):
            y=-1.044-j*.817
            g.box("Vanilla",(10.87*s,y,.002),(.046,.42,.002),orient=rot(Z,s*.844))
        for y in (-.316,.236):
            g.box("Bay rail",((CLEAR+.847)*s*.5,y,.002),(CLEAR+.774,.066,.004))
            g.box("Pewter",((CLEAR+.847)*s*.5,y-.019,.005),(CLEAR+.774,.023,.006))
    for i in range(-19,20):
        g.box("Ink black",(i*.813,-.596,.004),(.018,.124,.003),bevel=.001)
    g.build()


def frame():
    g=Mesh("Roof lattice")
    for s in (-1,1):
        x=s*W
        g.box("Tin roof",(x,BACK*.5,H*.5),(.319,-BACK,H))
        g.box("Blue steel",(s*(W+CLEAR)*.5,0,H*.5),(W-CLEAR,.441,H))
        g.box("Gantry",(s*(CLEAR+.193),-.323,LEVEL),(.437,.561,2*LEVEL),bevel=.079)
        for n in range(15):
            z=.557+n*.771
            g.box("Door trim",(s*(CLEAR+.211),-.602,z),(.293,.068,.124),bevel=.014,
                  orient=rot(Y,s*-.337))
            y=-2.311*n-1.873
            g.box("Bay rail",(x-s*.181,y,H*.5),(.276,.346,H),bevel=.037)
        for z in (1.039,3.781,6.173,9.403):
            g.tube("Gantry",(x-s*.391,BACK,z),(x-s*.391,0,z),.119,7)
    g.box("Blue steel",(0,0,H-.929),(W*2,.439,2.497))
    g.box("Tin roof",(0,BACK*.5,H),(W*2,-BACK,.211))
    for j in range(7):
        y=-.714-j*4.613
        for s in (-1,1):
            g.box("Gantry",(0,y,H-1.479+s*.504),(W*2,.158,.152),bevel=.026)
            g.tube("Bunk metal",(s*W,y,H-5.291),(s*18.13,y,H-.971),.093,7)
            for k in range(13):
                x=(k+.5)*1.648*s
                g.tube("Gantry",(x-.803*s,y,H-1.961),(x+.803*s,y,H-.958),.059,6)
                g.tube("Gantry",(x-.803*s,y,H-1.961),(x-.803*s,y,H-.958),.051,6)
            for x in (4.763,13.841):
                g.box("Day steel",(x*s,y,H-2.161),(2.859,.414,.197),bevel=.047)
                g.box("Dawn strip",(x*s,y,H-2.248),(2.713,.379,.062),bevel=.017)
    g.build()


def rail_door():
    first,last=1921,ST["open_frame"]
    depth=.219
    for side in (-1,1):
        g=Mesh("Bi-parting door")
        p=X*(side*CLEAR*.5)
        width=CLEAR/12
        for i in range(12):
            u=X*(width*(i+.5)*side)
            g.box("Blue steel",u,(width-.008,depth,LEVEL*2-.088),bevel=.029)
            for j in range(3):
                center=u+X*side*(j-1)*width*.304
                g.box("Gantry",center-Y*.101,(.196,.061,2*LEVEL-.193),bevel=.023)
            for j in range(4):
                q=u+Z*(1.223+j*1.309)
                g.box("Day steel",q-Y*.107,(width-.092,.058,1.178),bevel=.023)
                g.box("Glass brick",q-Y*.139,(width-.192,.016,.978),bevel=.009)
                g.box("Gantry",q-Y*.179,(.049,.076,.976),bevel=.007)
                for s in (-1,1):
                    g.box("Gantry",q-Y*.176+X*.503*s,(.037,.091,.998),bevel=.008)
            for py in range(5):
                for k in (-1,1):
                    v=u+X*k*.512-Y*.178+Z*(-5.062+1.293*py)
                    g.tube("Pewter",v,v-Y*.036,.023,7)
        for z in (-5.66,-5.392,-3.967,-1.341,.504,5.681):
            g.box("Gantry",p+Z*z-Y*.154,(CLEAR,.193,.152),bevel=.024)
        g.box("Apron line",p-Z*4.177-Y*.135,(CLEAR,.021,.146),bevel=.009)
        g.box("Road paint",p-Z*4.336-Y*.133,(CLEAR,.024,.048),bevel=.006)
        for x in (0,5.4,10.8,16.2):
            q=X*(side*x)
            g.box("Gantry",q-Y*.198,(.207,.279,LEVEL*2-.056),bevel=.029)
            for shift in (-.078,.078):
                g.box("Pewter",q-Y*.342+X*shift,(.023,.019,LEVEL*2-.179),bevel=.004)
        for i in range(3):
            center=V((side*(2.691+5.396*i),-.237,-2.593))
            g.box("Blue steel",center,(7.061,.099,.151),bevel=.024,
                  orient=rot(Y,side*(1 if i%2 else -1)*.74))
        # An inlaid winged citrus rosette, split as the doors open.
        r=1.607
        center=V((0,-.397,-2.149))
        for j in range(4):
            start=-pi/2+pi*j/4+.057
            stop=start+pi/4-.111
            def at(angle,rad):
                return center+V((side*rad*cos(angle),0,rad*sin(angle)))
            g.poly("Door ink",[at(start,.189),at(stop,.189)]+
                   [at(stop-(stop-start)*k/9,r*.864) for k in range(10)],flip=side>0)
        edge=[center+V((side*r*cos(a),0,r*sin(a))) for a in [-pi/2+j*pi/32 for j in range(33)]]
        g.line("Door trim",edge,.062,7)
        for i in range(3):
            upper=.597-.419*i
            length=2.947-.48*i
            g.poly("Door ink",[center+V((x*side,0,z)) for x,z in
                       ((1.835,upper-.224),(1.824+length,upper+.073),
                        (2.17+length,upper+.364),(1.794,upper))],flip=side<0)
        for x in (1.346,9.916,14.173):
            q=X*(x*side)-Z*(LEVEL-.219)
            g.tube("Bay rail",q-Y*.344,q+Y*.271,.166,15)
            g.tube("Pewter",q-Y*.401,q-Y*.293,.091,14)
        ob=g.build()
        for f,t in ((first,.011),(first+7,.016),(first+24,.196),(first+68,.814),(last,1)):
            gap=.079+CLEAR*t
            place(ob,(side*gap,0,LEVEL),f)
    for x in (-14.62,-9.11,-4.768,0,4.768,9.11,14.62):
        lamp("Reflected sky in the grille",(x,-1.034,9.463),76,"aedbff",.83,(x,-3.622,.11))
    lamp("Apron spilling under the doors",(0,.631,.169),399,"ffcf88",2.113,(0,-2.16,.09))


def apron():
    width,length,spacing=ST["apron"]
    g=Mesh("Flight line")
    g.box("Apron slab",(0,length*.5,-.124),(width,length,.246))
    for j in range(-11,12):
        g.box("Tar",(j*spacing,length*.5,-.001),(.027,length,.002))
    for j in range(63):
        g.box("Tar",(0,(j+.382)*spacing,-.001),(width,.024,.002))
    for s in (-1,1):
        for x in (3.612,3.811):
            g.box("Apron line",(x*s,14.456,.001),(.089,28.834,.003))
        g.box("Vanilla",(s*7.914,87.551,.002),(.119,154.189,.003))
        for i in range(29):
            y=31.137+i*6.407
            p=V((x*s,y,.002))
            g.box("Vanilla",p,(.127,3.462,.004))
            p=V((s*8.122,y,.006))
            g.tube("Day steel",p,p+Z*.062,.119,9)
            g.oval("Dawn strip",p+Z*.059,(.083,.086,.047),10,6)
        for j in range(7):
            g.box("Apron line",(s*(4.038+.298*j),8.513,.001),(.11,1.861,.002),
                  orient=rot(Z,s*.037))
    g.build()
    g=Mesh("Loofah skyline")
    g.box("Moss",(0,248.391,-.098),(1332,486,.149))
    for s in (-1,1):
        for j in range(5):
            p=V((s*(76.358+j*12.027),64.267+j*66.841,0))
            g.box("Dry wood",p+Z*3.461,(37.734,24.147,6.911),bevel=.273)
            g.box("Gantry",p+Z*4.744-Y*12.029,(23.667,1.869,6.558),bevel=.156)
            for e in (-1,1):
                g.box("Tin roof",p+Z*7.812+X*(e*9.662),(19.933,24.618,.287),
                      orient=rot(Y,e*.107))
            for k in range(6):
                g.box("Glass brick",p+Z*6.523-Y*12.983+X*(k-2.5)*3.971,
                      (3.412,.393,.872),bevel=.057)
        for j in range(9):
            p=V((s*(28.521+j*.437),33.116+j*17.041,0))
            g.tube("Bay rail",p,p+Z*4.431,(.047,.032),7)
            g.box("Day steel",p+Z*4.418,(1.711,.255,.246),bevel=.043)
            for x in (-.557,0,.557):
                g.box("Glass brick",p+Z*4.391-Y*.114+X*x,(.446,.057,.179),bevel=.013)
    rng=Random(ST['seed'])
    for j in range(172):
        side=1 if j%2 else -1
        p=V((side*rng.uniform(68,153),rng.uniform(41,361),0))
        h=rng.uniform(4.467,13.213)
        q=p+Z*h+X*rng.uniform(-1.413,2.449)
        g.line("Wet bole",[p,p.lerp(q,.445)-X*.411,q],[.264,.218,.127],6)
        for k in range(11):
            d=V((cos(k*2.4),sin(k*2.4),0))
            up=Z.cross(d)
            length=rng.uniform(1.79,3.773)
            droop=rng.uniform(.943,3.26)
            rows=[]
            for m in range(6):
                t=m/5
                v=q+d*length*t+Z*(1.617*sin(t*2.843)-droop*t*t)
                w=up*(.013+.337*sin(t*pi))
                rows.append([v-w,v+Z*.116,v+w])
            g.rows(rng.choice(("Moss","Sea grape","Reed")),rows,closed=False,flip=True)
    g.build()


def field_marks():
    g=Mesh("Citrus tower")
    p=V(ST["water_tower"])
    head=p+Z*10.614
    for s in (-1,1):
        for t in (-1,1):
            a=p+V((s*1.939,t*1.939,0))
            q=p+V((s*1.339,t*1.339,9.028))
            g.tube("Pewter",a,q,(.149,.107),12)
            g.tube("Blue steel",a+Z*1.542,q-X*2.678*s,.043,8)
            g.tube("Blue steel",a+Z*1.542,q-Y*2.678*t,.043,8)
    g.tube("Vanilla",head-Z*1.77,head+Z*1.76,2.831,32)
    g.tube("Blue steel",head-Z*2.473,head-Z*1.717,(1.074,2.836),32)
    g.tube("Tin roof",head+Z*1.701,head+Z*2.728,(3.119,.483),32)
    g.tube("Vanilla",head+Z*2.552,head+Z*2.991,.44,12)
    for z in (-1.528,-1.21,1.409):
        g.ring("Enamel trim",head+Z*z,Z,2.831,.073,31,5)
    coach.emblem(g,head+V((-1.781,-2.312,.148)),V((.79,-.612,0)),Z,1.043)
    g.tube("Bay rail",p,head,.418,18)
    for j in range(16):
        q=head+V((3.018*cos(j*pi/8),3.018*sin(j*pi/8),-1.81))
        g.tube("Blue steel",q,q+Z*.861,.027,6)
    for z in (-1.81,-1.304,-.952):
        g.ring("Blue steel",head+Z*z,Z,3.018,.041,31,6)
    post=V(ST["windsock"])
    a=post+Z*8.264
    g.tube("Enamel trim",post,a,(.105,.067),10)
    g.tube("Bunk metal",a-Z*3.41,a-Z*2.651,.099,10)
    g.tube("Pewter",a-Z*.552,a+Z*.29,.112,9)
    g.oval("Beacon",a+Z*.307,(.152,.152,.124),10,7)
    for edge in (-1,1):
        g.tube("Pewter",a,a+X*.448+Z*(edge*.441),.029,7)
    g.ring("Pewter",a+X*.448,X,.441,.037,21,7)
    g.build()
    fabric=Mesh("Weather vane")
    rows=[]
    for j in range(26):
        k=j/25
        q=X*(.448+3.713*k)+Y*(.161*sin(k*pi*2.41))-Z*(.433*k**2)
        r=.441-.247*k
        rows.append([q+Y*r*cos(t)+Z*r*sin(t) for t in [i*tau/25 for i in range(25)]])
    fabric.rows(lambda j,i:"Enamel trim" if (j//5)%2==0 else "Vanilla",rows)
    sock=fabric.build()
    place(sock,a)
    for f in (1921,1940,1963,1984,2007,2029,2050,2073,2088):
        place(sock,None,f,(0,.037*sin(f),.203*cos(f*.37)))
    # Palmetto leaves with individual pinnae are visible in projection at
    # both edges of the frame after the doors clear.
    g=Mesh("Runway palms")
    rng=Random(ST["seed"])
    for x,y,h in ST["palms"]:
        a=V((x,y,0))
        crown=V((x+rng.uniform(-2.384,2.336),y,h))
        c=a.lerp(crown,.423)+X*rng.uniform(-.664,.612)
        g.line("Wet bole",[a,c,crown],[.226,.165,.117],9,steps=6)
        for j in range(16):
            d=V((cos(j*2.399),sin(j*2.399),0))
            side=Z.cross(d)
            length=rng.uniform(1.246,3.212)
            drop=rng.uniform(.974,3.201)
            def leaf(t):
                return crown+length*t*d+Z*(1.627*sin(t*2.137)-drop*t*t)
            g.line("Moss",[leaf(t/8) for t in range(9)],[.036-.0033*j for j in range(9)],4)
            color=rng.choice(("Reed","Moss","Sea grape"))
            for i in range(1,17):
                u=i/18
                q=leaf(u)
                reach=sin(u*pi)**.513
                for s in (-1,1):
                    tip=q+side*(s*.352*reach)+d*.392-Z*reach*.298
                    g.poly(color,[q,tip-d*.037,tip+d*.047,leaf(u+.048)],flip=s>0)
    g.build()
    g=Mesh("Threshold studs")
    for side in (-1,1):
        # Inlaid cat's eyes and a slotted drain across the reinforced apron.
        for i in range(9):
            p=V((side*3.686,6.944+i*2.762,.002))
            g.tube("Day steel",p,p+Z*.026,.078,12)
            g.box("Door trim",p+Z*.032,(.102,.038,.019),bevel=.006)
        g.box("Tar",(side*4.662,3.494,.002),(7.297,.142,.004))
        for i in range(93):
            g.box("Bay rail",(side*(1.042+i*.078),3.494,.005),(.033,.135,.005))
    g.build()


def weathered_slab():
    """Separate the long tyre polish from slab mottling and short aggregate."""
    mat=bpy.data.materials["Apron slab"]
    n=Nodes(mat)
    obj=n.node("TexCoord",-1644,121).outputs["Object"]
    gravel=n.node("TexNoise",-1313,-336,{"Vector":obj,"Scale":38.73,"Roughness":.648,
                                          "Detail":4.723}).outputs["Fac"]
    p=n.vec("MULTIPLY",obj,(7.374,.252,.098),-1414,593)
    roll=n.node("TexNoise",-1135,619,{"Vector":p,"Scale":.841,"Detail":5.169,
                                          "Roughness":.637,"Distortion":.123}).outputs["Fac"]
    tyres=n.node("MapRange",-817,633,{"Value":roll,"From Min":.513,"From Max":.751,
                                          "To Min":0,"To Max":.229}).outputs[0]
    chalk=n.node("TexNoise",-1076,72,{"Vector":obj,"Scale":.449,
                                   "Detail":6.443,"Roughness":.731}).outputs["Fac"]
    grain=n.math("MULTIPLY",gravel,.546,-853,-161)
    mottle=n.math("MULTIPLY",chalk,.571,-835,142)
    tint=n.math("ADD",grain,mottle,-641,141)
    contrast=n.math("SUBTRACT",tint,tyres,-414,241)
    base=n.ramp(contrast,[(.19,rgb("3e4249")),(.511,rgb("796e64")),
                           (.721,rgb("9e9282")),(.826,rgb("cfc9b2"))],-193,347)
    rough=n.node("MapRange",-178,-11,{"Value":contrast,"From Min":.194,"From Max":.826,
                                          "To Min":.286,"To Max":.641}).outputs[0]
    bump=n.node("Bump",23,-227,{"Height":gravel,"Strength":.412,"Distance":.013})
    shader=n.node("BsdfPrincipled",274,186,{"Base Color":base,"Normal":bump.outputs[0],
                                           "Metallic":.146,"Roughness":rough})
    shader.inputs["Base Color"].default_value=rgb("796e64")
    n.material(shader.outputs[0],586,228)


def set_design():
    for m,bump,rough,grain in (("Hangar deck",.009,.246,28),("Blue steel",.012,.341,15),
                              ("Gantry",.008,.296,34)):
        skin(m,.294,rough,bump,grain)
    weathered_slab()
    deck()
    frame()
    rail_door()
    apron()
    field_marks()
