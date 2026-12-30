"""A shared, seeded groom. Coarse guard hairs only, swept back from the nose.

Film strands grow on the continuous loft. The cockpit uses the combed guard
hair field as a surface bake to keep subpixel cards out of the pilot camera.
"""
import bpy
from math import tau
import numpy as np
from mathutils import Matrix

from mesh import DESIGN
from head import H

C = DESIGN['characters']
G = C['groom']
COAT = ("Ginger", "Tanned", "Biscuit", "Soot", "Commando.Hide", "Marmalade.Hide")


def unit(v):
    length = np.linalg.norm(v,axis=-1,keepdims=True)
    return v / np.maximum(length,1.e-12)


def roots(mask,count,rng):
    data=mask.data
    data.calc_loop_triangles()
    tri=np.array([t.vertices[:] for t in data.loop_triangles
                  if data.materials[t.material_index].name.rstrip('0123456789').rstrip('.') in COAT], dtype=np.int32)
    p=np.empty((len(data.vertices),3),np.float32)
    n=p.copy()
    data.vertices.foreach_get("co",p.ravel())
    data.vertices.foreach_get("normal",n.ravel())
    points=p[tri]
    area=np.linalg.norm(np.cross(points[:,1]-points[:,0],points[:,2]-points[:,0]),axis=1)
    weights=area.astype(float)
    weights/=weights.sum()
    faces=tri[rng.choice(len(tri),size=count,p=weights)]
    # Uniform barycentric distribution, independent of edge length.
    h=rng.random(count)**.5
    u=rng.random(count)*h
    frac=np.stack((1-h,h-u,u),axis=1)
    r=(p[faces]*frac[...,None]).sum(1)
    normal=unit((n[faces]*frac[...,None]).sum(1))
    anchor=faces[np.arange(count),frac.argmax(axis=1)]
    return r,normal,anchor,p[anchor]


