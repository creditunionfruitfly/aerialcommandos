"""The first morning at camp. Made bunks and a singularly uneven line."""
from stage import *
from math import floor
import company
import daylight
import portrait
import trainee
import rails


ST=rails.CAMP
WIDTH,LOW,HIGH,HEIGHT=ST["hall"]


def sheets(g,base,i):
    length,width,depth=ST["bedding"]
    g.box("Camp sheet",base,(length,width,depth),bevel=.057)
    # Turn down the cuff over a softly ribbed coverlet. No flat bedsheet cards.
    rows=[]
    for j in range(35):
        row=[]
        x=-length/2+j*1.521/34
        for k in range(27):
            t=(k-13)/13
            y=width*t*.496
            point=.076+.0047*sin(18*x+t*1.123)+.0029*cos(26*x+3.12*t)
            fall=.083*abs(t)**16+.119*(1-j/34)**26
            row.append(base+V((x,y,point-fall)))
        rows.append(row)
    g.rows(lambda j,k:"Camp sheet" if j>30 else "Camp quilt",rows,closed=False,flip=True)
    for k in range(0,26,4):
        g.line("Canteen tin",[row[k] for row in rows[:31]],.0014,4)
    for j in (2,3,24,26,31):
        g.line("Pale towel",rows[j],.0028,4)
    g.oval("Pillow",base+V((.721,0,.126)),(.212,.363,.088),17,10,power=.564,
           orient=rot(Y,-.098))
    g.line("Cotton trim",[base+V((.721+.196*cos(a),.351*sin(a),.148+.017*cos(a)))
                          for a in [j*tau/24 for j in range(24)]],.003,5,loop=True)
    # Folded towels with alternating hem bands and two curved returns.
    center=base+V((-.628,.144,.111))
    cloth=("Sun towel","Pale towel","Rose towel")[i%3]
    for j in range(3):
        p=center+Z*.039*j
        g.oval(cloth,p,(.191,.144,.026),20,9,power=.29)
        for t in (.067,.093):
            g.box("Pool stripe",p+Y*t+Z*.026,(.331,.015,.003),bevel=.001)
    for j in range(2):
        g.tube(cloth,center+V((.177*(-1)**j,-.117,.019+j*.039)),
                     center+V((.177*(-1)**j,.117,.019+j*.039)),.021,8)
    fruit=base+V((-.643,-.164,.153))
    g.oval("Fruit",fruit,(.087,.086,.083),16,9)
    g.oval("Fruit stem",fruit+Z*.081,(.013,.012,.003),7,4)


def bunk(i):
    g=Mesh("Spring cot")
    for side in (-1,1):
        for edge in (-1,1):
            p=V((side*1.01,edge*.463,0))
            g.tube("Bunk metal",p+Z*.029,p+Z*1.847,.025,10)
            g.oval("Pewter",p+Z*1.843,(.029,.029,.024),8,5)
            g.tube("Sidewall",p,p+Z*.054,.039,10)
        for z in (.334,.61,.751,1.315,1.596,1.768):
            g.tube("Bunk metal",(side*1.01,-.452,z),(side*1.01,.452,z),.017,8)
        for y in (-.883,.861):
            g.tube("Bay rail",(y,side*.458,1.375),(y,side*.458,1.673),.015,7)
        g.tube("Bunk metal",(-.883,side*.458,1.671),(.861,side*.458,1.671),.019,7)
    for k,z in enumerate(ST["spring_heights"]):
        base=V((0,0,z))
        for edge in (-1,1):
            g.box("Bunk metal",base+V((0,edge*.429,-.081)),(2.01,.063,.059),bevel=.007)
            for side in (-1,1):
                g.tube("Pewter",base+V((1.012*side,edge*.467,-.081)),
                       base+V((1.044*side,edge*.467,-.081)),.018,7)
        for n in range(19):
            x=-.963+n*.107
            g.tube("Pewter",base+V((x,-.411,-.09)),base+V((x,.411,-.09)),.007,5)
        sheets(g,base,i+k)
    # Bunk ladder and the satchel below it.
    for x in (-.911,-.583):
        g.tube("Bunk metal",(x,.481,.066),(x,.483,1.679),.019,8)
    for j in range(6):
        z=.117+j*.224
        g.tube("Bay rail",(-.911,.48,z),(-.583,.48,z),.016,8)
    g.box("Cargo brown",(-.431,0,.147),(.661,.604,.26),bevel=.039)
    for x in (-.611,-.281):
        g.box("Canteen tin",(x,0,.282),(.061,.548,.018),bevel=.007)
    g.line("Canteen tin",[(-.755,-.117,.17),(-.832,-.107,.114),(-.832,.108,.114),
                          (-.755,.117,.17)],.015,7,steps=2)
    return g.build()


