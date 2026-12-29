"""The rest of the class. Shared head, blink, grip and linked walk components."""
from stage import *
from math import floor,sqrt
import head
import trainee
import rails


def get_materials():
    """A standalone road unit needs only the original head's material slots."""
    names={"Shadow","Lid","Tanned","Biscuit","Leather","Iris","Obsidian","Glint","Nose",
           "Ginger","Tongue","Soot","Teeth","Butter","Commando.Hide"}
    missing=names-set(bpy.data.materials.keys())
    if missing:
        with bpy.data.libraries.load(str(ROOT/"art/characters/cast.blend"),link=False) as (src,dst):
            dst.materials=[m for m in src.materials if m in missing]


def relink(data,name):
    ob=bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(ob)
    return ob


class Class:
    def __init__(self,first,last,seed):
        self.first,self.last=first,last
        self.rand=Random(seed)
        self.samples={}
        get_materials()

    def mesh(self,key,fn,*args):
        if key not in self.samples:
            ob=fn(*args)
            self.samples[key]=ob.data
            return ob
        return relink(self.samples[key],self.samples[key].name)

    def model(self,who,seat=False,driver=False,day=False):
        root=empty("Relief driver" if driver else "Student",(0,0,0))
        coat=who%4
        b=self.mesh(("body",coat,driver,day),torso,coat,driver,day)
        b=parent(b,root)
        actor=self.mesh(("face",who%7),self.sculpt,who%7)
        parent(actor,b,(0,.037,1.246))
        actor.scale=(.921+.039*(who%4),1.043-.044*(who%3),.946+.043*(who%4))
        a=self.rand.uniform(-.224,-.076) if not driver else -.068
        tilt=self.rand.uniform(-.182,.182)
        sway=self.rand.uniform(-.218,.218)
        look=self.rand.uniform(-.79,-.094) if seat and not driver else 0
        phase=self.rand.random()*tau
        for f in range(self.first,self.last+51,19):
            s=f/37+phase
            pitch=a+.041*sin(s*1.81)+.12*sin(s)
            if not driver and seat:
                pitch-=.115+.128*sin(s*1.3)
            place(actor,None,f,(pitch,tilt+.094*sin(s),sway+look+.175*cos(s*1.71)))
        legs=[]
        if seat:
            folded=self.mesh(("knees",),knees)
            parent(folded,root)
        if not seat:
            for side in (-1,1):
                members=[self.mesh(("leg",i),leg,i) for i in range(3)]
                legs.append([parent(ob,root) for ob in members])
        return root,b,actor,legs

    def sculpt(self,i):
        g,patches=head.face()
        g.name="Sleepy profile"
        dims=[(1,.98),(1.115,1.03),(.993,.99),(.921,1.01),(1.056,.975),(.948,.956),(1.021,.963)]
        snout,upper=dims[i]
        for j,(x,y,z) in enumerate(g.verts):
            g.verts[j]=(x*(1+.331*(snout-1)),y+(snout-1)*max(0,y-.089),z*upper)
        # Chin comes up to the whisker pad, even with the head tilted forward.
        for j in range(*patches["chin"]):
            x,y,z=g.verts[j]
            g.verts[j]=(x*1.065,y,z+.012*min(1,max(0,(y-.04)*8)))
        ob=g.build()
        ob.shape_key_add(name="Basis")
        blink=ob.shape_key_add(name="Heavy lids")
        for s,side in (("L",-1),("R",1)):
            for part,v in (("upper",-Z*.0127),("lower",Z*.012),("eye",-side*X*.016)):
                for j in range(*patches[part+"_"+s]):
                    blink.data[j].co+=v
        rng=Random(i+141)
        f=self.first-22
        level=.612 if i==5 else rng.uniform(.218,.471)
        while f<self.last+14:
            for dt,value in ((0,level),(3,1),(5 if i!=5 else 17,.971),(22,level)):
                key(blink,"value",value,f+dt)
            f+=rng.randint(54,137)
        return ob

    def seats(self,bus,number,travel):
        """The lead door stays clear. Place the dashboard driver behind the wheel."""
        places=[(0,-1),(1,1),(3,1),(5,-1)] if not travel else [
            (0,1),(1,1),(2,1),(4,1),(5,1),(0,-1),(2,-1),(3,-1),(4,-1)]
        for i,(seat,side) in enumerate(places):
            if number>0 and i>4:
                break
            who=number*11+i+1
            passenger,body,face,_=self.model(who,True)
            lean=self.rand.uniform(.016,.097)
            body.rotation_euler.y=side*lean
            height=self.rand.uniform(.971,1.071)
            parent(passenger,bus,(.761*side,rails.BUS["windows"][seat]+.043,.542))
            place(passenger,None,angle=(.056,0,-side*.126),scale=height)
        driver,_,_,_=self.model(0,True,True)
        parent(driver,bus,(-.611,2.791,.527))
        place(driver,None,angle=(-.073,0,0),scale=1.063)


