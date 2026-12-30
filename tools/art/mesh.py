"""Geometry shared by real-time GLBs and Cycles. Coordinates are Blender metres."""
from collections import defaultdict
import json
import os
from math import atan2, ceil, cos, pi, sin, sqrt, tau
from pathlib import Path

import bpy
from mathutils import Matrix, Quaternion, Vector as V

ROOT = Path(__file__).resolve().parents[2]
DESIGN = json.loads((ROOT / "data/art/design.json").read_text())
TEMP = ROOT / os.getenv("CAPY_ART_SCRATCH", "out/art")
TEMP.mkdir(parents=True, exist_ok=True)
X, Y, Z = V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1))


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.scene.render.fps = 24
    bpy.context.scene.unit_settings.system = 'METRIC'


def save(target):
    path = ROOT / target
    path.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(path), compress=True, check_existing=False)


def sidecar(path, source, tool="Blender", date=None):
    asset = ROOT / path
    line = f"{tool} {bpy.app.version_string}" if tool == "Blender" else tool
    asset.with_name(asset.name + ".prov.yaml").write_text(
        f'source: "{source}"\ntool: "{line}"\ndate: "{date or DESIGN["date"]}"\nlicense: original\nrole: character\n')


def signed(x, power):
    return (-1 if x < 0 else 1) * abs(x) ** power


def hermite(points, t):
    """Interpolating Catmull-Rom spline, returning a tuple or scalar."""
    u = min(1, max(0, t)) * (len(points) - 1)
    i = min(len(points) - 2, int(u))
    f = u - i
    s = (1 - f)
    a, b, c, d = points[max(0, i - 1)], points[i], points[i + 1], points[min(len(points) - 1, i + 2)]
    def sample(a, b, c, d):
        return (s * s * (1 + 2 * f) * b + f * f * (3 - 2 * f) * c
                + 0.5 * s * f * (s * (c - a) + f * (b - d)))
    if isinstance(a, (float, int)):
        return sample(a, b, c, d)
    return tuple(sample(*col) for col in zip(a, b, c, d))


def samples(points, n=2):
    m = (len(points) - 1) * n
    return [hermite(points, i / m) for i in range(m + 1)]


def basis(axis):
    n = V(axis).normalized()
    a = (Z if abs(n.z) < 0.9 else Y).cross(n).normalized()
    return a, n.cross(a)


def rot(axis, angle):
    return Quaternion(V(axis), angle)