def cots():
    library=[bunk(i) for i in range(3)]
    for j in range(ST["bunk_count"]*2):
        i=j%ST["bunk_count"]
        side=-1 if j<ST["bunk_count"] else 1
        ob=library[j] if j<3 else company.relink(library[j%3].data,"Spring cot")
        p=V((side*ST["bunk_x"],ST["bunk_start"]+ST["bunk_pitch"]*i,0))
        place(ob,p,angle=(0,0,pi if side<0 else 0))
        # Compression and two decreasing returns as the last sleeper gets up.
        if j in (2,6,8,11,15):
            first=1683+2*j
            for n,h in ((0,.987),(4,1.003),(9,.997),(15,1.001),(19,1)):
                place(ob,None,first+n,scale=(1,1,h))


def windows(g,sign):
    x=WIDTH*sign
    g.box("Wall",(x,.413,1.068),(.142,HIGH-LOW,2.163))
    g.box("Dry wood",(x-sign*.063,.413,1.923),(.078,HIGH-LOW,.117),bevel=.013)
    g.box("Wall",(x,.413,4.029),(.142,HIGH-LOW,.941))
    for i,y in enumerate(ST["windows"]):
        p=V((x,y,2.877))
        for side in (-1,1):
            g.box("Wall",p+Y*(1.037*side),(.191,.201,1.559))
            g.box("Camp sheet",p+Y*(.936*side),(.076,.059,1.531),bevel=.012)
            g.box("Vanilla",p+Z*(.683*side),(.19,1.935,.081),bevel=.014)
        screen=Mesh("Outside the hall")
        screen.box("Window glow",p+X*sign*1.267,(.013,2.263,3.739))
        backdrop=screen.build()
        backdrop.visible_shadow=False
        backdrop.visible_diffuse=False
        g.box("Vanilla",p,(.068,.073,1.436),bevel=.009)
        g.box("Vanilla",p+Z*.184,(.062,1.883,.066),bevel=.009)
        for j in range(3):
            g.box("Dry wood",p+Z*(.622-.068*j),(.137,1.889,.024),bevel=.006,
                  orient=rot(Y,-.357*sign))
        if sign<0:
            lamp("Soft morning",p+X*.224,61,"8dc6f1",1.46,(0,y-1.263,1.052))
        else:
            lamp("Sunlit curtain",p-X*.214,151,"ffcc83",1.628,(0,y+1.061,.839))


def speaker(g,p):
    q=p-Y*.216
    g.box("Bunk metal",p,(.173,.221,.201),bevel=.023)
    g.tube("Speakers",p,q,(.087,.13),18)
    rows=[]
    for i in range(7):
        t=i/6
        r=.073+.179*t**1.8
        row=[q+Y*(.053-.232*t)+V((cos(a)*r,0,sin(a)*r)) for a in (j*tau/35 for j in range(35))]
        rows.append(row)
    g.rows("Speakers",rows)
    g.ring("Bay rail",q-Y*.179,Y,.251,.009,31,5)
    g.tube("Ink black",q+Y*.036,q-Y*.134,(.052,.074),21)
    g.oval("Bunk metal",q-Y*.122,(.073,.022,.073),16,7)


def room():
    g=Mesh("Cypress hall")
    landing=V(ST["officer"])
    g.box("Dry wood",landing-Z*landing.z*.5,(1.421,.788,landing.z),bevel=.017)
    g.box("Cedar",landing-Y*.381-Z*.087,(1.42,.042,.147),bevel=.012)
    g.box("Tiles",(0,.395,-.084),(WIDTH*2+.07,HIGH-LOW,.164))
    for j in range(-6,7):
        g.box("Wall",(j*.613,.331,-.002),(.004,HIGH-LOW,.004))
    for j in range(-11,14):
        g.box("Wall",(0,j*.613,-.002),(WIDTH*2,.004,.004))
    for s in (-1,1):
        x=s*.728
        g.box("Apron line",(x,.267,.001),(.027,HIGH-LOW-.414,.002))
        windows(g,s)
        g.box("Dry wood",(s*3.917,.413,3.851),(.188,HIGH-LOW,.268),bevel=.024)
    for y in (LOW,HIGH):
        g.box("Plaster",(0,y,HEIGHT*.5),(WIDTH*2,.103,HEIGHT))
        g.box("Dry wood",(0,y-.063,1.026),(WIDTH*2,.091,.109),bevel=.006)
        for s in (-1,1):
            p=V((1.227*s,y-.066,1.361))
            g.box("Bunk metal",p,(1.448,.077,2.781),bevel=.03)
            for edge in (-1,1):
                g.box("Pewter",p+X*.659*edge,(.051,.102,2.687),bevel=.008)
            for k in range(9):
                g.box("Day steel",p+Z*(.987-.067*k)-Y*.041,(1.071,.054,.021),bevel=.007)
            g.line("Pewter",[p+V((s*.486,-.064,-.221)),p+V((s*.486,-.144,-.214)),
                            p+V((s*.486,-.144,.083)),p+V((s*.486,-.064,.105))],.018,7)
        speaker(g,V((0,y-.159,2.959)))
        # The only device on the wall is the same invented segmented citrus
        # badge used by the buses, not a flag, rank, text or borrowed crest.
        from coach import emblem
        emblem(g,V((0,y-.081,1.896)),X,Z,.351)
    for y in [LOW+.334+i*2.267 for i in range(8)]:
        g.box("Dry wood",(0,y,3.833),(2*WIDTH,.142,.171),bevel=.023)
        for s in (-1,1):
            g.tube("Canteen tin",(s*WIDTH,y,3.857),(0,y,4.921),.051,7)
            g.tube("Pewter",(s*.913,y,3.832),(s*2.561,y,4.228),.029,7)
    g.box("Tin roof",(0,.461,4.957),(2*WIDTH,HIGH-LOW,.211))
    g.build()