def guides(mask,count,offset,scale=1,wet=False,region='face',portrait=None):
    rng=np.random.default_rng(C["groom_seed"])
    face=region=="face"
    n=count
    p,norm,anchor,bind=roots(mask,n,rng)
    local=(p-np.array(offset))/scale
    x,y,z=local.T
    ax=abs(x)
    sign=np.tanh(x*23)
    if face:
        near_eye=((ax-H["eye"][0])/.039)**2+((y-H["eye"][1])/.053)**2+((z-H["eye"][2])/.029)**2
        near_muzzle=((ax-.058)/.068)**2+((y-.303)/.036)**2+((z-.056)/.043)**2
        chin=((z<-.068)&(y>.112)) | ((z<-.17)&(y>.08))
        brow=np.exp(-((z-.111)/.029)**2-((y-.08)/.09)**2)
        throat=(z<-.158)&(y<.141)
        shade=(z<-.063)&(y<.215)
        side=-sign*(.22+1.4*brow)+.12*np.sin(y*77)
        side+=sign*np.maximum(0,y-.24)*-12
        flow=np.stack((side,-1.0+np.minimum(1,abs(y)*.4),
                       -.23+.28*np.sin(z*13)+.35*brow-.25*chin-.86*throat),axis=1)
        flow[throat,1]=-.48
        cap=np.where(throat,.067,np.where(chin,.041,.045))
        cap=np.where((y>.14)&(z>.005),.032,cap)
        cap=np.where(y>.211,.029,cap)
        cap=np.where(near_eye<2.4,.023,cap)
        lift=np.where(throat,.36,np.where(y>.19,.18,.30))
        keep=(near_eye>.92)&(near_muzzle>1.08)&(y<.331)
        keep &= ~((z>.007)&(y>.274-.061*abs(z)))
        # A shorter comb line feathers into the leathery upper nose.
        cap=np.where((y>.211)&(z>.015),.027*np.clip((.287-y)/.062,.19,1),cap)
        cap=np.where((z>.105)&(y<-.035),.014,cap)
        cap=np.where((z>.08)&(y<-.052)&(ax>.12),.006,cap)
        keep &= ~((z>-.015)&(y>.314)&(ax<.065))
        keep &= ~((abs(z+.073)<.012)&(y>.184)&(ax<.08))
        keep &= ~((y>.18)&(z<-.059)&(z>-.075))
        # Short stubble covers the whisker pads right up to the cleft.
        cap=np.where((y>.213)&(z<.015),.008+.009*np.exp(-((y-.245)/.046)**2),cap)
        if portrait:
            # The film aperture is an ellipse in the local eye plane. Cut it
            # around the lids instead of clearing the entire socket in 3-D.
            dx,dy,dz=ax-.135,y-.087,z-.078
            across=dx*.524-dy*.852
            elev=dz*.952-.258*dx-.158*dy+.091*across
            aperture=(across/.034)**2+(elev/.017)**2
            sock=near_eye<2.1
            keep|=sock & (aperture>1.13)
            fringe=sock & (aperture<4.4)
            cap=np.where(fringe,.012+.002*np.sin(222*y),cap)
            flow[fringe,2]=np.sign(elev[fringe])*.42
            lift=np.where(fringe,.19,lift)
            # Clumps along the cheek are combed back from the nose. Hair on
            # the auricle is much shorter and grows up and over the rim.
            ear=(z>.09)&(y<-.055)&(ax>.104)
            cap=np.where(ear,.013+.006*np.sin(z*90)**2,cap)
            flow[ear,0]=sign[ear]*(ax[ear]-.144)*19
            flow[ear,1]=-.32
            flow[ear,2]=.6+.3*np.sin(ax[ear]*27)
            lift=np.where(ear,.86,lift)
            lift=np.where(chin,.46,lift)
            keep|=chin & (y<.28) & (ax>.071)
            # The guard hair ends just below the sparse, short muzzle stubble.
            stubble=(z>.007)&(y>.259)&(y<.297)&(ax>.069)&(z<.032)
            cap=np.where(stubble,.0035+.004*np.sin(z*75)**2,cap)
            keep|=stubble & (near_muzzle>.88)
    elif region=='body':
        shade=z<-.065
        flow=np.stack((-sign*.08,-np.ones(n),-.39+.11*np.cos(9*y)),axis=1)
        cap=.093-.024*np.exp(-((y-.2)/.14)**2)
        lift=.32+.05*np.cos(x*21)*np.sin(y*17)
        keep=np.ones(n,dtype=bool)
    else:
        shade=z<.16
        flow=np.stack((sign*.21,-.17+np.sin(x*17)*.22,-np.ones(n)),axis=1)
        cap=np.full(n,.038)
        lift=np.full(n,.28)
        keep=np.ones(n,dtype=bool)
    # Remove the component into the skin, then lift the guide from its root.
    curl=np.stack((np.sin(56*y+22*z),np.cos(47*z+22*x),np.sin(45*x-18*y)),axis=1)
    flow += curl * (.19 if wet else .095)
    tangent=unit(flow-norm*(flow*norm).sum(axis=1,keepdims=True))
    across=unit(np.cross(norm,tangent))
    drift=rng.normal(0,.128 if portrait else (.161 if not wet else .056),size=n)
    tangent=unit(tangent+drift[:,None]*across)
    length=cap*rng.uniform(.69,1.23,size=n)
    length*=scale
    lift=lift*rng.uniform(.72,1.42,n)*(.56 if wet else 1)
    rise=length*lift
    halfwidth=rng.uniform(.74,1.43,n)*scale
    side=rng.normal(0,.075,size=n)*length
    if face and portrait and portrait.get("clumps"):
        # Fine groups following neighbouring dry roots catch narrow lines
        # of daylight. A few longer hairs break the silhouette at the cheeks.
        c=portrait["clumps"]
        delta=(np.column_stack((ax,y,z))-c["cheek"])/c["spread"]
        cheek=np.exp(-np.square(delta).sum(axis=1))
        a,b,d=c["phase"]
        locks=np.sin(x*a+z*b+np.cos(y*b))*.58+np.sin(z*d-y*a)*.42
        length*=1+cheek*locks*c["length"]
        halfwidth*=1+cheek*(c["width"][0]+c["width"][1]*locks)
        rise*=1+cheek*(c["lift"]-1)
        selected=(np.arange(n)%c["long_guards"])==0
        rise[selected]*=1+cheek[selected]*(c["crest"]-1)
        halfwidth[selected]*=1+cheek[selected]*(c["crest"]-1)
    rows=[]
    for t in (0,.29,.68,1):
        puff=rise*(t*(1.54-.62*t))-.00032*scale
        arc=t*(1+.054*np.sin(t*np.pi))
        rows.append(p+norm*puff[:,None]+tangent*(length*arc)[:,None]+across*(side*t*t)[:,None])
    strands=np.stack(rows,axis=1)
    return [a[keep] for a in (strands,across,halfwidth,shade,anchor,bind)]



