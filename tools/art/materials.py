"""Original tiled albedo, roughness and normal fields, shared by glTF and Cycles."""
import bpy
import numpy as np

from mesh import DESIGN, TEMP


def srgb(value):
    return tuple((int(value[j:j+2], 16)/255 + .055) ** 2.4 / (1.055 ** 2.4) for j in (0, 2, 4))


def bitmap(name, array, raw=False):
    h, w = array.shape[:2]
    if len(array.shape) == 2:
        array = np.stack((array,)*3, axis=2)
    rgba = np.concatenate((np.clip(array, 0, 1), np.ones((h,w,1))), axis=2).astype(np.float32)
    im = bpy.data.images.new(name, width=w, height=h, alpha=False)
    if raw:
        im.colorspace_settings.name = "Non-Color"
    im.pixels.foreach_set(rgba.ravel())
    im.filepath_raw = str(TEMP / (name + ".png"))
    im.file_format = 'PNG'
    im.save()
    im.pack()
    return im


def noise(rng, size, k, stretch=1):
    coarse = rng.normal(size=(k,max(1, int(k*stretch))))
    y, x = np.indices((size, size))
    x, y = x*coarse.shape[1]/size, y*coarse.shape[0]/size
    i, j = x.astype(int), y.astype(int)
    fx, fy = x-i, y-j
    p = (i+1) % coarse.shape[1]
    q = (j+1) % coarse.shape[0]
    return ((1-fx)*coarse[j,i] + fx*coarse[j,p])*(1-fy) + ((1-fx)*coarse[q,i] + fx*coarse[q,p])*fy


def pattern(kind):
    rng = np.random.default_rng(DESIGN['seed'])
    size = DESIGN["Tangent"]["texels"] if kind == "skin" else 256
    y, x = np.indices((size, size)) / size
    fine = rng.uniform(-1, 1, (size, size))
    grain = noise(rng,size,28) + noise(rng,size,7)
    if kind == "skin":
        row = y * 4
        col = x * 3 + (row.astype(int) % 2)*.48
        vertical = np.abs(np.mod(row+.5,1)-.5) / 4
        horizontal = np.abs(np.mod(col+.5,1)-.5) / 3
        seam = np.minimum(horizontal, vertical) * size
        rivet = np.minimum(np.hypot(horizontal*size - 5, (y*size)%19 - 9.5),
                           np.hypot(vertical*size - 5, (x*size)%23 - 11.5))
        chip = np.where((seam < 5) & (grain+fine > 2), .35, 0)
        tile = rng.uniform(-.06,.05,(4,4))[row.astype(int) % 4, col.astype(int) % 4]
        grunge = noise(rng,size,8,10)*.016 + noise(rng,size,22,7)*.018
        edge = np.exp(-seam*seam*.9)
        pit = np.exp(-rivet*rivet*.8)
        stain = np.exp(-seam*.26)*(.13+grain*.026)
        albedo = .98 + tile + grain*.014 + fine*.012 + grunge - stain - edge*.47 - pit*.34 - chip
        rough = .47 + tile*.48 + stain + grunge + grain*.026 + fine*.02 + chip
        relief = -.27*edge - .14*pit + .018*fine - .22*chip
    elif kind == "guard":
        from groom import card_field
        shafts=card_field(size)
        albedo=.925+.267*shafts+.063*grain+.031*fine
        rough=.668+.061*shafts+.04*fine
        relief=.051*grain+.108*shafts
    elif kind == "pelt":
        # Long, combed strokes with distinct guard hairs and darker roots.
        u = x + .005*noise(rng,size,6) + .002*noise(rng,size,25)
        tuft = noise(rng,size,11,8)
        shafts = np.sin(2*np.pi*(97*u+2*y))*.09 + np.cos(2*np.pi*(83*u-y))*.1
        albedo = .91 + tuft*.059 + shafts + grain*.058 + fine*.067
        rough = .71 + tuft*.029 + fine*.014
        relief = tuft*.065 + shafts*.49
    elif kind == "cloth" or kind == "camo":
        weave = np.cos(2*np.pi*96*x)*np.cos(2*np.pi*97*y)
        albedo = .97 + .056*grain + .138*weave + .06*fine
        if kind == "camo":
            splash = noise(rng,size,10) + .35*noise(rng,size,26) + .23*noise(rng,size,5)
            base = np.where(splash < -.40, .45, np.where(splash > .56, 1.72, .98))
            albedo *= base
        rough = .69 + .04*weave + .02*grain
        relief = .055*weave + .025*fine
    elif kind == "hide":
        relief = noise(rng,size,64)*.05 + .045*fine
        albedo = .95 + .046*grain + relief
        rough = .57 + relief*.6
    else:
        brushed = noise(rng,size,134,.09)
        relief = brushed*.022 + fine*.022
        patina = (grain + noise(rng,size,77)*.6 > 2.8)*.24
        albedo = .99 + .082*brushed + .043*grain + patina
        rough = .42 + .041*brushed - patina*.6 + .026*fine
    a = np.roll(relief,1,axis=1) - np.roll(relief,-1,axis=1)
    b = np.roll(relief,1,axis=0) - np.roll(relief,-1,axis=0)
    normal = np.stack((a,b,np.ones_like(b)), axis=2)
    normal = normal / np.linalg.norm(normal,axis=2,keepdims=True)
    return albedo, rough, .5+.5*normal