def torso(i,driver,day):
    g=Mesh("Camp shirts")
    shirt=("Cotton blue","Cotton green","Cotton red","Textile")[i]
    towel=("Rose towel","Sun towel","Pale towel","Cotton")[i]
    skin=("Warm hide","Cool hide","Warm hide","Ginger")[i]
    collar="Vanilla" if i%2 else "Pool stripe"
    g.oval(shirt,(0,0,.781),(.278,.229,.342),21,12,power=.693)
    g.oval("Cotton green",(0,0,.54),(.254,.218,.148),18,10,power=.8)
    g.oval(skin,(0,.022,1.092),(.157,.138,.166),16,10)
    for j in range(4):
        g.oval("Vanilla",(0,.201,.971-j*.052),(.009,.011,.01),7,4)
    for side in (-1,1):
        g.line(collar,[(.133*side,-.121,1.069),(.144*side,.126,1.039),(.062*side,.207,1.017),
                       (.036*side,.211,.986)],.018,6,steps=3)
        shoulder=V((.227*side,.022,.986))
        elbow=V((.289*side,.132,.777 if not driver else .844))
        hand=V((.206*side,.328 if not driver else .493,.778 if not driver else .896))
        g.line(shirt,[shoulder+Z*.062,shoulder,(shoulder+elbow)*.5,elbow],
               [.06,.109,.092,.083],13,steps=3)
        g.ring(collar,elbow.lerp(shoulder,.146),elbow-shoulder,.085,.007,14,5)
        g.line(skin,[elbow,(elbow+hand)*.5+X*.018*side,hand],
               [.075,.078,.054],12,steps=2)
        g.oval("Soot",hand,(.072,.077,.066),11,7)
        for j in range(4):
            g.oval("Nose",hand+V((side*(-.028-.019*j),.033,.042-.021*j)),
                   (.026,.036,.018),9,5,orient=rot(X,-.41))
    if not driver:
        trainee.towel(g,(0,.281,.805),towel,.046,.373,.095,False)
        g.oval("Fruit",(.071 if i%2 else -.081,.294,.951),(.082,.081,.081),18,12)
        g.oval("Fruit stem",(.071 if i%2 else -.081,.294,1.029),(.012,.013,.005),8,4)
    return g.build()


def knees():
    g=Mesh("Seated legs")
    for s in (-1,1):
        x=s*.126
        p=V((x,0,.551))
        q=V((x*1.19,.262,.538))
        u=V((x*1.14,.309,.241))
        g.line("Cotton green",[p,q,u],[.126,.109,.09],12,steps=3)
        g.oval("Sidewall",u+Y*.047-Z*.067,(.097,.152,.029),13,6,power=.577)
        g.oval("Leather",u+Y*.047-Z*.022,(.093,.143,.064),13,6,power=.731)
    return g.build()


def leg(i):
    """Segment's local Z runs downward along the shin or thigh."""
    g=Mesh(("Knee","Ankle","Boot")[i])
    if i<2:
        g.oval("Cotton green",Z*.113,(.111-i*.014,.124-i*.02,.183),13,9,power=.74)
        g.ring("Cotton green",Z*.195,Z,.096-i*.016,.016,14,5)
    else:
        g.oval("Sidewall",Y*.046-Z*.066,(.091,.147,.034),14,6,power=.542)
        g.oval("Leather",Y*.047-Z*.034,(.094,.148,.066),14,8,power=.743)
        g.tube("Heel",Z*-.036,Z*.083,.091,12)
        g.ring("Box lining",Z*.056,Z,.092,.011,13,6)
    return g.build()


