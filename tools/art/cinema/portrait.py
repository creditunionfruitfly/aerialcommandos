"""Close-up rig correctives and a separate wet guard-hair groom for the bath."""
import numpy as np

from stage import *
import head
import groom

P=FILM['spring']['portrait']


def resculpt(rig,face,offset,scale):
    """Preserve the deltas of all expression keys, including the 15 speech poses."""
    mesh=face.data
    shape=mesh.shape_keys
    ref,patches=head.face("Commando",False,True)
    count=len(mesh.vertices)
    assert len(ref.verts)==count
    coords=np.array(ref.verts,dtype=float)
    base=coords.copy()
    def region(key):
        return coords[slice(*patches[key])]
    jaw=region('chin')
    jaw[:,0]*=P["jaw_width"]
    jaw[:,2]+=P['jaw_rise']*np.clip((jaw[:,1]-.04)/.103,0,1)
    blink={}
    for sign,s in ((1,'R'),(-1,'L')):
        # Roll each lid over the globe and around both canthi. The edge
        # stays attached to the deeper socket during a blink.
        eye=np.array([.135*sign,.087,.078])
        outward=np.array([.797*sign,.49,.30])
        across=np.array([.524*sign,-.852,0])
        up=np.cross(outward,across)*-sign
        globe=region('eye_'+s)
        width=(globe-eye)@across
        globe-=across*(.152*width[:,None]*np.clip(abs(width[:,None])/.032,0,1)**2)
        delta=np.zeros_like(coords)
        delta[slice(*patches['eye_'+s])]=-outward*.0115
        for part,side in (('upper',1),('lower',-1)):
            lid=region(part+'_'+s)
            sleeve=lid[:76].reshape(19,4,3)
            edge=np.linspace(-1,1,len(sleeve))
            for i,(wide,high,rise) in enumerate(((0,0,0),(.003,-.006,-.001),
                                                   (.013,-.006,-.001),(.021,-.009,-.014))):
                sleeve[:,i]+=across*(edge**3*wide)[:,None]
                sleeve[:,i]+=up*side*(edge**4*high)[:,None]
                sleeve[:,i]+=outward*(edge**2*rise)[:,None]
            w=(lid-eye)@across
            arc=np.sqrt(np.clip(1-(w/.03285)**2,0,1))
            delta[slice(*patches[part+'_'+s])]=-side*up*(.013*arc[:,None])
        # Both lid sleeves share the crease beyond the eye opening.
        top=region("upper_"+s)[:76].reshape(19,4,3)
        bottom=region("lower_"+s)[:76].reshape(19,4,3)
        for i in (0,18):
            seam=(top[i]+bottom[i])*.5
            top[i]=bottom[i]=seam
        blink["eyeBlink"+("Left" if s=="L" else "Right")]=delta
        # The cup is widest at its crown. An asymmetric, rounded point at
        # its base and a recessed helix soften the transition into the neck.
        p=region("ear_"+s)
        d=p-np.array([.146*sign,-.091,.14])
        h=d[:,2]/.052
        p[:,0]-=d[:,0]*(1-P["ear_width"]-.16*h+.12*h*h)
        p[:,0]-=.004*sign
        p[:,1]+=np.tanh(h*3)*.0043+.0021*np.sin(158*d[:,0])
        p[:,2]-=(1-P["ear_height"])*d[:,2]+.008
        p[:,2]+=.0036*np.sin(d[:,0]*119+.3)
        # The nostril is an oblique slit with a raised dorsal rim. Loft it
        # again against the shared skull, then tuck the first row into skin.
        p=region("nostril_"+s)
        rings=[(1.83,-.0041),(1.54,.0007),(1.235,.0038),(.988,.0056),(.776,.0061),
               (.621,.0034),(.47,.0007),(.246,.0009),(.012,.0011)]
        n=len(p)//len(rings)
        for i,(radius,height) in enumerate(rings):
            for j in range(n):
                u=cos(j*tau/n)*radius
                v=sin(j*tau/n)*radius*(1-.199*u)-.112*u*u
                t=.863-.0304*u+.0134*v
                a=sign*(.723+.226*u+.119*v+.046*u*u)
                centre=head.surface(t,a)
                normal=(head.surface(t,a+.001)-centre).cross(head.surface(t+.001,a)-centre).normalized()
                p[i*n+j]=centre+normal*height*(1+.226*v)
    delta=((coords-base)*scale).astype(np.float32)
    values=np.empty((count,3),dtype=np.float32)
    for sk in shape.key_blocks:
        sk.data.foreach_get("co",values.ravel())
        values+=delta
        if sk.name in blink:
            values[:]=(coords+blink[sk.name])*scale+np.array(offset)
        sk.data.foreach_set("co",values.ravel())
    shape.key_blocks["Basis"].data.foreach_get("co",values.ravel())
    mesh.vertices.foreach_set("co",values.ravel())
    mesh.update()
    bpy.context.view_layer.update()
    for name,(tint,roughness,height,grain) in P["skin"].items():
        mat=next(m for m in face.data.materials if m.name.split(".")[0]==name)
        shader=mat.node_tree.nodes.get("Principled BSDF")
        shader.inputs['Base Color'].default_value=(*materials.srgb(tint),1)
        for field in ["Roughness","Base Color","Normal"]:
            for link in list(shader.inputs[field].links): mat.node_tree.links.remove(link)
        skin(mat.name,.516,roughness,height,grain)
    return shape


def mist(rig,face):
    rng=Random(3781)
    # A few larger beads near the tips are visible in the macro focus pull.
    g=Mesh("Dew on the long whiskers")
    for sign,s in ((1,"R"),(-1,"L")):
        group=face.vertex_groups["cheek_"+s].index
        g.bone="cheek_"+s
        tips=[v for v in face.data.vertices if v.co.x*sign>.14 and v.co.y>.54
              and any(w.group==group for w in v.groups)]
        for v in rng.sample(tips,min(len(tips),15)):
            r=rng.uniform(.00117,.00292)
            g.oval("Condensation",v.co-Z*r*.55,(r,r,r*1.22),12,8)
    g.build(rig)


def yuzu():
    rig,c=actor("Commando.Quad",(0,0,0))
    face=next(o for o in rig.children if o.type=="MESH" and o.data.shape_keys)
    for ob in list(rig.children):
        if ".Fur.face." in ob.name:
            bpy.data.objects.remove(ob,do_unlink=True)
    offset=(0,.344,.589)
    scale=.78
    resculpt(rig,face,offset,scale)
    mist(rig,face)
    groom.plant(rig,face,offset,scale,wet=True,density=P['density'],portrait=P)
    shape(rig,"mouthClose",[(1,P["lip_closure"]),(frame(37.1),P["lip_closure"]),
          (frame(37.23),0),(frame(39.16),0),(frame(39.33),P["lip_closure"])])
    place(rig,FILM["spring"]["cadet"])
    return rig


def marmalade(point,finish=None):
    name="Marmalade.Biped"
    rig,c=actor(name,(0,0,0),actions=(name+".walk",))
    face=next(o for o in rig.children if o.type=="MESH" and o.data.shape_keys)
    for ob in list(rig.children):
        if ".Fur.face." in ob.name:
            bpy.data.objects.remove(ob,do_unlink=True)
    offset=(0,.023,1.295)
    scale=.95
    resculpt(rig,face,offset,scale)
    if finish:
        finish(rig,face,offset,scale,"Marmalade",P)
    else:
        groom.plant(rig,face,offset,scale,"Marmalade",density=P["officer_density"],portrait=P)
    place(rig,point,angle=(0,0,pi))
    return rig,c
