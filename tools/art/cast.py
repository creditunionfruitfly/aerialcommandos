"""The shared casts. The two bodies use the same skull and the same named controls.

     -Y rump / back              +Y snout / toes
       +Z up                     +X character's right

Each assembly is a self-contained collection at ground zero. Append only those
needed for a shot. The denser coat uses the same planting guides as the cards.
"""
import argparse
import json
from math import cos, sin, pi, tau, radians, sqrt, exp
from pathlib import Path
import sys
sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import bpy
from mathutils import Matrix, Vector as V

from mesh import ROOT, TEMP, DESIGN, X,Y,Z, Mesh, reset, rot, samples, basis, signed, pose, skeleton, save, sidecar
from tangent import winged_slice, SIDES
import head
import groom
import materials
import pilot
import review

A = json.loads((ROOT/'data/art/cast.json').read_text())
C = DESIGN['characters']


def pivots(body,character):
    shape=A[body]
    bones={"root":(None,(0,0,0)), "hips":("root",shape["hips"]),
           "spine":("hips",shape["spine"]), "neck":("spine",shape["neck"])}
    bones.update(head.head_bones(shape['head'],shape['scale']))
    for side,s in SIDES:
        for a,b in [("upperarm","spine"),("forearm","upperarm"),("hand","forearm"),
                    ("thigh","hips"),("shin","thigh"),("foot","shin")]:
            p=V(shape[a])
            p.x*=side
            key=b if b in ("hips","spine") else b+"_"+s
            bones[a+"_"+s]=(key,p)
        for finger in range(C['fore_toes']):
            p=V(bones["hand_"+s][1])
            offset=V(((finger-1.5)*.022,.06,-.037)) if body=="Quad" else V((.008*side,(finger-1.5)*.026,-.077))
            bones[f"finger_{finger+1}_{s}"]=("hand_"+s,p+offset)
        for toe in range(C["hind_toes"]):
            p=V(bones["foot_"+s][1])
            offset=V(((toe-1)*.027,.078,-.056)) if body=="Quad" else V(((toe-1)*.03,.121,-.077))
            bones[f"toe_{toe+1}_{s}"]=("foot_"+s,p+offset)
    if body=="Biped" and character=="Commando":
        bottle=V((-.184,.171,.777))
        bones["bottle"]=("spine",bottle)
        bones["cap"]=("bottle",bottle+Z*.092)
        bones["fill"]=("bottle",bottle-Z*.097)
    if body=="Quad":
        # Stable socket for the orange between the ears, on the crest of the skull.
        bones["balance"]=("head",V(shape["head"])+V((0,-.04,.159))*shape["scale"])
    return bones


def wing(a,b,t):
    if t<=0: return a
    if t>=1: return b
    return {a:round(1-t,4),b:round(t,4)}


def tendon(g,mat,root,end,widths,parent,bone,child=None,thick=1,tail=.91,finish=None):
    """Continuous weighted limb section. Radius and cross-section vary along its length."""
    a,b = V(root),V(end)
    axis=(b-a).normalized()
    u,v=basis(axis)
    n=22
    rows=[]
    influences=[]
    for i,(f,w) in enumerate(samples(widths,2)):
        c=a.lerp(b,f)
        if f<.12:
            weight=wing(parent,bone,(f+.12)/.24)
        elif f>tail and child:
            weight=wing(bone,child,(f-tail)/(2*(1-tail)))
        else:
            weight=bone
        influences.append(weight)
        ring=[]
        for j in range(n):
            t=j*tau/n
            bulge=w*(1+.028*cos(3*t+f*4)+.013*sin(t*7+f*2))
            ring.append(c+u*(bulge*cos(t))+v*(bulge*sin(t)*thick))
        rows.append(ring)
    g.rows(mat,rows,bones=influences,caps=(finish or mat,finish or mat))


