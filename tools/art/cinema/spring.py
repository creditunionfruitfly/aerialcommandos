"""Bath water, the night garden, and two capybaras at either end of an invitation."""
from math import sqrt, atan2, exp
from collections import defaultdict
import numpy as np
from stage import *
from mesh import signed
import portrait

ST=FILM["spring"]
R=ST["orange_radius"]
O=V(ST["splash"])
P=V(ST["cadet"])
H=P+V((0,.344,.589))
IRIS=H+V((.135,.087,.078))*.78
THROAT=H+V((0,.225,-.033))*.78
C=V(ST["colonel"])


def liquid_material():
    wet=materials.studio_material("Black spring","224154",.129)
    t=wet.node_tree
    shader=t.nodes.get("Principled BSDF")
    shader.inputs["IOR"].default_value=1.33
    shader.inputs["Transmission Weight"].default_value=.58
    shader.inputs["Coat Weight"].default_value=.237
    shader.inputs["Coat Roughness"].default_value=.066
    tex=t.nodes.new("ShaderNodeTexNoise")
    tex.noise_dimensions="4D"
    tex.inputs["Scale"].default_value=22.3
    tex.inputs["Detail"].default_value=3.8
    tex.inputs["Roughness"].default_value=.615
    tex.inputs["Distortion"].default_value=.33
    scalar(tex.inputs["W"],0,1)
    scalar(tex.inputs["W"],6.7,1008)
    tex.location=(-677,-132)
    coord=t.nodes.new("ShaderNodeTexCoord")
    coord.location=(-927,-126)
    t.links.new(coord.outputs["Object"],tex.inputs["Vector"])
    bump=t.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value=.211
    bump.inputs["Distance"].default_value=.007
    bump.location=(-292,-94)
    t.links.new(tex.outputs["Fac"],bump.inputs["Height"])
    t.links.new(bump.outputs["Normal"],shader.inputs["Normal"])
    return wet


