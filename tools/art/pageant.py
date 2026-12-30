"""Three original flight rigs. Build with Blender, then install via pnpm art.

    blender -b --factory-startup --python-exit-code 1 -P tools/art/pageant.py -- --publish

Each bag is drawn in units of its collision radius. No source images are sampled.
"""
import argparse
import json
import sys
from pathlib import Path
from math import cos, sin, pi, tau, radians

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

import bpy
import numpy as np
from mathutils import Vector as V
from mesh import (Mesh, X, Y, Z, ROOT, TEMP, reset, rot, samples, signed, skeleton, pose,
                  save, sidecar, export_glb)
import materials
import review
import tangent
from vessels import (crew, trim, fan, seam, vinyl, SIDES, EGG, PEEL, CREAM, DUSK, DARK, WATER,
                     FUR, DATA)

PANEL = 'Panel'
STYLE = DATA['pageant']
ZONE = DATA['theater']


def panel(name):
    """Heat-pressed film, changing gloss at the flexible welt and the raised stitch."""
    rng = np.random.default_rng(STYLE['seed'])
    n = STYLE['texels']
    v, u = np.mgrid[:n, :n] / n
    spec = np.exp(-np.square(np.sin(u*pi*6)*8))
    welt = np.exp(-np.square(np.sin((v+.032)*pi*2)*10))
    stitch = np.exp(-np.square(np.sin((v+.011)*pi*2)*28))*(np.cos(tau*u*29) > .07)
    wear = np.clip(rng.normal(.29, .19, (n,n))+.21*np.sin(tau*(u+2*v)), 0, 1)
    falloff = 1 - STYLE['fade']*wear - STYLE['seam']*(.45*spec + welt) + .15*stitch
    albedo = np.array(materials.srgb(STYLE['panel_color'][name])) * falloff[...,None]
    gloss = STYLE['panel_roughness']*(.67 + .59*wear + .41*welt + .63*stitch + .29*spec)
    orm = np.stack([np.ones_like(gloss), gloss, np.zeros_like(gloss)], axis=2)
    diffuse = materials.bitmap(name+'_laminate', albedo)
    rough = materials.bitmap(name+'_piping', orm, True)
    finish = materials.studio_material(PANEL, STYLE['panel_color'][name])
    finish.use_backface_culling = True
    tree = finish.node_tree
    shader = tree.nodes['Principled BSDF']
    tree.links.new(materials.texture(tree, diffuse, (-460,510)), shader.inputs['Base Color'])
    split = tree.nodes.new("ShaderNodeSeparateColor")
    split.location = (-280,105)
    tree.links.new(materials.texture(tree, rough, (-558,127)), split.inputs[0])
    tree.links.new(split.outputs[1], shader.inputs['Roughness'])
    normal = tree.nodes.new("ShaderNodeNormalMap")
    normal.location = (-270,-239)
    tree.links.new(materials.texture(tree, bpy.data.images['Vinyl'], (-580,-234)), normal.inputs['Color'])
    tree.links.new(normal.outputs['Normal'], shader.inputs['Normal'])


def seal(g,p,u,v,s,fill):
    """A raised citrus badge with an opaque, rolled rim and six full wedges."""
    n = u.cross(v).normalized()
    def at(a,r,z):
        return p + s*(u*r*cos(a)+v*r*sin(a)+n*z)
    rings = [[at(tau*j/18,r,z) for j in range(18)]
             for r,z in ((.90,-.51),(1,.014),(.91,.112))]
    g.rows(DUSK,rings,caps=(DUSK,CREAM))
    for k in range(6):
        angle = tau*k/6
        face = [at(angle,.142,.13)]+[at(angle+j*pi/23,.788,.131) for j in (-3,-1,1,3)]
        g.poly(fill,face)


class PilotSeat(Mesh):
    """The outer stations need a clear silhouette even at the coarsest level."""
    tip_spacing=0

    def oval(self,mat,p,size,n=14,m=9,**kw):
        if self.bone in ('mate','captain'):
            n, m = max(5,n-3),max(3,m-2)
        return super().oval(mat,p,size,n,m,**kw)


class Escort(PilotSeat):
    def label(self,mat,text,*fields):
        super().label(mat,STYLE['guide_number'],*fields)