def fans():
    for y in (-4.481,.284,5.091):
        g=Mesh("Ceiling fan")
        g.tube("Pewter",Z*.079,Z*1.421,.027,8)
        g.oval("Vanilla",(0,0,0),(.173,.173,.103),22,9)
        g.oval("Window",Z*-.061,(.122,.122,.081),16,8)
        for j in range(4):
            q=rot(Z,j*pi*.5)
            g.tube("Bunk metal",q@(X*.123),q@(X*.293),.028,8)
            g.oval("Dry wood",q@(X*.581),(.338,.108,.017),18,5,power=.524,
                   orient=q@rot(X,.179))
        ob=g.build()
        for f in (1681,1920):
            place(ob,(0,y,3.334),f,(0,0,(f-1681)*.0671+y))
        linear(ob)


def company_line():
    people=company.Class(1681,1920,ST["seed"])
    rng=people.rand
    lo,hi=ST["line"]["marks"]
    count=ST["bunk_count"]
    for j in range(ST["line"]["cadets"]):
        i=j%count
        side=-1 if j<count else 1
        actor,torso,head,legs=people.model(j,day=True)
        height=rng.uniform(.842,1.143)
        stagger=.093 if side<0 else -.081
        lane=ST["bunk_start"]+i*ST["bunk_pitch"]+stagger
        y=lane+rng.uniform(-.138,.123)
        x=side*rng.uniform(lo,hi)
        # Open the last two left marks to keep a sight line to the whistle.
        if side<0 and i>=count-2:
            x=min(x,-ST["line"]["rear_marks"][i-count+2])
        angle=pi-side*rng.uniform(-.117,1.347)
        a=rot(Z,angle)
        delay=rng.randrange(0,6)+i*2
        # Settle in two to five heel drops. Each student comes to a stop
        # independently; the foot in support remains on the floor.
        beats=rng.randint(2,5)
        stride=rng.uniform(7.9,11.9)
        first=frame(ST["line"]["shuffles"][0 if side<0 else 1])+delay
        start=V((side*rng.uniform(.886,1.331),y+rng.uniform(-.081,.069),0))
        end=V((x,y,0))
        marks=[first+k*stride for k in range(beats+1)]
        step=ST["line"]["heel"]
        def location(t):
            t=max(0,min(1,t/beats))
            return start.lerp(end,t*t*(3-2*t))
        for frame_number in range(1679,round(marks[-1])+6,2):
            t=max(0,min(beats,(frame_number-first)/stride))
            p=location(t)
            bob=.027*sin(t*pi)**2
            shift=.024*sin(t*pi)
            place(actor,p,frame_number,(0,0,angle),height)
            place(torso,(shift,0,bob),frame_number,(.061*cos(t*pi),.073*sin(t*pi),.043*sin(t*pi)))
            for k,limbs in enumerate(legs):
                sign=k*2-1
                u=floor((t-k)*.5)*2+k
                progress=min(1,max(0,t-u))
                # The trailing heel joins the other even with an odd step count.
                p0=location(u-1 if u>0 else 0)
                p1=location(u+1 if u<beats-2 else beats)
                delta=p0.lerp(p1,progress*progress*(3-2*progress))-p
                if t>=beats:
                    delta=V((0,0,0))
                h=step*sin(progress*pi)*.516
                heel=a.inverted()@delta/height+V((.139*sign,.02*sign,.101+h))
                company.skeleton(limbs,V((.126*sign+shift,.01,.544+bob)),heel,frame_number,sign)
        # Small, unrelated corrections to the left/right instruction over the PA.
        for t,turn in ((73,0),(74.2,.113),(74.91,-.136),(76,0),(77,.077),(80,.006)):
            f=max(marks[-1]+6,frame(t)+rng.randrange(-4,6))
            place(torso,None,f,(-.033*cos(t+i),.053*sin(t+side),turn+rng.uniform(-.13,.143)))
        linear(actor)


