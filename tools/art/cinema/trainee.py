"""Terrycloth, an amber bottle and the miserable look of a damp first morning."""
from stage import *
from mesh import signed
from math import sqrt,exp
import cast
import groom
import pilot
import portrait
import rails

BIPED=cast.A["Biped"]


def towel(g,center,cloth,angle=0,wide=.414,rad=.083,detail=True):
    """A compressed roll with hem piping, bands and a continuous spiral end."""
    p=V(center)
    q=rot(Z,angle)
    def local(x,y,z):
        return p+q@V((x,y,z))
    n=36 if detail else 12
    m=35 if detail else 10
    rows=[]
    for i in range(m+1):
        x=wide*(i/m-.5)
        ring=[]
        for j in range(n):
            a=tau*j/n
            r=rad*(1+.031*cos(7*a+i*.23)+.043*sin(3*a)+.036*cos(x*137))
            ring.append(local(x+.003*sin(4*a),r*cos(a),.917*r*sin(a)+.009*cos(x*17)))
        rows.append(ring)
    g.rows(lambda i,j:"Pool stripe" if i in (2,4,m-3,m-5) else cloth,rows,caps=(cloth,cloth))
    if detail:
        for s in (-1,1):
            spiral=[]
            for i in range(86):
                a=i*.25
                r=rad*(.091+.839*i/85)
                spiral.append(local((wide*.5+.0029)*s,r*cos(a),.918*r*sin(a)+.009*cos(wide*8.5)))
            g.line("Cotton",spiral,.0036,6)
        edge=[row[int(.893*n)] for row in rows]
        g.line("Cotton",edge,.005,n=6)


def juice(rig):
    pos=(.148,.291,.908)
    citrus=orange("One orange",pos,.081,close=True)
    citrus.data.transform(Matrix.Translation(pos))
    citrus.location=(0,0,0)
    citrus.parent=rig
    group=citrus.vertex_groups.new(name="spine")
    group.add(range(len(citrus.data.vertices)),1,"REPLACE")
    mod=citrus.modifiers.new("Carried","ARMATURE")
    mod.object=rig


def orange_capitals(g,center):
    """Cylindrical, condensed upper-case lettering clear of the gripping fingers."""
    label=rails.ROUTES["bottle"]["label"]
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
        t=-x/radius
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


def dress(rig):
    """No rank, helmet or call sign before the first briefing."""
    coat="Cotton blue"
    g=Mesh("Yuzu.Overalls","hips")
    rows=[]
    influences=[]
    for z,w,front,back in samples(BIPED["stations"],2):
        c=(front+back)*.5
        r=(front-back)*.5
        ring=[]
        for j in range(30):
            a=tau*j/30
            bunch=.014*cos(6*a+17*z)+.012*sin(8*a-29*z)
            p=V((w*signed(sin(a),.877)*(1+bunch),c+r*signed(cos(a),.876)*(1+bunch),
                 z+.008*sin(a*4-39*z)))
            ring.append(p)
        rows.append(ring)
        influences.append(cast.wing("hips","spine",(z-.669)/.139))
    g.rows(lambda i,j:coat if i>6 else "Cotton green",rows,bones=influences,caps=(coat,coat),flip=True)
    g.bone="spine"
    for s in (-1,1):
        h=V((.149*s,.146,1.067))
        g.line("Pool stripe",[h+V((-.114*s,.012,-.047)),h,h+V((.009*s,-.217,.023))],
               .012,7,steps=4)
    for side,s in ((-1,"L"),(1,"R")):
        def limb(part):
            return rig.data.bones[part+"_"+s].head_local
        a,b,c=[part+"_"+s for part in ("upperarm","forearm","hand")]
        p,q,r=map(limb,("upperarm","forearm","hand"))
        cast.tendon(g,coat,p,q,[(-.26,.028),(-.177,.078),(.086,.111),(.403,.098),(.737,.095),
                               (.817,.108),(.891,.088),(1.026,.077),(1.179,.051)],"spine",a,b)
        cast.tendon(g,"Warm hide",q,r,[(-.132,.071),(.164,.068),(.392,.082),(.71,.058),(.95,.045)],a,b,c)
        g.bone=a
        for t in (.715,.772):
            g.ring("Pool stripe",p.lerp(q,t),q-p,.097,.007,25,6)
        cast.hands(g,rig,side,s)
        # Cap the thumb with a pad and a short, rounded nail. At bottle scale
        # its profile spans twenty-five pixels in the dolly close-up.
        thumb=r+V((-.028*side,.061,-.079))
        g.oval("Soot",thumb,(.0164,.0158,.017),19,11)
        g.oval("Tanned",thumb+V((-.002*side,.006,-.009)),(.012,.009,.011),18,9)
        g.oval("Nose",thumb+V((-.001*side,.008,-.016)),(.009,.006,.008),16,8)
        a,b,c=[part+"_"+s for part in ("thigh","shin","foot")]
        p,q,r=map(limb,("thigh","shin","foot"))
        cast.tendon(g,"Cotton green",p,q,[(-.21,.08),(.142,.136),(.45,.138),(.69,.119),
                       (.875,.128),(1.13,.098)],"hips",a,b,thick=.89)
        cast.tendon(g,"Cotton green",q,r,[(-.19,.09),(.084,.109),(.33,.116),
                    (.425,.111),(.523,.116),(.694,.103),(.857,.089)],a,b,c)
        g.bone=c
        cast.boots(g,r,side)
    g.bone="spine"
    towel(g,(.078,.287,.767),"Pale towel",-.046,.401,.093)
    pilot.bottle(g,rig.data.bones["bottle"].head_local,hero=True,marking=orange_capitals)
    g.build(rig)
    juice(rig)