def swan(g, bones):
    g.bone = 'body'
    # A hollow pool float with a pair of separately hinged feather fans.
    g.oval(PANEL, (0,-.023,-.055), (.937,1.057,.537), 29,14, power=.877,
           deform=lambda x,y,z: (x*(1-.071*y), y, z-.064*y))
    g.line(EGG,[V((.941*signed(cos(t),.877)*(1-.071*signed(sin(t),.877)),
                   -.023+1.06*signed(sin(t),.877),-.055-.0344*signed(sin(t),.877)))
                for t in (tau*i/42 for i in range(42))],.016,5,loop=True)
    g.oval(WATER, (0,-.247,.414), (.541,.476,.106), 20,7,power=.72)
    seam(g, V((0,-.245,.489)), X*.474, Y*.41, .024, CREAM,26)
    g.oval(DUSK, (0,-.247,.489), (.439,.376,.073), 18,6)
    for side in SIDES:
        token = 'wing_R' if side > 0 else 'wing_L'
        anchor = V((side*.69,.14,.25))
        bones[token] = ('body',anchor)
        g.bone = token
        q = rot(X,-.32) @ rot(Y,.28*side)
        g.oval(PANEL, (side*.75,-.22,.275), (.214,.71,.298), 19,8,power=.843,orient=q)
        for i in range(4):
            a = V((side*(.835+.042*i),-.46+.126*i,.585-.117*i))
            # Molded feathers sweep aft like a hand of playing cards.
            g.oval(CREAM if not i%2 else PANEL, a, (.123,.635-.041*i,.134), 15,7,
                   orient=rot(X,-.497+i*.106) @ rot(Z,side*.17),
                   deform=lambda x,y,z:(x*(1+.32*y),y,z*(1+.218*y)+.49*y*y))
        seal(g,V((side*1.093,-.031,.263)),Y*side,Z,.157,WATER)
    g.bone = 'body'
    for i in (-1,0,1):
        g.oval(PANEL if not i else CREAM, (i*.194,-.913,.301),(.148,.329,.127),13,6,
               orient=rot(Z,.31*i) @ rot(X,-.80-.212*(not i)))
    # A long reverse curve, with two fused halves and piping down the side.
    foot = V((0,.485,.247))
    bones['neck'] = ('body',foot)
    g.bone = 'neck'
    path = [foot, (0,.625,.461),(0,.689,.684),(0,.613,.909),
            (0,.468,1.059),(0,.469,1.263),(0,.61,1.372)]
    widths = [.294,.234,.171,.154,.154,.184,.203]
    g.line(PANEL,path,widths,16,steps=3)
    for side in SIDES:
        g.line(CREAM,[V(p)+X*w*.991*side for p,w in zip(path,widths)],.009,5,steps=3)
    g.oval(WATER,(0,.656,.557),(.237,.239,.084),19,7,orient=rot(X,-.23))
    seam(g,V((0,.664,.593)),X*.231,(Y-Z*.218)*.224,.019,EGG,23)
    # Two sleepy eyes form a black band on the white cheek. A distinct valve
    # behind the crest and rolled seams on the bill read as an inflatable.
    c = V((0,.644,1.422))
    g.oval(PANEL,c,(.267,.336,.266),25,12,power=.925)
    g.tube(PEEL,c-Y*.28,c-Y*.374,.064,10)
    g.tube(EGG,c-Y*.365,c-Y*.39,.046,10)
    g.oval(PEEL,c+V((0,.329,-.07)),(.207,.293,.081),23,8,power=.778,
           deform=lambda x,y,z:(x*(1-.079*y),y,z-.25*y-.18*x*x))
    g.oval(DARK,c+V((0,.344,-.101)),(.203,.282,.04),19,6)
    g.oval(EGG,c+V((0,.322,-.141)),(.179,.255,.053),17,6)
    for side in SIDES:
        a = c + V((side*.197,.182,.038))
        turn = rot(Z,-side*.86)
        g.oval(DUSK,a,(.134,.052,.088),17,8,orient=turn)
        g.oval(CREAM,a+turn@V((.024*side,.042,.012)),(.066,.024,.063),13,7,orient=turn)
        g.oval(DARK,a+turn@V((.016*side,.063,.007)),(.041,.019,.045),12,6,orient=turn)
        g.oval(CREAM,a+turn@V((.024*side,.081,.027)),(.011,.009,.012),7,4)
        g.oval(PEEL,c+V((side*.222,.15,-.046)),(.061,.017,.029),12,6,orient=turn)
        g.oval(DUSK,c+V((side*.079,.421,.003)),(.019,.038,.008),9,5)
    # The unmarked swans tuck this crown inside the pressure bag.
    top = c + V((0,-.036,.217))
    bones['crown'] = ('neck',top)
    g.bone = 'crown'
    g.tube(DUSK,top,top+Z*.066,(.166,.158),15)
    g.ring(EGG,top+Z*.056,Z,.153,.024,16,5)
    for i in range(5):
        side = X*cos(tau*i/5)+Y*sin(tau*i/5)
        tip = top+side*.18+Z*.186
        g.tube(EGG,top+side*.11+Z*.082,tip,(.081,.023),7)
        g.oval(PEEL,tip,(.031,)*3,8,4)
    crew(g,bones,V((0,-.173,.567)),.68,seat='body')
    g.bone = 'crew'
    # Swimming cap with bright strap across the brow.
    g.oval(PEEL,(0,-.23,.998),(.162,.174,.072),16,6)
    seam(g,V((0,-.224,.981)),X*.163,Y*.177,.014,EGG,18)