def texture(tree, im, p):
    node = tree.nodes.new("ShaderNodeTexImage")
    node.label = im.name
    node.image = im
    node.location = p
    return node.outputs['Color']


def library(finishes=None,patterns=None):
    shared = {}
    for name, params in DESIGN['palette'].items():
        color, metal, rough, *special = params
        kind = "guard" if name in ("Flyaway","Rush","Scruff") else (special[0] if special else None)
        kind = (finishes or {}).get(name,kind)
        rgb = srgb(color)
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        mat.diffuse_color = (*rgb,1)
        t = mat.node_tree
        bs = t.nodes.get('Principled BSDF')
        bs.inputs["Base Color"].default_value = (*rgb, 1)
        bs.inputs["Roughness"].default_value = rough
        bs.inputs["Metallic"].default_value = metal
        mat.use_backface_culling = True
        if kind == 'glass':
            bs.inputs["Alpha"].default_value = special[1]
            mat.surface_render_method = 'BLENDED'
            mat.use_backface_culling = False
        elif kind == 'light':
            bs.inputs['Emission Color'].default_value = (*rgb,1)
            bs.inputs['Emission Strength'].default_value = special[1]
        elif kind:
            if kind not in shared:
                albedo, gloss, normal = (patterns or {}).get(kind,pattern)(kind)
                texture_colour = bitmap(kind + "_wear", albedo*.87)
                texture_normal = bitmap(kind + "_normal", normal, True)
                orm = np.stack((np.ones_like(gloss), np.clip( .80*(gloss / np.mean(gloss)), 0, 1),
                                np.ones_like(gloss)), axis=2)
                texture_orm = bitmap(kind + "_orm", orm, True)
                shared[kind] = (texture_colour, texture_normal, texture_orm)
            diffuse, normal_image, rough_image = shared[kind]
            # Blender and glTF share these grayscale masks. The per-paint finish
            # comes from the constant albedo and metal factors on each material.
            tint = t.nodes.new("ShaderNodeMix")
            tint.data_type="RGBA"
            tint.blend_type = "MULTIPLY"
            tint.location = (-320,435)
            tint.inputs[0].default_value = 1
            tint.inputs[7].default_value = (*[min(v/.87,1) for v in rgb],1)
            t.links.new(texture(t,diffuse,(-710,470)),tint.inputs[6])
            t.links.new(tint.outputs[2],bs.inputs["Base Color"])
            channels = t.nodes.new("ShaderNodeSeparateColor")
            channels.location = (-410,80)
            t.links.new(texture(t,rough_image,(-710,80)), channels.inputs[0])
            roughen = t.nodes.new("ShaderNodeMath")
            roughen.location = (-220,80)
            roughen.operation = "MULTIPLY"
            roughen.inputs[1].default_value = rough/.80
            t.links.new(channels.outputs[1],roughen.inputs[0])
            t.links.new(roughen.outputs[0],bs.inputs["Roughness"])
            normal = t.nodes.new("ShaderNodeNormalMap")
            normal.location = (-320,-290)
            t.links.new(texture(t,normal_image,(-710,-290)),normal.inputs['Color'])
            t.links.new(normal.outputs["Normal"],bs.inputs["Normal"])


def studio_material(name, color, roughness=.7, metal=0, emission=0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    rgb = srgb(color)
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*rgb, 1)
    shader.inputs["Metallic"].default_value = metal
    shader.inputs["Roughness"].default_value = roughness
    if emission:
        shader.inputs["Emission Color"].default_value = (*rgb, 1)
        shader.inputs["Emission Strength"].default_value = emission
    return mat