def card_field(size):
    """Combed streaks in the cage UV chart. No detached, edge-on triangles."""
    rng=np.random.default_rng(H["flight"]["seed"])
    strokes=G['cards']*11
    x=rng.random((strokes,1))*size
    y=rng.random((strokes,1))*size
    # Crown and jaw comb in different directions around each eye.
    side=np.sin(tau*x/size)
    flow=.286*side*np.cos(9*y/size)+.103*np.sin(34*x/size)
    brow=np.exp(-((y/size-.441)/.088)**2)
    flow-=side*brow*.46
    flow+=rng.normal(0,.068,size=(strokes,1))
    u=np.arange(45,dtype=float)[None,:]
    t=u/(rng.uniform(.025,.089,(strokes,1))*size)
    v=(y-u).astype(int)
    keep=(v>=0)&(v<size)&(t<1)
    sign=rng.normal(.043,.413,size=(strokes,1))
    stroke=sign*np.minimum(1,t*5)*np.maximum(0,1-t)**.46
    h=x+flow*u+.69*np.sin(y*.12+t*2.61)
    lo=np.floor(h)
    out=np.zeros((size,size))
    for offset,w in ((0,1-h+lo),(1,h-lo)):
        col=(lo.astype(int)+offset)%size
        np.add.at(out,(v[keep],col[keep]),(stroke*w)[keep])
    return np.clip(out,-1.2,1.2)


def strand_material(kind,wet=False):
    name="Guard hair "+kind+(" · wet" if wet else "")
    mat=bpy.data.materials.get(name)
    if mat:
        return mat
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    nodes.clear()
    output=nodes.new("ShaderNodeOutputMaterial")
    hair=nodes.new("ShaderNodeBsdfHairPrincipled")
    hair.location=(-340,0)
    hair.parametrization='MELANIN'
    melanin,red=G["pigment"][kind]
    hair.inputs['Melanin'].default_value=melanin+(.122 if wet else 0)
    hair.inputs["Melanin Redness"].default_value=red
    hair.inputs["Roughness"].default_value=.314 if wet else .426
    hair.inputs["Radial Roughness"].default_value=.337 if wet else .401
    hair.inputs["Coat"].default_value=.34 if wet else .04
    hair.inputs["Random Color"].default_value=.33
    hair.inputs["Random Roughness"].default_value=.17
    mat.node_tree.links.new(hair.outputs[0],output.inputs["Surface"])
    return mat