def whistle():
    rig,c=portrait.marmalade(ST["officer"],daylight.plant)
    for f,turn,pitch in ((1681,-.044,-.031),(1691,.018,-.09),(1731,-.145,-.036),
                         (1803,.191,-.046),(1856,-.218,-.111),(1891,-.271,-.158),(1920,.025,-.011)):
        bone(rig,"head",f,(pitch,turn,.013))
        bone(rig,"ear_R",f,(.124*sin(f),-.114,.073))
        bone(rig,"ear_L",f,(.154*cos(f),.121,-.037))
        bone(rig,"spine",f,(pitch*.36,turn*.316,.007))
    for side in ("Left","Right"):
        shape(rig,"eyeBlink"+side,[(1681,.181),(1743,.151),(1747,.973),(1751,.114),
                                     (1832,.108),(1836,.953),(1841,.281),(1920,.219)])
    onset=ST["line"]["whistle"]
    f=frame(onset)
    for when,w in ((f-6,0),(f,.81),(f+9,1),(f+18,.16),(f+29,0)):
        bone(rig,"jaw",when,(-.083*w,0,0))
    g=Mesh("Whistle")
    center=V((0,0,0))
    g.ring("Pewter",center+Z*.049,X,.015,.0034,14,5)
    g.tube("Citrus",center-X*.023,center+X*.023,.043,19)
    for side in (-1,1):
        g.ring("Pewter",center+X*side*.023,X,.039,.004,15,5)
    g.box("Citrus",center+V((0,.018,-.052)),(.043,.039,.092),bevel=.009)
    g.box("Ink black",center+V((0,.039,-.039)),(.028,.004,.017),bevel=.002)
    whistle=parent(g.build(),rig)
    cold=V((.003,.312,.841))
    hot=V((.005,.391,1.191))
    tie=Mesh("Braided cord")
    high=Mesh("Raised")
    for side in (-1,1):
        for mesh,p,angle in ((tie,cold,0),(high,hot,-1.743)):
            mesh.line("Textile",[(.146*side,-.037,1.077),(.157*side,.116,1.069),
                       (.098*side,.221,.978+(.162 if mesh is high else 0)),
                       p+rot(X,angle)@(Z*.049)],.006,6,steps=4)
    rope=parent(tie.build(),rig)
    rope.shape_key_add(name="Basis")
    lift=rope.shape_key_add(name="Lift")
    for point,target in zip(lift.data,high.verts):
        point.co=target
    for t,w in ((70,1),(onset,1),(onset+.368,1),(onset+.89,.411),(onset+1.16,0),
                (onset+1.38,.073),(onset+1.55,0),(72,.026),(72.323,0),(80,0)):
        place(whistle,cold.lerp(hot,w),frame(t),(-1.743*w,0,0))
        key(lift,"value",w,frame(t))
        for s,side in (("L",-1),("R",1)):
            u=V((.296*side,.068,.554))
            grip=V((.089*side,.324,1.131))
            weight=w if side>0 else .024
            trainee.solve(rig,s,side,frame(t),u.lerp(grip,weight),
                          V((-.097*side*weight,.076,-.131+.203*weight)))
    return rig


def lights():
    sky("99bcce",.354,1681,1920)
    for m in ("Pillow","Linen","Cotton trim","Camp quilt","Camp sheet"):
        skin(m,.271,.726,.0028,116)
    skin("Dry wood",.369,.358,.007,18)
    lamp("Through the open panes",(11,-6,6.147),2.043,"ffcb89",.043,
         (0,0,.106),"SUN")
    lamp("Fort blue",(0,-2.051,3.109),163,"9cc9fc",2.571,(.174,2.881,1.149))
    lamp("Aisle",(-.521,3.106,3.214),109,"ffc995",1.753,(.123,6.282,1.096))
    lamp("Back wall",(1.219,7.337,3.161),123,"ffda71",1.173,(.16,5.591,1.16))


def build():
    c=collection("07 Barracks")
    lights()
    room()
    cots()
    fans()
    trainee.cadet(False,daylight.plant)
    company_line()
    whistle()
    rails.barracks()
    return c
