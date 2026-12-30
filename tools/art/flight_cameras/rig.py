"""Author the Act 1 gameplay rails and two live reveal lenses.

Regenerate the editable scene from the flight sheet with
  blender -b --factory-startup --python-exit-code 1 -P tools/art/flight_cameras/rig.py -- --author
After adjusting the cameras or handles in Blender use
  blender -b --factory-startup art/flight-cameras/act-one.blend --python-exit-code 1 -P tools/art/flight_cameras/rig.py -- --export
Use --check in place of --export to compare without writing.

The paths are local to the recorded pass. A positive X runs to starboard
of the flight line. The reveal cameras live separately in hull and pilot
space. Neither the campaign's aircraft nor the terrain needs duplicating.
"""
import json
import math
from pathlib import Path
import sys
import tempfile

import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "art/flight-cameras/act-one.blend"
EXPORT = ROOT / "data/flight/act-one-cameras.json"


def read(name):
    return json.loads((ROOT / "data" / name).read_text())


def stage(point):
    x, up, south = point
    return Vector((x, -south, up))


def game(point):
    x, north, up = point
    return [round(v + 0., 6) for v in (x, up, -north)]


def group(scene, name):
    collection = bpy.data.collections.new(name)
    scene.collection.children.link(collection)
    return collection


def curve(collection, spec, number, sign, bounds):
    name = "rail." + spec["name"] + (".port" if sign < 0 else ".starboard")
    model = bpy.data.curves.new(name, 'CURVE')
    model.dimensions = '3D'
    path = model.splines.new('BEZIER')
    path.bezier_points.add(len(spec["points"]) - 1)
    for key, (x, y, z) in zip(path.bezier_points, spec["points"]):
        key.co = stage((x * sign, y, z))
        key.handle_left_type = key.handle_right_type = 'AUTO'
    obj = bpy.data.objects.new(name, model)
    collection.objects.link(obj)
    obj["mission"] = number
    obj["lens_mm"] = float(spec["lens_mm"])
    obj["height_m"] = spec.get("height_m", bounds)


def camera(scene, collection, name, start, duration, keys, focal, sensor):
    lens = bpy.data.cameras.new(name)
    lens.sensor_fit = 'VERTICAL'
    lens.sensor_height = sensor
    lens.lens = focal
    cam = bpy.data.objects.new(name, lens)
    cam.rotation_mode = 'QUATERNION'
    collection.objects.link(cam)
    marker = scene.timeline_markers.new(name, frame=start)
    marker.camera = cam
    cam["frames"] = duration
    for i, (eye, aim) in enumerate(keys):
        frame = start + round(i * duration / (len(keys)-1))
        cam.location = eye
        cam.rotation_quaternion = (aim - eye).to_track_quat('-Z', 'Y')
        lens.dof.focus_distance = (eye - aim).length
        cam.keyframe_insert(data_path="location", frame=frame)
        cam.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        lens.keyframe_insert(data_path="dof.focus_distance", frame=frame)
    return cam


