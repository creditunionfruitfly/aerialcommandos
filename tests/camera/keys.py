"""Bake disposable grey rehearsal geometry from evaluated Blender poses.

The set and the two studio cameras share the film's frame numbers. Geometry
is clustered in camera space for the diagnostic frames only. No textures,
video frames or post effects are involved. Run from the repository root.
"""
import hashlib
import json
import struct
import sys
from pathlib import Path

import bpy
import numpy as np

root, out = map(Path, sys.argv[sys.argv.index('--') + 1:])
plan = json.loads((root / 'data/art/keys.json').read_text())
out.mkdir(parents=True, exist_ok=True)


def emit(obj, inverse, tangent, tube):
    mesh = obj.data
    if not mesh.polygons:
        return
    # The RaySynapse picker works with fixed topology. Collapse sub-pixel
    # vertices to a representative at the original depth, retaining silhouettes.
    local = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get('co', local)
    local = local.reshape((-1, 3))
    transform = np.asarray(obj.matrix_world)
    coords = local @ transform[:3, :3].T + transform[:3, 3]
    view = coords @ inverse[:3, :3].T + inverse[:3, 3]
    if view[:, 2].min() >= 0:
        return
    depth = np.maximum(-view[:, 2], .025)
    step = tangent / 140
    cells = np.column_stack([view[:, 0] / depth, view[:, 1] / depth, np.log(depth) / 9])
    visible = np.abs(cells[:, :2]) <= tangent * np.array([.6, .45])
    if not np.all(np.any(visible, axis=0)) and len(view) > 48:
        return
    cells = np.round(cells / step).astype(np.int64).clip(-1048575, 1048575)
    hashes = cells[:, 0] + (cells[:, 1] << 21) + (cells[:, 2] << 42)
    _, ids, groups = np.unique(hashes, return_index=True, return_inverse=True)
    if len(ids) < 3:
        return
    faces = mesh.loop_triangles
    tris = np.empty(len(faces) * 3, dtype=np.int32)
    faces.foreach_get('vertices', tris)
    indices = ids[groups.reshape(-1)[tris]].reshape((-1, 3))
    if tube:
        kinds = np.empty(len(faces), dtype=np.int32)
        faces.foreach_get('material_index', kinds)
    else:
        kinds = np.full(len(faces), -1, dtype=np.int32)
    extent = view[indices] / depth[indices, None]
    keep = np.all(indices != np.roll(indices, 1, axis=1), axis=1)
    keep &= extent[:, :, 2].min(axis=1) < 0
    for axis, edge in enumerate((.56, .42)):
        keep &= (extent[:, :, axis].min(axis=1) < tangent * edge)
        keep &= (extent[:, :, axis].max(axis=1) > -tangent * edge)
    indices = indices[keep]
    kinds = kinds[keep]
    # The TV's curved phosphor carries the live second view, never the bezel.
    screen = [i for i, mat in enumerate(mesh.materials) if mat and mat.name in ('Twin phosphors', 'Tube test')]
    tv = np.isin(kinds, screen)
    for on_screen in (False, True):
        triangles = indices[tv == on_screen]
        if not len(triangles):
            continue
        xyz = coords[triangles][:, :, [0, 2, 1]]
        xyz[:, :, 2] *= -1
        uv = np.zeros((len(triangles), 3, 2), dtype=np.float32)
        if on_screen:
            uv = local[triangles][:, :, [0, 2]] / (plan['room']['tv_width'] * np.array([1, -.75])) + .5
        batch = np.concatenate([xyz, uv], axis=2)
        centre = xyz.mean(axis=1)
        order = np.lexsort((centre[:, 1], centre[:, 2], centre[:, 0]))
        yield on_screen, batch[order].astype('<f4')


def frame(source, frame_no, name):
    scene = bpy.context.scene
    scene.frame_set(frame_no)
    graph = bpy.context.evaluated_depsgraph_get()
    cam = scene.camera.evaluated_get(graph)
    inverse = np.asarray(cam.matrix_world.inverted())
    focal = cam.data.lens
    step = cam.data.sensor_width / focal
    counts = [0, 0]
    with (out / f'{name}-{frame_no}.bin').open('wb') as stream:
        for obj in scene.objects:
            if obj.type != 'MESH' or obj.hide_render or not obj.visible_camera or 'thin volume' in obj.name:
                continue
            tube = obj.name.startswith('Receiver • glass')
            for screen, batch in emit(obj.evaluated_get(graph), inverse, step, tube):
                tone = 90 + hashlib.sha256(obj.name.encode()).digest()[0] % 112
                stream.write(struct.pack('<II', len(batch), 0 if screen else tone))
                stream.write(batch.tobytes())
                counts[int(screen)] += len(batch)
    print(source, name, frame_no, counts, flush=True)


files = ('meanwhile-in-the-keys.blend', 'tv/fruit-pod.blend', 'tv/studio.blend')
for index, source in enumerate(files):
    bpy.ops.wm.open_mainfile(filepath=str(root / 'film' / source), load_ui=False, use_scripts=False)
    for number in plan['review']:
        if index == 0:
            frame(source, number, 'house')
        elif index == 1 and plan['markers']['K02_Screen'][0] <= number <= plan['markers']['K02_Screen'][1]:
            frame(source, number, 'news')
        elif index == 2 and number >= plan['markers']['K03_Room'][0]:
            frame(source, number, 'news')