def solve(rig,s,sign,f,goal,touch):
    """Two rigid segment IK. Rotate from the bind axes in spine space."""
    names=[n+"_"+s for n in ("upperarm","forearm","hand")]
    p,q,r=[rig.data.bones[n].head_local for n in names]
    a=(q-p).length
    b=(r-q).length
    delta=goal-p
    d=max(abs(a-b)+.001,min(a+b-.001,delta.length))
    axis=delta.normalized()
    pole=V((sign*.358,.057,-.416))
    normal=(pole-axis*axis.dot(pole)).normalized()
    along=(a*a-b*b+d*d)/(2*d)
    elbow=p+axis*along+normal*sqrt(max(0,a*a-along*along))
    wrist=p+axis*d
    world=rot(X,0)
    for name,orientation in zip(names,[(q-p).rotation_difference(elbow-p),
                                (r-q).rotation_difference(wrist-elbow),
                                (-Z).rotation_difference(touch)]):
        joint=rig.pose.bones[name]
        basis=joint.bone.matrix_local.to_quaternion()
        pose=basis.inverted()@world.inverted()@orientation@basis
        joint.rotation_mode='QUATERNION'
        if pose.dot(joint.rotation_quaternion)<0:
            pose.negate()
        key(joint,'rotation_quaternion',pose,f)
        world=orientation


def carried(rig,first,last,onset):
    b=rig.data.bones["bottle"]
    marks=rails.ROUTES["bottle"]
    pos=V(marks["grip"])
    turns=marks["angles"]["grove" if first==1009 else "barracks"]
    def facing(t):
        for (a,w0),(b,w1) in zip(turns,turns[1:]):
            if t<=b:
                return w0+(w1-w0)*max(0,(t-a)/(b-a))
        return turns[-1][1]
    # Three beats, two brief and one long. Grip, wrist and label travel together.
    ticks=((-.11,0),(0,-.76),(.067,.93),(.15,0),(.221,-.77),(.3,.92),(.376,0),
           (.426,-.33),(.496,.942),(.614,-1),(.743,.65),(.864,-.11),(.998,0))
    samples=[(t,0) for t,_ in turns if t<onset+ticks[0][0] or t>onset+ticks[-1][0]]
    for t,w in sorted(samples+[(onset+t,w) for t,w in ticks]):
        f=frame(t)
        x,y,z=marks["movement"]
        p=pos+V((w*x,y*abs(w),w*z))
        q=rot(Z,facing(t))@rot(X,w*.117)@rot(Y,-.083+.187*w)
        basis=b.matrix_local.to_quaternion()
        bone(rig,"bottle",f,(basis.inverted()@q@basis).to_euler(),basis.inverted()@(p-b.head_local))
        solve(rig,"L",-1,f,p+q@V(marks["wrist"]),q@V(marks["finger_axis"]))
    towel_mark=rails.ROUTES["towel"]
    # Hook the four fingertips into the cloth, with the palm at the rolled end.
    for f in (first,last):
        solve(rig,"R",1,f,V(towel_mark["wrist"]),V(towel_mark["finger_axis"]))