def natural_body(rig,character):
    g=Mesh(rig.name+".Body","hips")
    shape=A["Quad"]
    rows=[]
    weights=[]
    span=52
    coat="Tanned" if character=="Marmalade" else "Ginger"
    for y,w,crest,base,e in samples(shape["stations"],4):
        ring=[]
        for j in range(span):
            t=tau*j/span
            z=(crest+base)/2+(crest-base)/2*signed(cos(t),2/e)
            x=w*signed(sin(t),2/e)
            hollow=exp(-((y-.029)/.056)**2-((z-.37)/.107)**2)
            shoulder=exp(-((y-.185)/.062)**2-((z-.394)/.113)**2)
            flank=exp(-((y+.361)/.122)**2-((z-.212)/.121)**2)
            x*=1-.054*hollow+.069*shoulder+.037*flank+.007*sin(y*38+t*3)
            ring.append((x,y,z))
        rows.append(ring)
        if y>.174:
            weights.append(wing("spine","neck",(y-.174)/.193))
        else:
            weights.append(wing("hips","spine",(y+.334)/.42))
    def paint(i,j):
        return "Biscuit" if .33<j/span<.67 else coat
    g.rows(paint,rows,caps=(coat,coat),bones=weights)
    main=g.build(rig)
    limb=Mesh(rig.name+".Limbs")
    toes=Mesh(rig.name+".Paws")
    for side,s in SIDES:
        for fore in (True,False):
            parent="spine" if fore else "hips"
            a,b,c=("upperarm","forearm","hand") if fore else ("thigh","shin","foot")
            a,b,c=(k+"_"+s for k in (a,b,c))
            p,q,r=(rig.data.bones[k].head_local for k in (a,b,c))
            upper=([(-.55,.022),(-.29,.077),(.06,.092),(.45,.084),(.81,.064),(1.09,.058),(1.21,.039)]
                   if fore else
                   [(-.48,.053),(-.15,.104),(.22,.121),(.64,.112),(.89,.091),(1.12,.079),(1.27,.022)])
            tendon(limb,coat,p,q,upper,parent,a,b,thick=.88)
            lower=([(-.15,.051),(.19,.062),(.44,.054),(.72,.043),(.9,.034),(1.09,.032)]
                   if fore else
                   [(-.24,.056),(.14,.076),(.39,.071),(.60,.059),(.85,.047),(1.14,.035)])
            tendon(limb,"Tanned",q,r,lower,a,b,c,thick=1.065)
            toes.bone=c
            center=V(r)
            center.z=.047
            toes.oval("Soot",center+Y*.018,(.05,.065,.043),18,9,power=.85)
            toes.oval("Nose",center+Y*.043-Z*.015,(.051,.061,.027),18,9,power=.76)
            # The soft membrane ends before each individually posed toe.
            count=C["fore_toes" if fore else "hind_toes"]
            arc=([.084,.111,.12,.099] if fore else [.122,.141,.116])
            fingers=[]
            for i in range(count):
                x=(i-(count-1)/2)*(.027 if fore else .031)
                a=V((r.x+x*.78,r.y+.042,.041))
                b=V((r.x+x*.95,r.y+arc[i]*.78,.026))
                end=V((r.x+x*1.1,r.y+arc[i],.016))
                toes.bone=f"{'finger' if fore else 'toe'}_{i+1}_{s}"
                toes.line("Nose",[a,b,end],[.019,.015,.012],10,steps=3)
                toes.oval("Lid",end-Z*.003,(.012,.019,.013),12,6,power=.73)
                toes.oval("Leather",end+Y*.009+Z*.002,(.010,.016,.008),10,6)
                fingers.append((a,a.lerp(b,.94)))
            toes.bone=c
            for l,r in zip(fingers,fingers[1:]):
                toes.poly("Nose",[l[0],r[0],r[1],l[1]])
    toes.build(rig)
    return main,limb.build(rig)