def pool():
    mat=liquid_material().name
    g=Mesh("Travelling rings")
    # A close grid round the orange relaxes towards the edges of the pool.
    n,m=142,112
    def split(i,k,mn,mid,mx):
        x=i/k*2-1
        return mid+(mx-mid if x>=0 else mid-mn)*signed(x,1.44)
    rows=[[(split(i,n,-4.1,O.x,4.31),split(j,m,-4.05,O.y,2.911),ST['water']) for i in range(n+1)]
          for j in range(m+1)]
    ids=g.rows(mat,rows,closed=False)
    ring=ids[0]+[i[-1] for i in ids[1:]]+list(reversed(ids[-1][:-1]))+[i[0] for i in reversed(ids[1:-1])]
    skirt=[g.vertex((g.verts[i][0],g.verts[i][1],ST["bottom"])) for i in ring]
    for i,row in enumerate(ring):
        g.face(mat,[row,ring[i-1],skirt[i-1],skirt[i]])
    g.face(mat,list(reversed(skirt)))
    ob=g.build()
    ob.shape_key_add(name="Basis")
    xyz=np.array(g.verts)
    x,y,z=xyz.T
    def heights(name,delta):
        sk=ob.shape_key_add(name=name,from_mix=False)
        sk.value=0
        shifted=xyz.copy()
        shifted[:,2]+=np.where(z==0,delta,0)
        sk.data.foreach_set("co",shifted.astype(np.float32).ravel())
        return sk
    r=np.hypot(x-.014,y+.428)
    for i,(spatial,amount,length) in enumerate(((17*x-7*y,.0035,117),
                                             (13*y+23*x,.00163,84),
                                             (31*r,.00191,66))):
        for q,fn in enumerate((sin,cos)):
            sk=heights(f"Ripple {i}-{q}",amount*(np.sin if q else np.cos)(spatial))
            sk.slider_min=-1
            for t in range(0,1062,length//8):
                key(sk,"value",fn(t*tau/length),t+1)
    for i in range(10):
        d=np.hypot(x-O.x,y-O.y)
        u=(i+1)/10
        h=.026*(1-.673*u)*np.cos(51*(d-.46*u))*np.exp(-((d-.093-.49*u)/(.08+.094*u))**2)
        sk=heights(f"Plop {i+1}",h)
        f=frame(CUES["orange"])+3*i
        for a,b in ((f-4,0),(f,1),(f+4,0)): key(sk,'value',b,a)
    return ob


def basin():
    rng=Random(ST["seed"])
    g=Mesh("Hewn spring")
    g.box("Soil",(0,-.86,-.654),(12,11,.177))
    # The path juts over the bath. Leave the downstage side clear for the
    # water-level dolly to pick up the light on the actual moving surface.
    g.box("Wet basalt",(-2.49,2.816,-.215),(6.02,4.82,.544))
    g.box("Wet basalt",(2.14,4.11,-.215),(3.24,2.43,.544))
    for row in range(10):
        y=.568+.381*row
        x=-4.664+rng.uniform(-.7,.118)
        while x<4.6:
            w=rng.uniform(.395,.781)
            h=.093+rng.uniform(-.0015,.001)
            paint=rng.choice(["Granite","Wet basalt","Wet basalt","Basalt edge"])
            edge=.559+.02*cos(y*13) if y<2.87 else 4.6
            if x<edge-.017:
                length=min(w,edge-x)
                g.box(paint,(x+length*.5,y,h-.101),(length-.006,.373,.202),bevel=min(.017,length*.31))
            x+=w
    for side in (-1,1):
        for i in range(24):
            p=V((side*rng.uniform(2.08,2.73),-3.7+i*.231,rng.uniform(-.009,.108)))
            h=rng.uniform(.133,.382)
            slope=rng.uniform(-.28,.24)
            if p.y<.182 or side<0:
                g.oval("Granite",p,(.383,.33,h),14,8,power=.78,orient=rot(Y,slope))
    for i in range(33):
        g.oval(rng.choice(["Wet basalt","Granite"]),(-3.72+i*.234,-2.16,rng.uniform(-.052,.173)),
               (rng.uniform(.22,.51),.412,rng.uniform(.197,.441)),13,8,power=.693)
    for i in range(58):
        g.oval("Moss",(-2.31+i*.085,-2.097,.326+rng.uniform(-.059,.068)),(.19,.186,.137),10,6)
    g.build()


def garden():
    rng=Random(ST["seed"]+9)
    g=Mesh("Reed wall and canopy")
    for i in range(89):
        w=rng.uniform(.052,.081)
        p=V((-4.826+i*.11,-3.037,rng.uniform(-.46,-.1)))
        h=rng.uniform(2.01,2.31)
        g.tube(rng.choice(("Cedar","Cypress")),p,p+Z*h,(w,.78*w),8)
    for z in (.303,1.457):
        g.tube("Cypress",(-5,-2.956,z),(5,-2.956,z),.07,9)
    for height in (.45,1.55):
        g.tube("Cypress",(-4.8,3.045,height),(4.8,3.045,height),.064,8)
    for i in range(74):
        p=V((-4.6+i*.131,3.134,0))
        g.tube(rng.choice(("Cedar","Cypress")),p,p+Z*rng.uniform(1.745,1.884),(.057,.043),8)
    for j in range(38):
        angle=1.17+4.1*j/37
        c=V((2.346*cos(angle),-1.083+1.344*sin(angle),.165))
        if c.y>-.135 and c.x>-.59:
            continue
        trunk=c+V((rng.uniform(-.091,.093),0,rng.uniform(.24,1.04)))
        g.line("Cypress",[c-Z*.732,c,trunk],.012,6)
        for i in range(12):
            a=i*2.3+rng.uniform(-.04,.04)
            v=V((cos(a),sin(a),0))
            side=Z.cross(v)
            z=rng.uniform(-.16,.25)
            d=rng.uniform(.143,.43)
            b=trunk-Z*rng.uniform(0,.37)
            rows=[]
            for k in range(8):
                t=k/7
                p=b+v*d*t+Z*(t*z+.097*sin(pi*t))
                w=side*(.047*sin(t*pi)**.7+.0005)
                rows.append([p-w,p+Z*.012,p+w])
            g.rows(rng.choice(("Sea grape","Reed")),rows,closed=False,flip=True)
            g.line("Moss",[row[1] for row in rows],.0013,4)
    g.build()
    atrium()


def atrium():
    # A screen of cedar slats with recesses and a lit walkway beyond the bath.
    rng=Random(102)
    window=materials.studio_material("Latticed glow","ecb87f",.779,0,.632)
    hall=Mesh("Bathhouse gallery")
    hall.box("Cypress",(-4.16,.016,1.379),(.113,8.46,3.199))
    hall.box("Cypress",(-.75,3.72,1.273),(7.96,.112,3.409))
    for i in range(12):
        p=V((-4.05,-3.341+i*.675,0))
        hall.box("Cedar",p+Z*1.531,(.082,.121,3.116),bevel=.006)
        if i%3:
            hall.box(window.name,p+V((.007,.344,1.533)),(.015,.538,1.631))
            for k in range(5):
                hall.box("Cypress",p+V((.043,.344,.805+k*.341)),(.057,.536,.038))
            hall.box("Cypress",p+V((.034,.344,1.539)),(.054,.039,1.58))
        p=V((-4.78+i*.714,3.672,1.697))
        if i%4:
            hall.box(window.name,p,(.613,.041,1.034))
            for k in range(5):
                hall.box("Cypress",p+V((.103*k-.227,-.027,0)),(.028,.033,1.049))
    for y in (-2.652,-.642,1.311,2.981):
        hall.tube("Cypress",(-2.987,y,-.21),(-2.987,y,2.883),.113,16)
        for z in (.271,2.165):
            hall.ring("Bronze",(-2.987,y,z),Z,.111,.009,16,5)
    for height in (1.821,2.36,2.586):
        hall.box("Cypress",(-3.052,.219,height),(.213,6.927,.199),bevel=.019)
    hall.box("Cedar",(-3.79,.219,2.578),(2.775,7.019,.106),bevel=.023,orient=rot(Y,-.162))
    hall.box("Cypress",(-2.631,.249,2.486),(.178,6.9,.088),bevel=.012)
    hall.box("Cypress",(-.414,3.022,2.338),(8.114,.644,.159),bevel=.018)
    for y in (-1.89,-1.314,1.091,1.784,2.13):
        for k in range(5):
            p=V((-2.5+rng.uniform(-.241,.229),y+rng.uniform(-.179,.233),.162))
            q=p+V((rng.uniform(-.131,.111),rng.uniform(-.061,.071),rng.uniform(1.119,2.541)))
            hall.tube("Sea grape",p,q,.029,7)
            for j in range(5):
                t=(j+1)/6
                a=p.lerp(q,t)
                hall.ring("Reed",a,Z,.032,.003,7,4)
                for sign in (-1,1):
                    c=a+Y*sign*.181
                    hall.oval("Sea grape",c,(.044,.224,.006),8,4,orient=rot(X,-.44*sign))
    hall.build()


def lantern(name,p,size=1,main=False):
    g=Mesh(name)
    p=V(p)
    def at(x,y,z):
        return p+size*V((x,y,z))
    g.oval("Paper",p,(.133*size,.133*size,.222*size),32,22,power=.777)
    for j in range(21):
        a=(j-10)/10
        w=.133*max(.0001,1-abs(a)**(2/.777))**(.777/2)
        g.ring("Cedar",at(0,0,a*.217),Z,w*size,.00182*size,26,4)
    for j in range(6):
        a=j*tau/6
        path=[]
        for t in range(19):
            h=t/9-1
            w=.134*max(.0001,1-abs(h)**(2/.777))**(.777/2)
            path.append(at(w*sin(a),w*cos(a),.22*h))
        g.line("Cypress",path,.0026*size,5)
    for s in (-1,1):
        g.tube("Cypress",at(0,0,.191*s),at(0,0,.241*s),.094*size,16)
        g.ring("Bronze",at(0,0,.231*s),Z,.093*size,.0042*size,17,5)
    g.tube("Cypress",at(0,0,.218),at(0,0,2.408),.006*size,7)
    g.build()
    if main:
        lamp(name+" beam",at(.109,-.142,-.096),7.91,"ffca84",.212,H,'POINT')


def steam():
    mat=node_material("Water vapour")
    n=Nodes(mat)
    coord=n.node("TexCoord",-1326,37).outputs["Generated"]
    centre=n.vec("SUBTRACT",coord,(.5,.5,.5),-1095,360)
    radius=n.vec("LENGTH",centre,None,-881,344)
    generator=n.node("TexNoise",-957,-57,{"Scale":4.7,"Detail":2.79,"Roughness":.573,
                                         "Distortion":.862,"Vector":coord})
    generator.noise_dimensions="4D"
    for f,val in ((1,0),(524,1.55),(1008,2.94)):
        scalar(generator.inputs["W"],val,f)
    weighted=n.math("MULTIPLY",radius,.83,-596,316)
    blend=n.math("SUBTRACT",generator.outputs["Fac"],weighted,-412,154)
    density=n.node("MapRange",-162,43,{"Value":blend,"From Min":.16,"From Max":.536,
                                         "To Min":0,"To Max":.674}).outputs[0]
    volume=n.node("VolumeScatter",74,119,{"Color":rgb("e8f4fd"),"Anisotropy":.33,"Density":density})
    n.material(volume.outputs[0],326,111,True)
    for j,(p,size) in enumerate([((-.386,-.804,.535),(.36,.66,.844)),
                                 ((-.156,-1.42,.542),(.492,.84,.903)),
                                 ((.57,-.192,.039),(.31,.221,.197)),
                                 ((-.184,.177,.377),(.35,.294,.742))]):
        g=Mesh(f"Plume {j+1}")
        g.oval(mat.name,(0,0,0),size,12,8)
        ob=g.build()
        for i in range(9):
            f=i*126+1
            place(ob,V(p)+V((sin(1.4*i+j)*.071,.075*cos(i+j),.028*sin(1.6*i+j))),f)
        ob.visible_shadow=False
        ob.visible_diffuse=False
        ob.visible_glossy=False


def atmosphere():
    sky("1c2a44",.218,1,1008)
    lantern("Paper light",ST["lantern"],.818,True)
    for i,p in enumerate(((-1.121,-1.373,.927),(-2.003,-.359,1.008),(-1.744,.93,1.001),
                          (-1.171,2.51,.868),(1.881,2.678,1.276))):
        lantern(f"Receding light {i+1}",p,.72)
    lamp("Moon",ST["moon"],173,"96c7ff",1.923,H)
    lamp("Lantern bounce",(.556,.061,.787),10.9,"ffcc94",.53,H)
    lamp("Over the wall",(-1.812,1.039,2.257),86,"9fb9eb",2.08,C)
    lamp("Sky fill",(1.846,-1.394,1.513),20.4,"729ecc",1.39,H)
    glaze=lamp("Lantern on the path",(1.164,.051,1.72),51,"ffdbad",.86,(0,.74,1.337))
    vis(glaze,481,1008)
    wash=lamp("Light through the shutters",(-2.264,1.816,2.11),47,"ffb666",1.01,C+Z*.694)
    vis(wash,481,1008)
    steam()


def faces(rig,words):
    """Timed viseme envelopes, with a short vowel hold and a soft jaw release."""
    tracks=defaultdict(dict)
    for s,e,syllables in words:
        dt=(e-s)/len(syllables)
        for i,(vis,amount) in enumerate(syllables):
            t=frame(s+dt*i)
            peak=frame(s+(i+.5)*dt)
            q=frame(s+(i+1)*dt)
            keys=tracks["viseme_"+vis]
            for fi,v in ((t-1,0),(peak,amount),(q+1,0)):
                keys[fi]=max(keys.get(fi,0),v)
    for name,keys in tracks.items():
        shape(rig,name,sorted(keys.items()))


def yuzu():
    rig=portrait.yuzu()
    for f in range(1,1009,16):
        phase=f*tau/119
        breath=sin(phase)+.13*sin(phase*2)
        purr=exp(-((f-109)/29)**2)
        bone(rig,"spine",f,(.003*breath,0,0),offset=(0,.003*breath,0),
             scale=(1+.012*breath+.013*purr,1+.009*breath,1+.017*breath))
        bone(rig,"neck",f,(-.009*breath,.007*sin(f/61),0))
    for t,tilt,turn,roll in ((0,.034,.018,0),(4,.047,.023,.008),(6,.023,.017,0),
                             (12,.019,.013,-.018),(15,.027,.039,.004),(20,.018,.02,.013),
                             (24,.017,.023,.009),(28,.017,.023,.009),(30.6,.032,.019,.013),
                             (31.34,.119,-.012,.024),(32.51,.219,-.04,.05),(34.1,.199,-.036,.036),
                             (35.46,.279,-.081,.083),(36.1,.249,-.069,.05),
                             (37.23,.268,-.059,.061),(37.69,.199,-.087,.081),
                             (38.3,.259,-.073,.019),(38.95,.122,-.084,-.114),
                             (39.5,.02,-.159,-.371),(40.14,-.147,-.367,-.083),
                             (41.4,-.153,-.494,-.035),(42,-.134,-.517,-.023)):
        bone(rig,"head",frame(t),(tilt,turn,roll))
    for side,s in ((1,"Right"),(-1,"Left")):
        blinks=[(0,.51),(4,.64),(5,.79),(7,.326),(12,.371),(14,.431),(16.8,.348),
                (17.057,1),(17.35,.83),(18.02,.281),(20,.58),(23,.46),(25.1,.61),(30.88,.63),
                (31.46,.42),(32.4,.14),(34,.37),(35.4,.21),
                (36.45,.45),(36.7,1),(36.91,.73),(37.3,.52),(37.95,.48),
                (38.98,.67),(39.27,1),(39.59,.29),(40.1,.03),(41,.17),(42,.19)]
        shape(rig,"eyeBlink"+s,[(frame(t),w) for t,w in blinks])
        shape(rig,"mouthSmile"+s,[(frame(t),v) for t,v in
                                   ((0,.2),(5.3,.43),(8,.11),(17,.19),(31,.059),(32,0),(42,0))])
        keyname="ear_R" if side>0 else "ear_L"
        for t in (0,3.13,3.41,3.77,14.4,14.63,14.91,30.86,31.33,31.77,36.72,37,37.27,41.9):
            a=.156*side if t in (3.41,14.63,31.33,37) else 0
            bone(rig,keyname,frame(t),(a*.481,a,.292*a))
    faces(rig,[(37.23,37.73,[("FF",.53),("aa",.498),("ih",.369),("FF",.349)]),
               (37.8,38.308,[("PP",.72),("oh",.569),("RR",.318)]),
               (38.43,39.16,[("PP",.7),("ih",.428),("nn",.31),("ih",.278),("DD",.362),("SS",.43)])])
    return rig


def balance(rig):
    sphere=orange("The bath orange",H+Z*.2,R)
    prime=H+V((0,-.0312,.12402+R*.825))
    intended=H+V((0,-.0312,.12402+R*.825))
    for f in range(1,frame(38.5),8):
        bpy.context.scene.frame_set(f)
        seat=point(rig,"balance")
        centre=seat+Z*(R*.828)
        # Tiny correcting shifts keep the fruit over the same place as he breathes.
        centre.x*=.53
        centre.y=centre.y*.67+intended.y*.33
        place(sphere,centre,f,(.021,-.029,-.353))
    origin=V((.173,-.505,.302))
    start=39.78
    drop=CUES["orange"]-start
    launch=(O+Z*R*.923-origin+Z*.5*ST['gravity']*drop*drop)/drop
    for t,p,angle in ((38.5,prime,-.029),(38.88,prime+X*.017,-.19),(39.17,prime+X*.053,.473),
                      (39.47,prime+X*.094-Z*.018,.947),(39.674,origin-X*.042+Z*.038,1.685)):
        place(sphere,p,frame(t),(0,angle,-.353))
    for i in range(7):
        t=drop*i/6
        p=origin+launch*t-Z*.5*ST['gravity']*t*t
        place(sphere,p,frame(start+t),(.042*i,2.172+4.8*t,-.353))
    for t,h,angle in ((40.06,-.034,3.74),(40.171,-.057,3.94),(40.354,.013,4.163),
                      (40.61,.041,4.237),(40.91,.017,4.219),(41.23,.029,4.243),
                      (41.668,.028,4.468),(42,.022,4.512)):
        p=O+V(((t-40)*.129,-.028*(t-40),h))
        place(sphere,p,frame(t),(.362,angle,-.42))
    return sphere


def round_crown(ob):
    """Round the film of water and its lip without changing the splash motion."""
    import bmesh
    config=ST["crown"]
    count,tracks,radial=config["stations"],config["tracks"],config["radial"]
    mesh=ob.data
    points=[v.co.copy() for v in mesh.vertices]
    assert len(points)==count*tracks+(count+1)*radial
    for track in range(1,tracks):
        base=track*count
        for i in range(count):
            left=points[base+(i-1)%count]
            right=points[base+(i+1)%count]
            mesh.vertices[base+i].co=points[base+i].lerp((left+right)/2,config["surface_tension"])
    for i in range(count+1):
        top=count*(tracks-1)+i%count
        for j in range(radial):
            index=count*tracks+i*radial+j
            offset=points[index]-points[top]
            mesh.vertices[index].co=mesh.vertices[top].co+offset*(config["rim_m"]/config["tube_m"])
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=config["weld_m"])
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    smooth=ob.modifiers.new("Surface tension",'SUBSURF')
    smooth.levels=smooth.render_levels=config["levels"]
    smooth.subdivision_type='CATMULL_CLARK'
    smooth.boundary_smooth='ALL'