def peel(g,bones):
    # Three self-contained, banana-yellow cells follow the exact pressure hulls.
    # Each has a belt and an orange wheel to read from both sides and overhead.
    for key in ('front','center','rear'):
        cy = bones[key][1].y
        c = V((0,cy,-.14))
        g.bone = key
        g.oval(lambda i,j: DUSK if i<=4 else PANEL,c,(.956,1.067,.816),24,12,power=.845,
               caps=(DUSK,PANEL))
        seam(g,c,X*.96,Y*1.076,.037,PEEL,25,.849)
        for d in (-1,1):
            # High-contrast collars distinguish adjacent hull sections.
            a = cy+d*.572
            seam(g,V((0,a,-.14)),X*.859,Z*.733,.047,WATER,19,.845)
            seam(g,V((0,a+d*.042,-.14)),X*.837,Z*.722,.016,CREAM,19,.845)
        for side in SIDES:
            up = V((.802*side,0,.597))
            seal(g,c+up*.982,Y*side,up.cross(Y*side),.178,PEEL)
        g.oval(WATER,c+Z*.768,(.404,.513,.149),14,6,power=.62)
        g.oval(DUSK,c+Z*.86,(.341,.432,.076),12,5,power=.68)
    # Forward cap, grinning inlet and a pair of deck-mounted juice squirters.
    nose = V((0,bones['front'][1].y,-.14))
    g.bone = 'front'
    for side in SIDES:
        a = nose + V((.435*side,.875,.268))
        q = rot(Z,-side*.495)
        g.oval(DUSK,a,(.238,.156,.227),13,7,orient=q)
        g.oval(CREAM,a+q@Y*.101,(.195,.108,.187),14,6,orient=q)
        g.oval(DARK,a+q@V((-.047*side,.171,.014)),(.105,.061,.122),13,6,orient=q)
        g.oval(CREAM,a+q@V((-.067*side,.225,.038)),(.036,.024,.041),7,4,orient=q)
        gun = nose + V((side*.555,.257,.704))
        g.oval(PEEL,gun,(.162,.193,.186),10,6)
        arm = V((0,.358,.247))
        g.tube(WATER,gun,gun+arm,.089,9)
        g.tube(CREAM,gun+arm*.71,gun+arm*.855,.096,9)
        g.tube(DUSK,gun+arm*.983,gun+arm*1.12,.114,9)
        g.tube(DARK,gun+arm*1.12,gun+arm*1.14,.08,9)
    grin = [nose+V((.62*sin(t),1.075-.202*sin(t)**2,.063+.183*sin(t)**2))
            for t in [pi*(i/15-.5) for i in range(16)]]
    g.line(DARK,grin,.048,7)
    g.line(CREAM,[p+Z*.019+Y*.009 for p in grin],.037,6)
    g.oval(PEEL,nose+V((0,1.058,.219)),(.103,.117,.09),11,6)
    # Admiral Rind rides the center cell on a folded towel. A rolled canopy,
    # epaulettes and the tall periscope keep his station legible on a low pass.
    g.bone = 'center'
    g.oval(WATER,(0,-.02,.821),(.429,.554,.354),18,7,power=.454)
    g.oval(CREAM,(0,-.02,1.116),(.465,.557,.097),17,6,power=.641)
    g.oval(DUSK,(0,-.025,1.183),(.402,.49,.096),16,6,power=.785)
    for side in SIDES:
        for j in (-1,0,1):
            a = V((side*.43,.212*j,.896))
            g.tube(EGG,a-X*.042*side,a+X*.023*side,.09,10)
            g.tube(DUSK,a+X*.021*side,a+X*.03*side,.064,10)
        # Fins describe a split banana peel. Their dark underside reads from the water.
        a = V((side*.814,-.102,.064))
        q = rot(Y,-side*.142)
        g.oval(PANEL,a,(.83,.316,.112),15,7,orient=q,power=.729,
               deform=lambda x,y,z:(x,y-side*.55*x,z-.65*x*x))
        g.oval(PEEL,a+V((.746*side,-.164,.044)),(.136,.217,.071),11,5,orient=q)
    a = V((.197,-.369,1.183))
    bones['periscope'] = ('center',a)
    g.bone = 'periscope'
    scope = [a,a+Z*.49,a+Z*.692,a+V((0,.038,.804)),a+V((0,.124,.832)),a+V((0,.338,.832))]
    g.line(WATER,scope,.086,12,steps=2)
    for z in (.243,.399,.554):
        g.tube(CREAM,a+Z*z,a+Z*(z+.065),.089,11)
    g.tube(EGG,scope[-1]-Y*.092,scope[-1]+Y*.026,(.114,.14),12)
    g.tube(DUSK,scope[-1]+Y*.026,scope[-1]+Y*.053,.093,12)
    crew(g,bones,V((-.112,.097,1.252)),.64,seat='center')
    g.bone = 'crew'
    captain = V((-.112,.097,1.252))
    g.oval(PEEL,captain+V((0,-.224,.026)),(.221,.264,.063),11,5,orient=rot(X,.51))
    # A neatly rolled towel is hitched ahead of the cape. Twin blue selvedges
    # and a visible fold help the white cotton read against the orange.
    towel = captain+V((.285,.108,.022))
    g.oval(CREAM,towel,(.071,.219,.058),11,6,power=.615)
    for hem in (-.164,.145):
        g.tube(WATER,towel+Y*hem,towel+Y*(hem+.025),.068,10)
    g.tube(WATER,towel+Y*.217,towel+Y*.222,.025,10)
    for side in SIDES:
        g.box(EGG,captain+V((side*.175,0,.142)),(.153,.127,.042),bevel=.016)
    g.oval(DUSK,captain+V((0,-.026,.445)),(.163,.178,.099),13,6,power=.594)
    g.oval(EGG,captain+V((0,.049,.409)),(.162,.164,.026),12,5)
    g.oval(DUSK,captain+V((0,.135,.388)),(.144,.163,.024),12,5)
    g.tube(PEEL,captain+V((0,.131,.466)),captain+V((0,.16,.466)),.048,10)
    # The passengers sit on different pressure cells. Hinged radial blades and
    # a tall rudder bow as the stern loses air.
    crew(g,bones,V((0,1.60,.792)),.47,True,joint='mate',seat='front')
    crew(g,bones,V((0,-1.455,.796)),.47,True,joint='captain',seat='rear')
    stern = V((0,bones['rear'][1].y,-.14))
    g.bone = 'rear'
    a = stern+V((0,-.635,.357))
    bones['rudder'] = ('rear',a)
    g.bone = 'rudder'
    g.oval(PANEL,a+V((0,-.117,.303)),(.089,.397,.552),13,7,orient=rot(X,.414),power=.762)
    g.oval(PEEL,a+V((0,-.291,.725)),(.114,.373,.136),11,6)
    for side in SIDES:
        g.oval(WATER,stern+V((.802*side,-.469,.241)),(.499,.315,.093),14,6,power=.713,
               orient=rot(Y,-.37*side))
    fan(g,bones,stern-Y*1.063+Z*.178,.43,'rear')