def face_finish(character,hero,pilot=None):
    """Paint the muzzle in the loft's own UVs, including a soft transition to the pelt."""
    name=character+".Hide"
    if bpy.data.materials.get(name):
        return name
    from head import H, surface
    size=H["maps"]["hero" if hero else "flight"]
    rng=np.random.default_rng(DESIGN["seed"]+4)
    # Interpolate a dense source cage to texel centres. The seam is on the crown.
    w,h=128,180
    grid=np.array([[surface(i/h,j*2*np.pi/w) for j in range(w+1)] for i in range(h+1)])
    row,col=(np.indices((size,size))+.5)/size
    v,u=row*h,col*w
    i,j=v.astype(int),u.astype(int)
    dv,du=(v-i)[...,None],(u-j)[...,None]
    location=(grid[i,j]*(1-du)+grid[i,j+1]*du)*(1-dv)+(grid[i+1,j]*(1-du)+grid[i+1,j+1]*du)*dv
    x,y,z=location.transpose(2,0,1)
    grain=noise(rng,size,27,1.2)+noise(rng,size,83)
    fleck=noise(rng,size,163)
    coarse=noise(rng,size,15)
    pores=rng.random((size,size))
    def tone(key):
        return np.array(srgb(DESIGN["palette"][key][0]))
    def mix(a,b,amount):
        return a+(b-a)*np.clip(amount,0,1)[...,None]
    def smooth(start,stop,t):
        x=np.clip((t-start)/(stop-start),0,1)
        return x*x*(3-2*x)
    def patch(px,py,pz,w,r,h):
        return np.exp(-((abs(x)-px)/w)**2-((y-py)/r)**2-((z-pz)/h)**2)
    base=tone("Ginger" if character=="Commando" else "Tanned")
    pelt=mix(base,tone("Biscuit"),smooth(-.025,-.12,z)*.73)
    shade=patch(.126,.088,.078,.069,.059,.036)
    pelt=mix(pelt,tone("Lid"),shade*.83)
    # Dark, warm root around the nose. Broken edges come from pores at two scales.
    bridge=patch(.01,.281,.059,.146,.114,.096)
    pelt=mix(pelt,tone("Tanned"),.74*bridge)
    distance=(y-.259)-.91*x*x-.39*(.029-z)
    lip=(y-.294)+.84*z-1.8*x*x
    nose=smooth(-.035,.012,distance+.0037*grain)*smooth(-.013,.014,z+.006+coarse*.004)
    nose=np.maximum(nose,.75*smooth(-.019,.013,lip+.0032*grain))
    muzzle=mix(tone("Nose"),tone("Leather"),.23+.13*grain)
    color=mix(pelt,muzzle,nose)
    color=mix(color,tone("Nose"),.78*patch(.004,.31,-.027,.006,.021,.043))
    color=mix(color,tone("Tanned"),smooth(.901,.99,row)*smooth(-.03,-.06,z))
    rim=patch(.065,.301,.056,.029,.016,.021)
    color=mix(color,tone("Leather"),rim)
    shafts=noise(rng,size,63,7)
    if not hero:
        from groom import card_field
        shafts=card_field(size)*1.96+.21*shafts
        mask=smooth(.024,.128,row)*smooth(.988,.888,row)
        shafts*=mask
        color*=.84+.16*nose[...,None]
        lip=smooth(.119,.004,abs(col-.5))*smooth(.233,.646,row)
        color*=1-H["flight"]["lip_darken"]*lip[...,None]
    detail=(.16*shafts+.048*grain+.05*fleck)*(1-nose)
    color*=np.maximum(.28,1+.071*coarse+.082*grain+.13*fleck+detail+.145*(pores-.5))[...,None]
    height=(.035*coarse+.053*grain+.082*fleck+.18*(pores-.5)+.11*shafts*(1-nose))*(.9 if hero else .55)
    if pilot:
        # Keep individual guard hairs directional through the first mip.
        # A warmer crown fades to the pore field on the leathery nose.
        bundle=(np.roll(shafts,1,axis=1)+np.roll(shafts,-1,axis=1)+2*shafts)*.25
        fibre=(1-nose)*(.55*shafts+.45*bundle)
        gain=1+(np.array(pilot["pelt_gain"])-1)*(1-nose[...,None])
        color*=gain*np.maximum(.58,1+pilot["comb"]*fibre-.074*fleck*(1-nose))[...,None]
        height+=pilot["guard_bump"]*fibre
    norm=np.stack((np.roll(height,1,axis=1)-np.roll(height,-1,axis=1),
                   np.roll(height,1,axis=0)-np.roll(height,-1,axis=0), np.ones_like(height)),axis=-1)
    norm/=np.linalg.norm(norm,axis=-1,keepdims=True)
    mat=studio_material(name,DESIGN['palette']['Ginger'][0],.58)
    mat.use_backface_culling=True
    tree=mat.node_tree
    bs=tree.nodes.get("Principled BSDF")
    # Generated byte images use display-referred RGB on disk.
    encoded=np.where(color<.0031308,12.92*color,1.055*color**(1/2.4)-.055)
    image=bitmap(name+" albedo",encoded)
    tree.links.new(texture(tree,image,(-580,290)),bs.inputs["Base Color"])
    shade=bitmap(name+" pores",.5+.5*norm,True)
    bump=tree.nodes.new("ShaderNodeNormalMap")
    bump.location=(-260,-190)
    tree.links.new(texture(tree,shade,(-585,-150)),bump.inputs['Color'])
    tree.links.new(bump.outputs["Normal"],bs.inputs["Normal"])
    return name