def spray():
    rng=Random(7611)
    crest=materials.studio_material("Thin water","a8c7d6",.123)
    surf=crest.node_tree.nodes["Principled BSDF"]
    surf.inputs["Transmission Weight"].default_value=.811
    surf.inputs["IOR"].default_value=1.334
    surf.inputs["Alpha"].default_value=.536
    surf.inputs['Coat Weight'].default_value=.337
    g=Mesh("First ring")
    rows=[]
    crown=ST["crown"]
    for h,w in ((0,.056),(.028,.079),(.053,.098),(.074,.117)):
        ring=[]
        for i in range(crown['stations']):
            a=i*tau/crown['stations']
            p=(X*sin(a)+Y*cos(a))*w+Z*h
            p.z+=h*(sin(a*9)+.21*sin(18*a)+.43*cos(23*a)+.51*cos(5*a)+rng.uniform(-.31,.47))*.211
            p.x+=h*.069*sin(16*a)
            p.y-=h*.073*cos(11*a)
            ring.append(p)
        rows.append(ring)
    g.rows(crest.name,rows,flip=True)
    g.line(crest.name,rows[-1],crown["tube_m"],n=crown["radial"],loop=True)
    ob=place(g.build(),O)
    round_crown(ob)
    onset=frame(CUES['orange'])
    for i,d in ((-2,.0001),(0,.146),(2,.91),(4,1.284),(7,1.598),(10,1.87)):
        place(ob,None,onset+i,scale=(d,d,max(.0001,1.21-abs(i-3)*.25) if i>=0 else .0001))
    vis(ob,onset,onset+11)
    for i in range(42):
        g=Mesh(f"Steam bead {i:02d}")
        a=rng.random()*tau
        r=rng.uniform(.0019,.0059)
        g.oval(crest.name,(0,0,0),(r,r,r*1.35),8,6)
        direction=X*cos(a)+Y*sin(a)
        start=O+direction*.081
        speed=direction*rng.uniform(.119,.582)+Z*rng.uniform(.731,1.451)
        drop=g.build()
        t0=onset+rng.randrange(3)
        for k in range(10):
            t=k/RATE
            place(drop,start+speed*t-Z*.5*ST['gravity']*t*t,t0+k)
        vis(drop,t0,t0+8)