def boots(g,p,side):
    p=V(p)
    p.z=.083
    base=p+Y*.057
    g.oval("Blacksteel",base-Z*.054,(.096,.161,.029),26,9,power=.47)
    g.oval("Harness",base-Z*.031,(.096,.159,.024),26,9,power=.49)
    g.oval("Leather",base,(.091,.151,.051),26,12,power=.64,
           deform=lambda x,y,z:(x*(.953+.067*y),y,z+(.44 if y<-.27 else -.023)*abs(y)))
    g.oval("Leather",p+Z*.047,(.094,.101,.102),24,13,power=.77)
    g.oval("Harness",p+Y*.157-Z*.008,(.089,.054,.037),24,9,power=.85)
    for i in range(10):
        g.box("Rubber",base+V((0,.14-i*.031,-.079)),(.163,.014,.008),bevel=.002)
    for q in (-.031,-.012):
        g.line("Kapok",[base+V((.09*cos(t),.154*sin(t),q)) for t in (i*tau/36 for i in range(36))],.0015,n=5,loop=True)
    g.tube("Harness",p+Z*.094,p+Z*.144,.097,20)
    g.ring("Leather",p+Z*.135,Z,.096,.009,20,6)
    for s in (-1,1):
        for i in range(5):
            j=i*.015
            c=p+V((s*.031,.096-j*.43,.031+j))
            g.tube("Titanium",c-Y*.005,c+Y*.009,.0064,8)
            g.line("Midnight",[c+Y*.01,c+V((-.032*s,.013,.007)),
                             c+V((-.061*s,.003,.015))],.0035,n=6,steps=2)


def hands(g,rig,side,s):
    p=V(rig.data.bones["hand_"+s].head_local)
    g.bone="hand_"+s
    g.oval("Soot",p-Z*.045,(.041,.059,.077),20,12,power=.89)
    g.oval("Nose",p-X*.018*side-Z*.058,(.027,.052,.052),18,10,power=.94)
    for i in range(C["fore_toes"]):
        name=f"finger_{i+1}_{s}"
        g.bone=name
        q=V(rig.data.bones[name].head_local)
        extra=.008 if i in (0,3) else .026
        end=q+V((-.03*side,.009,-.06-extra))
        g.line("Tanned",[q,q+V((0,.006,-.034)),end],[.018,.017,.013],10,steps=4)
        g.oval("Nose",end,(.014,.015,.019),12,7)
        g.oval("Lid",end+V((.008*side,0,-.006)),(.006,.011,.012),12,7)
    g.bone="hand_"+s
    g.line("Soot",[p+V((-.019*side,.022,-.022)),p+V((-.037*side,.048,-.044)),
                  p+V((-.028*side,.061,-.079))],[.024,.022,.015],9,steps=3)


def pocket(g,p,mat,w,h,side=0):
    p=V(p)
    q=rot(Z,side*-1.41)
    def piece(m,c,d,b=0):
        g.box(m,p+q@V(c),d,bevel=b,orient=q)
    piece("Flight",(0,-.004,0),(w+.006,.023,h+.007),.01)
    piece(mat,(0,.005,0),(w,.021,h),.01)
    piece(mat,(0,.016,h*.344),(w+.005,.014,h*.35),.005)
    piece("Harness",(0,.009,h*.142),(w*.93,.01,.004),.001)
    for sign in (-1,1):
        piece("Kapok",(w*.416*sign,.016,-h*.098),(.0013,.001,h*.59))
    p0=p+q@V((0,.019,h*.295))
    g.tube("Titanium",p0,p0+q@Y*.008,.009,10)