class Mesh:
    """Author multiple surfaces with shared materials and named armature weights."""
    # Flight props use a wider last latitude ring for subpixel stability.
    tip_spacing=.002

    def __init__(self, name, bone="root"):
        self.name = name
        self.verts, self.faces, self.uv, self.shaders, self.smooth, self.weights = [], [], [], [], [], []
        self.bone = bone

    def vertex(self, point, bone=None):
        self.verts.append(tuple(point))
        self.weights.append(bone or self.bone)
        return len(self.verts) - 1

    def face(self, mat, indices, uv=None, smooth=False, flip=False):
        if len(indices) < 3:
            return
        self.faces.append(tuple(reversed(indices)) if flip else tuple(indices))
        if uv is None:
            pts = [V(self.verts[i]) for i in indices]
            n = (pts[1] - pts[0]).cross(pts[-1] - pts[0]).normalized()
            u, v = basis(n)
            uv = [(p.dot(u), p.dot(v)) for p in pts]
        self.uv.append(tuple(reversed(uv)) if flip else tuple(uv))
        self.shaders.append(mat)
        self.smooth.append(smooth)

    def poly(self, mat, points, *, uv=None, flip=False):
        self.face(mat, [self.vertex(v) for v in points], uv, flip=flip)

    def rows(self, mat, rows, *, closed=True, caps=False, smooth=True, flip=False, uv=None, bones=None):
        n = len(rows[0])
        count = len(rows)
        width = n if closed else n - 1
        ids = [[self.vertex(v, bones[i] if bones else None) for v in row] for i, row in enumerate(rows)]
        def tex(j, i):
            if uv:
                return uv(j, i, rows[i][j % n])
            return (j / width, i / (count - 1))
        for i in range(count - 1):
            for j in range(width):
                k = (j + 1) % n
                m = mat(i, j) if callable(mat) else mat
                if m:
                    self.face(m, [ids[i][j], ids[i][k], ids[i+1][k], ids[i+1][j]],
                              [tex(j, i), tex(j+1, i), tex(j+1, i+1), tex(j, i+1)], smooth, flip)
        if caps:
            a, b = caps if isinstance(caps, tuple) else (mat, mat)
            if a:
                self.face(a, ids[0], flip=not flip)
            if b:
                self.face(b, ids[-1], flip=flip)
        return ids

    def tube(self, mat, start, end, r, n=10, *, caps=True, smooth=True):
        a, b = V(start), V(end)
        u, v = basis(b - a)
        ring = [u*cos(i*tau/n) + v*sin(i*tau/n) for i in range(n)]
        ra, rb = r if isinstance(r, (tuple, list)) else (r, r)
        self.rows(mat, [[p + x*w for w in ring] for p, x in ((a, ra), (b, rb))],
                  caps=caps, smooth=smooth)

    def line(self, mat, points, radius, n=6, *, steps=1, loop=False, caps=True):
        """Tube around a spline with a parallel-transport frame."""
        pts = [V(p) for p in (samples(points, steps) if steps > 1 else points)]
        if isinstance(radius, (list, tuple)):
            radii = samples(radius, steps) if steps > 1 else radius
        else:
            radii = [radius] * len(pts)
        previous = None
        rows = []
        for i, (p, r) in enumerate(zip(pts, radii)):
            a = pts[(i-1) % len(pts)] if loop or i else p
            b = pts[(i+1) % len(pts)] if loop or i < len(pts) - 1 else p
            w = (b - a).normalized()
            u = basis(w)[0] if previous is None else (previous - previous.dot(w)*w).normalized()
            v = w.cross(u)
            previous = u
            rows.append([p + r*(u*cos(j*tau/n) + v*sin(j*tau/n)) for j in range(n)])
        if loop:
            rows.append(rows[0])
        self.rows(mat, rows, caps=(caps and not loop))

    def oval(self, mat, center, radii, n=14, m=9, *, orient=None, power=1, deform=None,
             uv=None, arc=(-pi/2, pi/2), caps=True):
        center, r = V(center), V(radii)
        def evaluate(i, j):
            angle = tau * j / n
            t = max(-pi/2+self.tip_spacing, min(pi/2-self.tip_spacing, arc[0] + (arc[1]-arc[0])*i/m))
            p = V((signed(cos(t)*cos(angle), power), signed(cos(t)*sin(angle), power), signed(sin(t), power)))
            if deform:
                p = V(deform(*p))
            p = V((p.x*r.x, p.y*r.y, p.z*r.z))
            return center + (orient @ p if orient else p)
        if self.tip_spacing == 0 and arc == (-pi/2, pi/2) and caps and not uv:
            # Closed flight props keep a single smooth vertex at each pole. No
            # near-zero cap faces or duplicate normal seams in the skin stream.
            rows = [[evaluate(i,j) for j in range(n)] for i in range(1,m)]
            paint = (lambda i,j:mat(i+1,j)) if callable(mat) else mat
            ids = self.rows(paint,rows,uv=lambda j,i,p:(j/n,(i+1)/m))
            for i,edge,flip in ((0,ids[0],True),(m,ids[-1],False)):
                pole = self.vertex(evaluate(i,0))
                v = (1 if flip else m-1)/m
                for j in range(n):
                    shade = mat(0 if flip else m-1,j) if callable(mat) else mat
                    self.face(shade,[edge[j],edge[(j+1)%n],pole],
                              [(j/n,v),((j+1)/n,v),(.5,i/m)], True, flip)
            return ids
        return self.rows(mat, [[evaluate(i,j) for j in range(n)] for i in range(m+1)], caps=caps, uv=uv)

    def ring(self, mat, center, axis, r, wire, n=20, k=6):
        a, b = basis(axis)
        self.line(mat, [V(center) + r*(a*cos(i*tau/n)+b*sin(i*tau/n)) for i in range(n)], wire, k,
                  loop=True, caps=False)

    def box(self, mat, center, size, *, bevel=0, orient=None):
        c, half = V(center), V(size)/2
        b = min(bevel, min(half)*.89)
        def coord(x, y, z):
            p = V((x,y,z))
            return c+(orient @ p if orient else p)
        x,y,z = half
        if b == 0:
            shape = [(x,-y), (x,y), (-x,y), (-x,-y)]
            rows = [[coord(i, j, h) for i,j in shape] for h in (-z, z)]
        else:
            rows = []
            for h,f in ((-z,b*.7),(-z+b,0),(z-b,0),(z,b*.7)):
                a, d, s = x-f, y-f, b-f
                rows.append([coord(i,j,h) for i,j in
                             ((a,-d+s),(a,d-s),(a-s,d),(-a+s,d),(-a,d-s),(-a,-d+s),(-a+s,-d),(a-s,-d))])
        self.rows(mat, rows, smooth=False, caps=True,
                  uv=lambda j,i,p: ((p.x + .63 * p.y), (p.y + .67 * p.z)))

    def label(self, mat, string, center, width, u=X, v=Z, *, depth=0):
        """Extruded type using our bundled Noto Sans subset, oriented towards u cross v."""
        font = bpy.data.fonts.get("Marking")
        if not font:
            font = bpy.data.fonts.load(str(ROOT / "fonts/NotoSans.ttf"))
            font.name = "Marking"
            font.pack()
        curve = bpy.data.curves.new("Mark", "FONT")
        curve.body = string
        curve.align_x = "CENTER"
        curve.align_y = "CENTER"
        curve.font = font
        curve.extrude = depth
        curve.resolution_u = 2
        tmp = bpy.data.objects.new("Mark", curve)
        bpy.context.collection.objects.link(tmp)
        bpy.context.view_layer.update()
        mesh = tmp.to_mesh()
        if len(mesh.vertices) > 0:
            scale = width / max(.001, tmp.dimensions.x)
            right, up = V(u).normalized(), V(v).normalized()
            normal = right.cross(up).normalized()
            points = [self.vertex(V(center) + scale*(right*p.co.x+up*p.co.y+normal*p.co.z)) for p in mesh.vertices]
            for f in mesh.polygons:
                self.face(mat, [points[i] for i in f.vertices])
        tmp.to_mesh_clear()
        bpy.data.objects.remove(tmp, do_unlink=True)
        bpy.data.curves.remove(curve)

    def build(self, rig=None, collection=None):
        if not self.verts:
            return None
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.verts, [], self.faces)
        mats = {name:i for i,name in enumerate(dict.fromkeys(self.shaders))}
        for name in mats:
            mesh.materials.append(bpy.data.materials[name])
        mesh.polygons.foreach_set("material_index", [mats[m] for m in self.shaders])
        mesh.polygons.foreach_set("use_smooth", self.smooth)
        uv = mesh.uv_layers.new(name='UV0', do_init=False)
        uv.data.foreach_set("uv", [coord for poly in self.uv for point in poly for coord in point])
        mesh.validate(clean_customdata=False)
        mesh.update()
        ob = bpy.data.objects.new(self.name, mesh)
        (collection or bpy.context.collection).objects.link(ob)
        if rig:
            parents = defaultdict(list)
            for i, weights in enumerate(self.weights):
                if isinstance(weights, str):
                    parents[(weights, 1)].append(i)
                else:
                    for name, value in weights.items():
                        parents[(name, value)].append(i)
            for (name, value), verts in parents.items():
                if name not in rig.data.bones:
                    raise ValueError("Missing bone: " + name)
                vg = ob.vertex_groups.get(name) or ob.vertex_groups.new(name=name)
                vg.add(verts, value, "REPLACE")
            ob.parent = rig
            modifier = ob.modifiers.new("Controls", "ARMATURE")
            modifier.object = rig
        return ob