def guide(g,bones):
    # The unarmed guide is a distance version of our Tangent. Keep the actual
    # cranked wing, hinge seams and fins. The sleeve has no pylons or stores.
    r = DATA['hulls']['guide']['body'][0]
    for key,(parent,point) in tangent.airframe_bones().items():
        if parent:
            bones[key] = ('body' if parent=='root' else parent, V(point)/r)
    stations = tangent.T['sections']
    def ring(sec):
        y,w,top,bottom,power = sec
        return [V((w*signed(sin(a),2/power),y,(top+bottom+(top-bottom)*signed(cos(a),2/power))*.5))
                for a in [tau*j/18 for j in range(18)]]
    g.bone = 'body'
    def livery(i,j):
        if i in (0,1,15,16):
            return DARK
        if i in (2,12):
            return EGG
        return DUSK if min(17-j,j)>=7 else PANEL if min(17-j,j)<3 else CREAM
    g.rows(livery, [ring(s) for s in stations],caps=(DUSK,DUSK))
    # Intake below the nose, and the dark lip of an empty nozzle.
    g.oval(DUSK,(0,.391,-.765),(.623,2.242,.416),16,7,power=.72)
    g.oval(CREAM,(0,2.47,-.751),(.532,.224,.273),14,6,power=.765)
    g.oval(DARK,(0,2.579,-.767),(.437,.15,.198),13,6,power=.673)
    tint = {'Butter':CREAM, 'Midnight':DUSK, 'Tangerine':EGG, 'Graphite':DARK,
            'Pine':WATER, 'Porcelain':PANEL, 'Titanium':CREAM, 'Port':EGG, 'Starboard':CREAM}
    for side,token in tangent.SIDES:
        start = len(g.shaders)
        tangent.wing(g,side,token)
        g.shaders[start:] = [tint[paint] for paint in g.shaders[start:]]
    g.bone = 'nozzle'
    g.tube(DUSK,(0,-6.19,0),(0,-5.47,0),(.609,.731),20)
    g.tube(DARK,(0,-6.2,0),(0,-6.17,0),.527,18)
    g.ring(CREAM,V((0,-6.14,0)),Y,.603,.047,20,5)
    g.ring(EGG,V((0,-6.203,0)),Y,.394,.039,18,5)
    g.bone = 'canopy'
    glass = materials.studio_material("Hood","83d6e7",.16)
    glass.node_tree.nodes['Principled BSDF'].inputs['Alpha'].default_value=.27
    glass.surface_render_method='BLENDED'
    glass.use_backface_culling=True
    curves = []
    for y,w,floor,ceiling in tangent.T['canopy']:
        curves.append([V((w*sin(t),y,floor+(ceiling-floor)*cos(t)))
                       for t in [pi*(j/12-.5) for j in range(13)]])
    g.rows('Hood',curves,closed=False)
    for i in (0,2,8,11):
        g.line(DUSK,curves[i],.043,6)
    for side in (0,-1):
        g.line(CREAM,[p[side] for p in curves],.065,6)
    g.bone = 'body'
    g.box(DUSK,(0,1.885,.814),(.778,.238,.818),bevel=.064)
    g.oval(DUSK,(0,2.904,.584),(.572,.218,.271),12,6,power=.69)
    # The same capybara profile and flotation collar as the fleet pilots.
    crew(g,bones,V((0,2.261,.623)),1.09,seat='body')
    # Satsuma's wrap-arounds under the transparent hood.
    for side in SIDES:
        q = rot(Z,-side*.73)
        g.oval(DARK,(side*.207,2.463,1.262),(.113,.04,.081),11,5,orient=q)
        g.oval(WATER,(side*.229,2.488,1.287),(.067,.018,.022),8,4,orient=q)
    for key in ('wave','crew'):
        parent,p = bones[key]
        bones[key] = (parent,p/r)
    g.oval(CREAM,(0,2.182,1.314),(.278,.282,.169),14,7,power=.891)
    g.oval(WATER,(0,2.295,1.393),(.272,.221,.079),12,5)
    g.shaders = [PANEL if m==PEEL else m for m in g.shaders]
    g.weights = ['body' if m=='root' else m for m in g.weights]
    g.verts = [tuple(V(v)/r) for v in g.verts]