def author():
    plan = read("flight/act-one.json")
    edit = plan["edit"]
    mission = read("missions/going-bananas.json")
    reveal = plan["reveal"]
    scene = bpy.context.scene
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    scene.name = "Act 1 · Flight paths"
    scene.render.resolution_x, scene.render.resolution_y = edit["aspect"]
    fps = scene.render.fps = edit["fps"]
    frames = round(mission["flight"]["reveal_s"] * fps)
    routine = round(read("gags.json")["vitamin_c"]["beats"]["boss"]["seconds"] * fps)
    scene.frame_start = 1
    scene.frame_end = frames + routine
    collection = group(scene, "Big Peel · Live cameras")
    keys = []
    for i in range(edit["keys"]):
        s = i / (edit["keys"] - 1)
        t = s * s * (3 - 2*s)
        v = Vector(reveal["camera_in"]).lerp(Vector(reveal["camera_out"]), t)
        keys.append((stage((v.x, v.y, -v.z)), stage((0, reveal["aim_y_m"], 0))))
    focal = .5 * edit["sensor_height_mm"] / math.tan(.5 * math.radians(reveal["fov_deg"]))
    scene.camera = camera(scene, collection, "Big Peel", 1, frames, keys, focal, edit["sensor_height_mm"])
    pilot = read("cameras.json")["pilot"]["lens_mm"]
    sensor = 2 * pilot * math.tan(.5 * math.radians(reveal["portrait_fov_deg"]))
    cockpit = (stage(reveal["portrait_eye"]), stage(reveal["portrait_aim"]))
    camera(scene, collection, "Whole bottle", frames+1, routine, [cockpit, cockpit], pilot, sensor)
    bounds = [0, read("play.json")["simulation"]["max_height_m"]]
    chapters = read("campaign.json")["missions"]
    for n, spec in enumerate(edit["curves"] + [edit["fallback"]], 1):
        mission = n if n <= len(edit["curves"]) else 0
        collection = group(scene, chapters[mission-1]["title"] if mission else "Open flight path")
        for sign in (-1, 1):
            curve(collection, spec, mission, sign, bounds)
    scene.frame_set(1)
    # The scene is camera-only. A temporary output avoids side files on
    # repeated authorship without changing a Blender preference.
    with tempfile.TemporaryDirectory(dir=SOURCE.parent) as directory:
        path = Path(directory) / SOURCE.name
        bpy.ops.wm.save_as_mainfile(filepath=str(path), copy=True, compress=True, check_existing=False)
        path.replace(SOURCE)


def export():
    scene = bpy.context.scene
    rails, clips = [], []
    for obj in sorted(scene.objects, key=lambda o: o.name):
        if not obj.name.startswith("rail."):
            continue
        spline = obj.data.splines[0]
        points = [game(obj.matrix_world @ p.co) for p in spline.bezier_points]
        rails.append(dict(name=obj.name, number=obj["mission"], lens=obj["lens_mm"],
                          altitude=list(obj["height_m"]), points=points))
    for marker in sorted(scene.timeline_markers, key=lambda m: m.frame):
        obj = marker.camera
        keys = []
        count = obj["frames"]
        fps = scene.render.fps
        # Read evaluated poses including hand-edited curves or constraints.
        frames = {marker.frame, marker.frame+count}
        for animated in (obj, obj.data):
            data = animated.animation_data
            if not data or not data.action:
                continue
            for layer in data.action.layers:
                for strip in layer.strips:
                    for bag in strip.channelbags:
                        for path in bag.fcurves:
                            frames.update(round(k.co.x) for k in path.keyframe_points)
        for frame in sorted(frames):
            if not marker.frame <= frame <= marker.frame+count:
                continue
            scene.frame_set(frame)
            lens = obj.data
            eye = obj.matrix_world.translation
            focus = obj.matrix_world @ Vector((0, 0, -lens.dof.focus_distance))
            keys.append(dict(t=(frame-marker.frame)/fps, eye=game(eye), at=game(focus),
                             focal=round(lens.lens, 6)))
        clips.append(dict(name=marker.name, duration=count/fps, sensor=round(lens.sensor_height, 6), keys=keys))
    if not rails or len(clips) != 2:
        raise ValueError("Expected two timeline cameras and named gameplay rails")
    payload = dict(_source="Evaluated in Blender from art/flight-cameras/act-one.blend by "
                   "tools/art/flight_cameras/rig.py. Original live shot design from data/flight/act-one.json. "
                   "Metres relative to each replay event, hull or cockpit. Times in seconds and lenses in mm.",
                   clips=clips, rails=rails)
    return json.dumps(payload, indent=2, ensure_ascii=False) + "\n"


if __name__ == "__main__":
    task = sys.argv[sys.argv.index("--")+1]
    if task == "--author":
        author()
    elif Path(bpy.data.filepath).resolve() != SOURCE or task not in ("--check", "--export"):
        raise ValueError("Choose --author or load the flight camera scene and choose --check or --export")
    sheet = export()
    if task == "--check":
        if sheet != EXPORT.read_text():
            raise ValueError("The game camera sheet differs from the editable Blender source")
    else:
        EXPORT.write_text(sheet)
    print("Act 1 cameras", task, "OK")