def attach(ob,mask,anchor,bind):
    """Sample the deformed vertex from the same mask used when planting the roots."""
    geo=ob.data
    stitch=geo.attributes.new("stitch","INT","CURVE")
    stitch.data.foreach_set("value",anchor.astype(np.int32))
    origin=geo.attributes.new("bind","FLOAT_VECTOR","CURVE")
    origin.data.foreach_set("vector",bind.astype(np.float32).ravel())
    mod=ob.modifiers.new("Follow the skin","NODES")
    tree=bpy.data.node_groups.new(ob.name+" Follow","GeometryNodeTree")
    mod.node_group=tree
    tree.interface.new_socket(name="Geometry",in_out="INPUT",socket_type="NodeSocketGeometry")
    tree.interface.new_socket(name="Geometry",in_out="OUTPUT",socket_type="NodeSocketGeometry")
    def node(kind,loc):
        obj=tree.nodes.new(kind)
        obj.location=loc
        return obj
    source=node("NodeGroupInput",(-130,260))
    target=node("NodeGroupOutput",(520,140))
    model=node("GeometryNodeObjectInfo",(-770,150))
    model.transform_space="RELATIVE"
    model.inputs['Object'].default_value=mask
    position=node("GeometryNodeInputPosition",(-770,-145))
    index=node("GeometryNodeInputNamedAttribute",(-770,-255))
    index.data_type="INT"
    index.inputs['Name'].default_value="stitch"
    rest=node("GeometryNodeInputNamedAttribute",(-462,-268))
    rest.data_type="FLOAT_VECTOR"
    rest.inputs['Name'].default_value="bind"
    sample=node("GeometryNodeSampleIndex",(-462,117))
    sample.data_type="FLOAT_VECTOR"
    sample.domain="POINT"
    delta=node("ShaderNodeVectorMath",(-153,51))
    delta.operation="SUBTRACT"
    shift=node("GeometryNodeSetPosition",(165,154))
    for a,b in ((source.outputs[0],shift.inputs["Geometry"]),
                (model.outputs["Geometry"],sample.inputs["Geometry"]),
                (position.outputs["Position"],sample.inputs["Value"]),
                (index.outputs["Attribute"],sample.inputs["Index"]),
                (sample.outputs["Value"],delta.inputs[0]),(rest.outputs["Attribute"],delta.inputs[1]),
                (delta.outputs[0],shift.inputs["Offset"]),(shift.outputs[0],target.inputs[0])):
        tree.links.new(a,b)


def plant(rig,mask,offset,scale=1,character="Commando",wet=False,region="face",density=1,portrait=None):
    count=int(G[region+"_strands"]*density)
    strands,across,width,shade,anchor,bind=guides(mask,count,offset,scale,wet,region,portrait)
    if region=="face":
        bones={"head":~shade, "jaw":shade}
    elif region=="neck":
        bones={"neck":np.ones(len(strands),dtype=bool)}
    elif region=="body":
        bones={"spine":np.ones(len(strands),dtype=bool)}
    else:
        bones={"hips":np.ones(len(strands),dtype=bool)}
    radius=G['fibre_radius']*(1.31 if wet else 1)*min(1.52,density**-.38)
    if portrait:
        radius*=portrait["radius_factor"]
        # Treat the auricles as independent grooms so the root and tip both
        # pivot with every ear twitch, even at macro distances.
        p=(strands[:,0]-np.array(offset))/scale
        ear=(p[:,2]>.084)&(p[:,1]<-.054)&(abs(p[:,0])>.102)
        bones['head']&=~ear
        bones['ear_L']=ear & (p[:,0]<0)
        bones['ear_R']=ear & (p[:,0]>0)
    for bone,take in bones.items():
        n=int(take.sum())
        if not n:
            continue
        name=f"{rig.name}.Fur.{region}.{bone}"
        hair=bpy.data.hair_curves.new(name)
        hair.add_curves([4]*n)
        hair.position_data.foreach_set("vector",strands[take].astype(np.float32).ravel())
        hair.set_types(type='CATMULL_ROM')
        thickness=radius*width[take,None]*np.array([.98,.88,.56,.09])
        hair.attributes.new("radius","FLOAT","POINT").data.foreach_set("value",thickness.astype(np.float32).ravel())
        hair.materials.append(strand_material("throat" if bone=="jaw" else character,wet))
        ob=bpy.data.objects.new(name,hair)
        bpy.context.collection.objects.link(ob)
        ob.parent=rig
        ob.parent_type="BONE"
        ob.parent_bone=bone
        bpy.context.view_layer.update()
        ob.matrix_world=Matrix.Identity(4)
        bpy.context.view_layer.update()
        attach(ob,mask,anchor[take],bind[take])