def sculpt(name):
    reset()
    vinyl()
    panel(name)
    chambers = DATA['hulls'][name]
    radius = next(iter(chambers.values()))[0]
    bones = {'root':(None,V((0,0,0)))}
    for key,params in chambers.items():
        bones[key] = ('root',V(params[1:])/radius)
    g = Escort(name) if name=='guide' else PilotSeat(name)
    {'big_peel':peel, 'swan':swan, 'guide':guide}[name](g,bones)
    rig = skeleton(name,{key:(parent,V(p)*radius) for key,(parent,p) in bones.items()},
                   {key:radius*.119 for key in bones})
    rig.show_in_front = False
    g.verts = [tuple(V(v)*radius) for v in g.verts]
    surface = g.build(rig)
    for i in range(9):
        clock = 1+i*9
        turn = sin(i*tau/4)
        slow = sin(i*tau/8)
        pose(rig,'wave',clock,(.097*turn,0,.183*turn))
        if name=='swan':
            for e,s in tangent.SIDES:
                pose(rig,'wing_'+s,clock,(0,0,e*radians(STYLE['swing_deg'])*turn))
            pose(rig,'neck',clock,(radians(STYLE['dip_deg'])*slow,0,0))
        if name=='big_peel':
            pose(rig,'periscope',clock,(0,radians(STYLE['tail_deg'])*turn,0))
            pose(rig,'rudder',clock,(0,radians(STYLE['tail_deg'])*slow,0))
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1,73
    scene.frame_set(1)
    rig.animation_data.action.name = 'idle'
    rig['collision'] = json.dumps(chambers)
    surface.data.calc_loop_triangles()
    print('Model',name,len(surface.data.loop_triangles),'triangles',len(surface.data.materials),'materials')
    return radius,rig