def skeleton(members,hip,ankle,f,side,turn=0):
    a,b,shoe=members
    axis=(ankle-hip)
    h=max(.061,sqrt(max(.003,.236**2-axis.length_squared*.25)))
    bend=V((side*.169,1,0))
    pole=bend-axis*bend.dot(axis)/axis.length_squared
    joint=hip+axis*.5+pole.normalized()*h
    for ob,p,q in ((a,hip,joint),(b,joint,ankle)):
        unit=(q-p).normalized()
        # Choose the negative Z pole to avoid a discontinuity at a straight knee.
        angle=(-Z).rotation_difference(unit)@rot(X,pi)
        ob.rotation_mode="QUATERNION"
        if ob.rotation_quaternion.dot(angle)<0:
            angle.negate()
        key(ob,"rotation_quaternion",angle,f)
        key(ob,"location",p,f)
        key(ob,"scale",(1,1,(q-p).length/.234),f)
    place(shoe,ankle,f,(0,0,turn+side*-.055))


def shuttle(distance,offset):
    """Walk, turn, climb three individual steps, then turn into the aisle."""
    y=rails.GROVE["door"][1]
    x=rails.GROVE["cadet"][0]+offset
    stops=[(-6.3,(x,y-6.3,0,0)),(-.338,(x,y-.338,0,0)),
           (-.081,(x-.044,y-.081,0,.419)),(.176,(x-.176,y+.083,0,1.433)),
           (.497,(1.502,y+.126,0,pi/2)),(.782,(1.295,y+.126,.331,pi/2)),
           (.955,(1.125,y+.126,.489,pi/2)),(1.128,(.966,y+.126,.645,pi/2)),
           (1.464,(.585,y+.126,.665,pi/2)),(1.933,(.143,y-.056,.675,2.599)),
           (2.218,(.017,y-.426,.675,pi)),(4.918,(.03,y-3.126,.675,pi))]
    for (a,p),(b,q) in zip(stops[:-1],stops[1:]):
        if distance<=b:
            return V(p).lerp(V(q),max(0,(distance-a)/(b-a)))
    return V(stops[-1][1])


def boarding(company):
    queue=rails.GROVE["queue"]
    for i,mark in enumerate(queue["start"]):
        student,b,face,legs=company.model(i+2)
        height=company.rand.uniform(.921,1.077)
        drift=company.rand.uniform(-.167,.199)
        pace=queue["pace"]
        stride=queue["stride"]
        def position(beat):
            path=shuttle(beat*stride,drift)
            return V(path[:3]),path.w
        start=company.first
        end=company.last
        for f in range(start,company.last+2,2):
            value=mark+(f-start)*pace/RATE
            if value>3.536:
                end=f
                break
            beat=value/stride
            p,a=position(beat)
            angle=rot(Z,a)
            place(student,p,f,(0,0,a),height)
            sway=sin(pi*beat)*.023
            z=.022*sin(pi*beat)**2
            place(b,(sway,0,z),f,(-.029,.033*cos(pi*beat),.063*sin(pi*beat)))
            for j,limbs in enumerate(legs):
                side=j*2-1
                u=beat+.477
                anchor=floor((u-j)*.5)*2+j
                step=max(0,u-anchor-.941)/1.059
                left,t0=position(anchor)
                right,t1=position(anchor+2)
                shift=V((side*.134,.004,.10))*height
                left+=rot(Z,t0)@shift
                right+=rot(Z,t1)@shift
                advance=step*step*(3-2*step)
                target=left.lerp(right,advance)
                target.z+=sin(pi*step)*(.071+max(0,right.z-left.z)*.36)
                ankle=angle.inverted()@(target-p)/height
                skeleton(limbs,V((.129*side+sway,0,.541+z)),ankle,f,side,t0+(t1-t0)*advance-a)
        for ob in student.children_recursive:
            vis(ob,start,end)
        linear(student)