def pacing(rig,action):
    tracks=[fc for layer in action.layers for track in layer.strips for bag in track.channelbags
            for fc in bag.fcurves]
    contacts=[frame(t) for t in CUES["footsteps"]]
    times=[contacts[0]-33,contacts[0]-17]+contacts+[contacts[-1]+16]
    for segment,(f0,f1) in enumerate(zip(times,times[1:])):
        for f in range(f0,f1):
            u=(f-f0)/(f1-f0)
            tick=((segment%2)+u)*16+1
            if f<481: continue
            w=max(0,min(1,(contacts[-1]+7-f)/12))
            drive=V((.02*cos(tick*pi/16),.1875*(len(times)-2-segment-u),0))*w
            place(rig,C+drive,f)
            for curve in tracks:
                if "head" in curve.data_path: continue
                path=curve.data_path
                value=rig.path_resolve(path)
                value[curve.array_index]=curve.evaluate(tick)*w
                rig.keyframe_insert(data_path=path,index=curve.array_index,frame=f)


def colonel():
    name="Marmalade.Biped"
    rig,c=portrait.marmalade(C)
    pacing(rig,bpy.data.actions[name+".walk"])
    for f,theta in ((481,-.26),(559,-.35),(627,-.39),(721,-.34),(752,-.439),
                    (781,-.357),(814,-.332),(837,-.467),(865,-.406),
                    (897,-.39),(933,-.362),(973,-.518),(1008,-.461)):
        bone(rig,"head",f,(theta,.015*sin(f/23),-.036*cos(f/58)))
    for s in ("Left","Right"):
        shape(rig,"eyeBlink"+s,[(481,.049),(711,.13),(719,.98),(727,.042),(807,.177),
                               (893,.136),(964,.18),(967,1),(974,.166),(1008,.044)])
        shape(rig,"browDown"+s,[(481,.14),(721,.26),(804,.339),(862,.476),(942,.14)])
    faces(rig,[(31.15,31.55,[("kk",.42),("aa",.584),("DD",.41),("E",.57),("DD",.266)]),
               (31.98,32.43,[("ih",.37),("ou",.64),("SS",.425),("ou",.57)]),
               (34.12,34.52,[("PP",.67),("aa",.65),("TH",.483)]),
               (34.59,35.001,[("DD",.48),("aa",.57),("ih",.45),("PP",.72),("SS",.379)]),
               (35.07,35.53,[("oh",.596),("FF",.49),("RR",.493)])])
    for t in (23.71,24.03,24.8,25.9,28,30.9,32.6,34.1,35.6,38.3,40.1,42):
        angle=.451 if t<23.9 else .889+.061*sin(t*3)
        bone(rig,"forearm_L",frame(t),(angle,0,.079))
    # The torch and lamp share the wrist bone and the switch timing.
    bpy.context.scene.frame_set(481)
    g=Mesh("Torch","hand_L")
    grip=V(rig.data.bones["hand_L"].head_local)
    d=V((0,.063,-1)).normalized()
    g.tube("Ink black",grip-d*.063,grip+d*.142,.036,14)
    g.tube("Bolt",grip+d*.125,grip+d*.185,(.043,.065),14)
    g.tube("Ink black",grip+d*.179,grip+d*.203,.067,16)
    bulb=materials.studio_material("Torch bulb","ffefd8",.19,.65,.11)
    switch=frame(CUES["torch"])
    power=bulb.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"]
    scalar(power,0,switch-1)
    scalar(power,1.34,switch)
    g.tube(bulb.name,grip+d*.205,grip+d*.209,.06,28)
    g.ring("Bolt",grip+d*.209,d,.061,.0031,26,5)
    for i in range(4):
        g.ring("Bronze",grip+d*.209,d,.022+.0097*i,.00081,28,4)
    g.tube("Bolt",grip+d*.21,grip+d*.213,.016,24)
    filament=materials.studio_material("Torch core","fffcf0",.19,.07,0)
    glow=filament.node_tree.nodes["Principled BSDF"].inputs
    glow["Emission Color"].default_value=rgb("fff1e5")
    scalar(glow["Emission Strength"],0,switch-1)
    scalar(glow["Emission Strength"],9.48,switch)
    g.tube(filament.name,grip+d*.212,grip+d*.216,.012,18)
    vis(g.build(rig),481,1008)
    spotlight=lamp("Flashlight cone",(-.293,.558,.787),0,"feead0",.034,H,"SPOT")
    spotlight.data.spot_size=.438
    spotlight.data.spot_blend=.38
    for f,w in ((switch-1,0),(switch,22),(switch+5,28),(switch+41,19)):
        key(spotlight.data,"energy",w,f)
    hand=rig.pose.bones["hand_L"]
    for f in range(switch-1,1014,3):
        bpy.context.scene.frame_set(f)
        transform=rig.matrix_world @ hand.matrix @ hand.bone.matrix_local.inverted()
        place(spotlight,transform@(grip+d*.246),f)
        focus(spotlight,transform@(grip+d*1.35))
        spotlight.keyframe_insert(data_path="rotation_euler",frame=f)
    # Cooled mist hangs below the torch. Scatter takes the exact lamp
    # direction and cone from the wrist, including the moving switch cue.
    veil=node_material("Spray above the path")
    n=Nodes(veil)
    coord=n.node("TexCoord",-852,42).outputs["Generated"]
    centre=n.vec("SUBTRACT",coord,(.5,.5,.5),-646,102)
    radius=n.vec("LENGTH",centre,None,-456,95)
    density=n.node("MapRange",-204,79,{"Value":radius,"From Min":.027,"From Max":.476,
                                       "To Min":.124,"To Max":0}).outputs[0]
    volume=n.node("VolumeScatter",46,119,{"Color":rgb("eef5ff"),"Anisotropy":.17,"Density":density})
    n.material(volume.outputs[0],302,99,True)
    g=Mesh("Fall of light")
    g.oval(veil.name,(.313,.134,.381),(.364,.752,.483),13,9)
    fog=g.build()
    fog.visible_shadow=False
    vis(fog,481,1008)
    shaft=node_material("Torch steam")
    n=Nodes(shaft)
    fog=n.node("VolumeScatter",107,211,{"Color":rgb("feeed8"),"Anisotropy":.27,"Density":.43})
    n.material(fog.outputs[0],373,213,True)
    g=Mesh("Cut through the steam","hand_L")
    g.tube(shaft.name,grip+d*.24,grip+d*1.227,(.036,.235),22)
    lit=g.build(rig)
    lit.visible_shadow=False
    vis(lit,switch,1008)
    set_interval(c,481,1008)
    # Replacement strands were planted after the character library was
    # appended, so they live alongside the set but still move with the head.
    for child in list(rig.children_recursive):
        vis(child,481,1008)
    return rig