def ribbons(g):
    # Each order is a little stitched bar. No references to existing decorations.
    q=rot(Z,.287)
    anchor=V((-.142,.198,.976))
    g.box("Flight",anchor,(.166,.019,.088),bevel=.008,orient=q)
    for i,(base,outer,middle) in enumerate(A["ribbons"]):
        c=anchor+q@V(((i%3-1)*.052,.014,(1-i//3)*.026))
        g.box(base,c,(.048,.009,.021),bevel=.003,orient=q)
        for dx in (-.017,0,.017):
            g.box(outer if dx else middle,c+q@V((dx,.005,0)),(.007,.002,.019),orient=q)
    winged_slice(g,V((.141,.205,.987)),-X,Z,.058)
    g.box("Flight",(.139,.195,.934),(.161,.022,.044),bevel=.005)
    g.label("Cream","MARMALADE",(.139,.208,.934),.148,-X,Z)
    for j in range(4):
        c=V((.009,.217,.787+j*.067))
        g.tube("Copper",c,c+Y*.009,.011,12)
        g.tube("Butter",c+Y*.008,c+Y*.01,.005,10)


def uniform(rig,character,mesh_type=Mesh):
    g=mesh_type(rig.name+".Uniform","hips")
    pilotwear=character=="Commando"
    mat="Uniform" if pilotwear else "Camo"
    rows=[]
    weights=[]
    n=36
    for z,x,y0,y1 in samples(A["Biped"]["stations"],2):
        y=(y0+y1)/2
        r=(y0-y1)/2
        ring=[]
        for j in range(n):
            a=tau*j/n
            d=1+.011*sin(8*a+19*z)+.008*sin(11*a-33*z)
            ring.append((x*signed(sin(a),.86)*d,y+r*signed(cos(a),.86)*d,z+.006*cos(4*a+z*34)))
        rows.append(ring)
        weights.append(wing("hips","spine",(z-.667)/.144))
    g.rows(mat,rows,bones=weights,caps=True,flip=True)
    g.bone="spine"
    for x in (-.019,.019):
        g.line("Flight",[(x,.208,.738),(x,.213,.842),(x,.206,.948),(x,.16,1.041)],
              .004,n=6,steps=3)
    for side,s in SIDES:
        # Collar rises at the back and folds forward over the jacket.
        p=V((.072*side,.143,1.049))
        g.box("Flight",p,(.118,.046,.097),bevel=.013,
              orient=rot(Y,-side*.51)@rot(X,.25))
        g.box(mat,p+Y*.008,(.123,.039,.095),bevel=.013,
              orient=rot(Y,-side*.48)@rot(X,.25))
        g.box("Flight",(.203*side,0,1.072),(.127,.096,.023),bevel=.011,orient=rot(Y,.18*side))
        g.tube("Copper",(.175*side,.014,1.075),(.175*side,.014,1.097),.013,12)
        if not pilotwear:
            pocket(g,(.145*side,.193,.847),mat,.137,.113)
    if pilotwear:
        pilot.straps(g,(0,-.001,.86),hero=True)
        p=V(rig.data.bones["bottle"].head_local)
        pilot.bottle(g,p,hero=True)
        g.bone="spine"
        g.box("Flight",p-Z*.061,(.113,.085,.097),bevel=.014)
    else:
        ribbons(g)
    g.bone="hips"
    # Raised belt strip, fastening, and loops.
    def belt(z,w,h):
        return [(w*signed(sin(tau*k/32),.87),.012+h*signed(cos(tau*k/32),.88),z) for k in range(32)]
    g.rows("Harness",[belt(z,.255,.208) for z in (.679,.742)],flip=True)
    for z in (.684,.735):
        g.line("Leather",belt(z,.256,.209),.005,n=6,loop=True)
    g.box("Blacksteel",(0,.225,.711),(.124,.027,.076),bevel=.012)
    g.box("Chrome",(0,.239,.711),(.107,.015,.058),bevel=.008)
    g.box("Harness",(0,.248,.711),(.079,.006,.042),bevel=.004)
    for side,s in SIDES:
        g.box(mat,(.145*side,.174,.712),(.034,.032,.098),bevel=.009,orient=rot(Z,-.53*side))
        a,b,c=[key+"_"+s for key in ("upperarm","forearm","hand")]
        p,q,r=[V(rig.data.bones[k].head_local) for k in (a,b,c)]
        tendon(g,mat,p,q,[(-.28,.031),(-.18,.075),(.09,.109),(.48,.1),(.83,.087),
                          (.92,.097),(1.04,.075),(1.18,.047)],"spine",a,b)
        tendon(g,mat,q,r,[(-.11,.079),(.18,.092),(.38,.085),(.57,.069),(.73,.074),(.89,.06),(.94,.056)],a,b,c)
        g.bone=a
        patch=p.lerp(q,.31)+X*.094*side
        g.tube("Flight",patch-X*.013*side,patch+X*.011*side,.061,22)
        g.tube("Midnight",patch+X*.009*side,patch+X*.013*side,.052,22)
        winged_slice(g,patch+X*.014*side,Y*side,Z,.042)
        g.bone=b
        u=q.lerp(r,.876)
        g.tube("Flight",u,r,.061,18)
        for t in (.891,.942,.985):
            g.ring("Harness",q.lerp(r,t),r-q,.061,.0026,18,6)
        hands(g,rig,side,s)
        a,b,c=[key+"_"+s for key in ("thigh","shin","foot")]
        p,q,r=[V(rig.data.bones[k].head_local) for k in (a,b,c)]
        tendon(g,mat,p,q,[(-.19,.079),(.14,.135),(.51,.135),(.73,.117),
                         (.81,.113),(.86,.129),(.98,.109),(1.15,.092)],"hips",a,b,thick=.91)
        tendon(g,mat,q,r,[(-.14,.094),(.12,.117),(.29,.109),(.41,.115),(.46,.101),
                         (.53,.109),(.63,.093),(.81,.079)],a,b,c)
        g.bone=a
        pocket(g,p.lerp(q,.43)+X*.124*side,mat,.128,.143,side)
        g.bone=c
        boots(g,r,side)
    g.build(rig)
    neck=mesh_type(rig.name+".Neck","neck")
    neck.oval("Ginger" if pilotwear else "Tanned",(0,.001,1.144),(.153,.145,.145),30,20)
    return neck.build(rig)


def salute(rig,frame,amount):
    """Rotate the raised arm through a bent elbow. Keep the fingers in front of the brow."""
    shoulder,elbow,wrist=[rig.data.bones[k+"_R"].head_local for k in ("upperarm","forearm","hand")]
    pole=V((.436,.045,1.164))
    temple=V((.269,.091,1.401))
    rotations=[]
    for key,start,end,goal in [
            ("upperarm_R",shoulder,elbow,pole-shoulder),
            ("forearm_R",elbow,wrist,temple-pole),
            ("hand_R",V((0,0,0)),V((0,.007,-.13)),V((-.116,.033,.068)))]:
        basis=rig.data.bones[key].matrix_local.to_3x3().to_quaternion()
        world=(end-start).rotation_difference(goal)
        local=basis.inverted()@(rotations[-1].inverted()@world if rotations else world)@basis
        rotations.append(world)
        pose(rig,key,frame,rot(X,0).slerp(local,amount).to_euler("XYZ"))



def plant_step(rig,bones,when,u,front=False):
    # The planted paw stays horizontal and travels backwards at constant speed.
    # A slight overlap of the two support phases keeps a foot down throughout.
    start,bend,end = (rig.data.bones[k] for k in bones)
    p,q,r = (k.head_local for k in (start,bend,end))
    parent=rig.pose.bones[start.parent.name]
    transform=parent.matrix@start.parent.matrix_local.inverted()
    base=transform@p
    period=.56
    if u<period:
        reach=1-2*u/period
        swing=0
    else:
        t=(u-period)/(1-period)
        reach=-cos(t*pi)
        swing=sin(pi*t)**2
    ankle=r+Y*(reach*.105)+Z*(.074*swing)
    delta=ankle-base
    a,b=(q-p).length,(r-q).length
    d=min(a+b-.0001,delta.length)
    line=delta.normalized()
    along=(a*a-b*b+d*d)/(2*d)
    pole=(-Y if front else Y)
    normal=(pole-line*pole.dot(line)).normalized()
    knee=base+line*along+normal*sqrt(max(0,a*a-along*along))
    world=transform.to_quaternion()
    for bone,desired in (
            (start,(q-p).rotation_difference(knee-base)),
            (bend,(r-q).rotation_difference(ankle-knee)),
            (end,rot(X,-.142*reach*swing))):
        basis=bone.matrix_local.to_quaternion()
        local=basis.inverted()@world.inverted()@desired@basis
        pose(rig,bone.name,when,local.to_euler('XYZ'))
        world=desired


def motion(rig,name,body,raise_paw=salute):
    if rig.animation_data:
        rig.animation_data.action=None
    for bone in rig.pose.bones:
        bone.matrix_basis=Matrix.Identity(4)
    quad=body=="Quad"
    length=A['motion'][name]
    for i in range(17):
        phase=i*tau/16
        frame=round(i*length/16)+1
        bpy.context.scene.frame_set(frame)
        breath=sin(phase)
        slow=sin(phase*2+.31)
        if name=="walk":
            stride=cos(phase)
            lift=sin(phase)
            pose(rig,'hips',frame,(.01,-.046*stride,.018*stride),
                 (.012*stride,-.016+.007*sin(phase*2),0))
            pose(rig,'spine',frame,(-.031,.076*stride,-.015*stride))
            pose(rig,'head',frame,(.028*slow,-.037*stride,.027*stride))
            bpy.context.view_layer.update()
            for side,s in SIDES:
                t=(i/16+(.5 if side<0 else 0))%1
                plant_step(rig,("thigh_"+s,"shin_"+s,"foot_"+s),frame,t)
                if quad:
                    plant_step(rig,("upperarm_"+s,"forearm_"+s,"hand_"+s),frame,(t+.5)%1,True)
                else:
                    pose(rig,"upperarm_"+s,frame,(-side*.21*stride,0,0))
                    pose(rig,"forearm_"+s,frame,(.18*max(0,-lift*side),0,0))
                    pose(rig,"hand_"+s,frame,(.047*max(0,-lift*side),0,0))
        elif name=="salute":
            rise=min(1,max(0,(i-1)/4),max(0,(15-i)/3))
            rise=rise*rise*(3-2*rise)
            raise_paw(rig,frame,rise)
            pose(rig,"head",frame,(.054*rise+.012*breath,-.024*rise,0))
            pose(rig,"spine",frame,(.036*rise,0,0),(0,.018*rise,0))
        else:
            u=.38 if name=="soak" else 1
            pose(rig,"spine",frame,(.009*breath,.012*u*slow,0),(0,.005*breath,0),
                 (1+.008*breath,1+.008*breath,1+.006*breath))
            pose(rig,"neck",frame,(-.008*breath,-.012*u*slow,0))
            pose(rig,"head",frame,(.016*u*breath+.006*slow,.093*u*breath,.018*u*slow))
            for side,s in SIDES:
                twitch=exp(-((i-6-2*side)/.65)**2)
                pose(rig,"ear_"+s,frame,(-.145*twitch,.21*side*twitch,.06*twitch))
                if not quad:
                    pose(rig,"upperarm_"+s,frame,(-side*.025*breath,0,side*.014*slow))
    action=rig.animation_data.action
    action.name=f"{rig.name}.{name}"
    action.use_fake_user=True
    return action


def mist(rig,face):
    from random import Random
    rng=Random(C["groom_seed"])
    dew=materials.studio_material("Condensation","d2e4ed",.072)
    bs=dew.node_tree.nodes.get("Principled BSDF")
    bs.inputs["Transmission Weight"].default_value=.95
    bs.inputs["IOR"].default_value=1.333
    bs.inputs["Coat Weight"].default_value=.21
    g=Mesh(rig.name+".Steam")
    for side,s in SIDES:
        name="cheek_"+s
        group=face.vertex_groups[name].index
        whiskers=[v for v in face.data.vertices if any(w.group==group for w in v.groups)]
        g.bone=name
        for v in rng.sample(whiskers,18):
            r=rng.uniform(.00074,.00217)
            g.oval(dew.name,v.co-Z*r*.42,(r,r,1.29*r),10,6)
    g.build(rig)


def actor(body,character,density=1):
    name=character+"."+body
    shape=A[body]
    scene=bpy.context.scene
    scene.name=name
    scene.render.fps=24
    scene.unit_settings.system='METRIC'
    scene.collection.children.link(bpy.data.collections.new(name))
    bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection.children[name]
    rig=skeleton(name,pivots(body,character))
    wet=body=="Quad" and character=="Commando"
    if body=="Quad":
        coat,limbs=natural_body(rig,character)
        if density>0:
            groom.plant(rig,coat,(0,0,.385),character=character,wet=wet,region="body",density=density)
            groom.plant(rig,limbs,(0,0,0),character=character,wet=wet,region="limb",density=density*2.1)
    else:
        neck=uniform(rig,character)
        if density>0:
            groom.plant(rig,neck,(0,0,1.144),character=character,region="neck",density=density)
    face=head.add_face(rig,shape['head'],character,helmet=False,scale=shape["scale"],dense=True,animate=False)
    face.name=f"{name}.Face"
    face.data.name=face.name
    face.data.shape_keys.name=f"{name}.Expressions"
    if wet:
        mist(rig,face)
    if density>0:
        groom.plant(rig,face,shape['head'],shape['scale'],character,wet=wet,density=density)
    rig["notes"]="Artist coordinates in metres. +Y forward, +Z up. Root at contact. Bone rotation axes +X, +Z, -Y."
    rig['face']=face.name
    motions={key:motion(rig,key,body) for key in ("walk","soak" if body=="Quad" else "salute","idle")}
    rig['motions']=", ".join(v.name for v in motions.values())
    scene.frame_end=A["motion"]['idle']+1
    scene.frame_set(1)
    rig.show_in_front=False
    bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection
    return rig


def preview(name,body,views,width,spp):
    scene=review.settings(width,round(width*.785),spp)
    review.world("8fa3b8",.64)
    for key,layout in review.LOOK["stage"].items():
        review.area(key,*layout)
    ground=Mesh("Cyclorama")
    ground.box("Midnight",(0,0,-.075),(400,400,.148))
    ground.build()
    for view in views:
        if view==body or (view=='Bath' and body=='Quad') or (view=='Colonel' and body=='Biped'):
            camera=review.camera(*A["views"][view])
            review.render(TEMP/f"{name}.{view}.png")
            bpy.data.objects.remove(camera,do_unlink=True)


def main(argv):
    parser=argparse.ArgumentParser()
    parser.add_argument("--publish",action="store_true")
    parser.add_argument("--actors",nargs='*',default=A["casts"])
    parser.add_argument("--types",nargs='*',default=["Quad","Biped"])
    parser.add_argument("--density",type=float,default=.65)
    parser.add_argument("--preview",nargs="*",default=[])
    parser.add_argument("--width",type=int,default=780)
    parser.add_argument("--spp",type=int,default=8)
    args=parser.parse_args(argv)
    reset()
    materials.library()
    scenes=[]
    for character in args.actors:
        for body in args.types:
            if scenes:
                bpy.context.window.scene=bpy.data.scenes.new(character+"."+body)
            actor(body,character,args.density)
            scenes.append(bpy.context.scene)
            print("Built",character,body)
    bpy.context.window.scene=scenes[0]
    if args.publish:
        if len(scenes)!=4:
            raise ValueError("Publish a complete cast.")
        save("art/characters/cast.blend")
        sidecar("art/characters/cast.blend","Original capybara sculpts, grooms and animation from tools/art/cast.py")
    if args.preview:
        for scene in scenes:
            bpy.context.window.scene=scene
            name,body=scene.name.split(".")
            preview(name,body,args.preview,args.width,args.spp)


if __name__=='__main__':
    main(sys.argv[sys.argv.index("--")+1:])