def skeleton(name, bones, lengths=None):
    """Local axes coincide with glTF axes for all controls. +Z in Blender becomes +Y in glTF."""
    skeleton = bpy.data.armatures.new(name)
    rig = bpy.data.objects.new(name, skeleton)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for key, (parent, point) in bones.items():
        bone = skeleton.edit_bones.new(key)
        bone.head = V(point)
        bone.tail = V(point) + Z*(lengths or {}).get(key, .085)
        bone.roll = 0
        if parent:
            bone.parent = skeleton.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    skeleton.display_type = "STICK"
    rig.show_in_front = True
    rig.select_set(False)
    return rig


def pose(rig, key, when, angles=None, offset=None, scale=None):
    bone = rig.pose.bones[key]
    if angles is not None:
        bone.rotation_mode = "XYZ"
        bone.rotation_euler = angles
        bone.keyframe_insert(data_path="rotation_euler", frame=when)
    if offset is not None:
        bone.location = offset
        bone.keyframe_insert(data_path="location", frame=when)
    if scale is not None:
        bone.scale = scale
        bone.keyframe_insert(data_path="scale", frame=when)


def export_glb(path,start=1):
    bpy.context.scene.frame_set(start)
    bpy.context.view_layer.update()
    bpy.ops.export_scene.gltf(filepath=str(path), check_existing=False, export_format="GLB",
                              export_yup=True, export_apply=False, export_normals=True,
                              export_skins=True, export_influence_nb=4, export_leaf_bone=False,
                              export_morph=True, export_morph_normal=False, export_try_sparse_sk=True,
                              export_animations=True, export_animation_mode="ACTIONS",
                              export_force_sampling=False, export_optimize_animation_size=True,
                              export_optimize_animation_keep_anim_armature=False,
                              export_cameras=False, export_lights=False, export_image_format='AUTO',
                              export_materials='EXPORT', export_texcoords=True, export_jpeg_quality=92,
                              export_loglevel=-1)

def focus(ob, point):
    ob.rotation_euler = (V(point)-ob.location).to_track_quat('-Z', 'Y').to_euler()