def cameras():
    a=make_cam("F01_Steam")
    centre=H+V((.008,.025,.058))
    direction=V((.71,.704,0)).normalized()
    first,last=ST["dolly"]
    for f,drift in ((1,1.013),(34,.578),(64,.222),(97,.028),(118,0),(288,0)):
        distance=first+(last-first)*(f-1)/287
        origin=centre+direction*distance
        origin.z=.127
        target=centre+V((.706,-.708,-.052))*drift
        pin=IRIS+Y*.011+V((0,.041,.129))*min(1,drift*5)
        shoot(a,f,origin,target,pin)
    linear(a,{"location"})
    b=make_cam("F02_Eye")
    for f,p,subject in ((289,(.821,.125,.246),H+V((.113,.223,.002))),
                        (340,(.822,.107,.248),H+V((.103,.239,.002))),
                        (407,(.829,.052,.243),IRIS),(480,(.837,.026,.242),IRIS)):
        shoot(b,f,p,IRIS+V((-.009,.067,-.028)),subject)
    c=make_cam("F03_Boots")
    for f,p,t in ((481,(.821,.196,.172),(0,1.287,.213)),(521,(.839,.217,.183),(0,1.221,.232)),
                  (563,(.87,.248,.192),(0,.928,.237)),(595,(.909,.177,.228),(0,.88,.391)),
                  (639,(1.052,.238,.473),(0,.914,.875)),(673,(1.067,.192,.849),(0,.867,1.216)),
                  (707,(1.028,-.232,1.016),(0,.867,1.311)),(720,(1.024,-.24,1.036),(0,.849,1.311))):
        shoot(c,f,p,t)
    d=make_cam("F04_Two")
    for f,p,t in ((721,(5.393,.163,1.047),(0,.092,.761)),(939,(4.648,.091,.864),(0,.053,.731)),
                  (940,(1.152,-.364,.119),(.154,-.518,.161)),(987,(1.121,-.278,.089),(.359,-.509,.089)),
                  (988,(4.597,.091,.858),(0,.053,.731)),(1008,(4.53,.091,.855),(0,.053,.731))):
        shoot(d,f,p,t)
    linear(d)
    linear(d.data)
    return a


def build():
    c=collection("01 Spring")
    basin()
    garden()
    pool()
    atmosphere()
    hero=yuzu()
    balance(hero)
    spray()
    colonel()
    first=cameras()
    bpy.context.scene.camera=first
    bpy.context.scene.frame_set(1)
    return c