def publish(name,freeze):
    glb = TEMP/f'{name}.glb'
    export_glb(glb)
    print('Export',name,glb.stat().st_size,'bytes')
    if freeze:
        if glb.stat().st_size>DATA['max_bytes']:
            raise ValueError(name+' exceeds the transfer budget')
        relative = f'art/vessels/{name}.blend'
        save(relative)
        sidecar(relative,'Original crew, rig, airframe and sewn panels from tools/art/pageant.py',date=STYLE['date'])
        exported = f'art/export/{name}.glb'
        (ROOT/exported).write_bytes(glb.read_bytes())
        sidecar(exported,f'Rigged glTF export from {relative} via tools/art/pageant.py',date=STYLE['date'])


def inspect(name,radius,rig,width,spp,angles):
    # CPU-only product studies use the existing key, fill and rim. No GUI.
    size = radius*(2 if name=='big_peel' else 1.27 if name=='swan' else 1.1)
    scene = review.settings(width,width,spp)
    scene.cycles.device='CPU'
    scene.render.threads_mode='FIXED'
    scene.render.threads=2
    review.world('849bad',.81)
    for key,(p,e,color,w) in review.LOOK['stage'].items():
        review.area(key,V(p)*size,e*size**2,color,w*size)
    point = Z*radius*({'swan':.537,'big_peel':.397,'guide':0}[name])
    lens = review.camera((0,0,0),point+Y,46)
    for i,station in enumerate(((2.22,3.18,1.57), (3.82,.62,1.19),(-2.41,-3.14,1.78),
                                (.046,-.92,4.03),(-1.345,3.32,.26))[:angles]):
        eye = point+V(station)*size
        lens.location = eye
        lens.rotation_euler = (point-eye).to_track_quat('-Z','Y').to_euler()
        scene.frame_set(1+5*i)
        review.render(TEMP/f'{name}-{i}.png')


def main(args):
    parser = argparse.ArgumentParser()
    parser.add_argument('--models',nargs='+',choices=ZONE,default=list(ZONE))
    parser.add_argument('--publish', action='store_true')
    parser.add_argument('--angles', type=int,default=0)
    parser.add_argument('--width',type=int,default=512)
    parser.add_argument('--spp',type=int,default=6)
    options = parser.parse_args(args)
    for name in options.models:
        radius,rig = sculpt(name)
        publish(name,options.publish)
        if options.angles:
            inspect(name,radius,rig,options.width,options.spp,options.angles)


if __name__=='__main__':
    main(sys.argv[sys.argv.index('--')+1:])