def walk(rig,first,last,pace,phase=0):
    action=bpy.data.actions["Commando.Biped.walk"]
    tracks=[fc for layer in action.layers for strip in layer.strips for bag in strip.channelbags
            for fc in bag.fcurves if not any(part in fc.data_path for part in ('hand','arm','head'))]
    for f in range(first,last+2,2):
        tick=1+32*((phase+(f-first)*pace/(.375*RATE))%1)
        for fc in tracks:
            values=rig.path_resolve(fc.data_path)
            values[fc.array_index]=fc.evaluate(tick)
            rig.keyframe_insert(data_path=fc.data_path,index=fc.array_index,frame=f)


def cadet(grove=True):
    first,last=(1009,1392) if grove else (1681,1920)
    rig,c=actor("Commando.Biped",(0,0,0),actions=("Commando.Biped.walk",))
    for ob in list(rig.children):
        if ".Uniform" in ob.name or ".Fur.face." in ob.name:
            bpy.data.objects.remove(ob,do_unlink=True)
    face=next(o for o in rig.children if o.type=="MESH" and o.data.shape_keys)
    portrait.resculpt(rig,face,BIPED['head'],BIPED['scale'])
    groom.plant(rig,face,BIPED["head"],BIPED["scale"],"Commando",wet=grove,
                density=2.477,portrait=portrait.P)
    dress(rig)
    if grove:
        walk(rig,first,last,rails.GROVE["pace"])
        for f in (first,last):
            place(rig,rails.yuzu(f),f)
        for t,turn in ((42,-.282),(49,-.315),(53,-.352),(56.824,-.286),(58,.104)):
            place(rig,None,frame(t),angle=(0,0,turn))
        linear(rig,{"location"})
        gestures=((42,-.201,-.15),(46,-.128,.11),(50,-.164,-.079),(51.7,-.16,-.115),
                  (52.79,-.271,-.193),(53.35,-.205,-.159),(54.14,-.054,-.314),
                  (55.2,-.081,-.108),(56.53,-.151,.011),(58,-.11,.359))
        blinks=((42,.374),(49.9,.373),(50.68,.682),(51,.494),(51.76,.361),(52.41,.395),
                (52.63,1),(52.88,.456),(53.39,.467),(54.15,.118),(55.77,.36),
                (56.21,.991),(56.46,.417),(58,.518))
    else:
        p=V(rails.CAMP['cadet'])
        for f,v in ((first,.053),(1792,-.049),(1848,-.097),(1874,.092),(1896,.006),(last,0)):
            place(rig,p,f,(0,0,pi+v))
            bone(rig,"spine",f,(-v*.55,0,.031))
        gestures=((70,-.091,.174),(72,-.04,.29),(74,-.125,-.187),(75,-.063,-.062),
                  (77,-.191,-.11),(78.65,-.23,-.082),(79.26,.012,.151),(80,-.096,.271))
        blinks=((70,.347),(74,.473),(76.1,.418),(76.23,.993),(76.4,.517),(78.43,.44),
                (78.788,.461),(79.11,.236),(80,.44))
    for t,pitch,yaw in gestures:
        bone(rig,"head",frame(t),(pitch,yaw,.033*sin(t*2.28)))
        for side,s in ((-1,'L'),(1,'R')):
            bone(rig,"ear_"+s,frame(t),(.087*sin(t*3),.097*cos(t*2)*side,.084*side))
    for s in ("Left","Right"):
        shape(rig,"eyeBlink"+s,[(frame(t),v) for t,v in blinks])
        shape(rig,"mouthFrown"+s,[(first,.192),(last,.23)])
    shape(rig,"mouthClose",[(first,.246),(last,.325)])
    carried(rig,first,last,CUES['shakes'][0 if grove else 1])
    return rig
