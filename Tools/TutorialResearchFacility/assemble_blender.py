"""Assemble editable mesh instances from a grid specification, optionally render the tutorial.

blender -b -P assemble_blender.py -- --output /path/to/facility.blend
"""
import argparse
import hashlib
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from assemble_layout import FAMILIES, SOURCE, compile_layout


def catalog():
    templates, audit = {}, {}
    materials, images, hashes = set(), set(), set()
    for group in FAMILIES:
        family = SOURCE / group
        rows = json.loads((family / "manifest.json").read_text(encoding="utf-8-sig"))["assets"]
        names = [r["name"] for r in rows]
        with bpy.data.libraries.load(str(family / f"{group}.blend"), link=True) as (available, loaded):
            assert set(names) <= set(available.objects), (group, set(names) - set(available.objects))
            loaded.objects = names
        for obj in loaded.objects:
            key = obj.name.removeprefix("SM_TRF_")
            assert key not in templates and len(obj.data.materials) == 1, key
            mat = obj.data.materials[0]
            textures = {n.image for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and n.image}
            assert len(textures) == 1 and mat not in materials and not images.intersection(textures), key
            materials.add(mat)
            images.update(textures)
            tex = textures.pop()
            file = family / "Textures" / f"T_TRF_{key}_BC.png"
            digest = hashlib.sha256(file.read_bytes()).hexdigest()
            assert file.is_file() and digest not in hashes and tex.size[0] > 0 and tex.size[1] > 0, key
            hashes.add(digest)
            me = obj.data
            uv = me.uv_layers[0]
            me.calc_loop_triangles()
            uv_areas = []
            for tri in me.loop_triangles:
                a, b, c = [uv.data[i].uv.copy() for i in tri.loops]
                assert all(-0.00001 <= v <= 1.00001 for point in (a, b, c) for v in point), key
                uv_areas.append(abs((b - a).cross(c - a)) / 2)
            if not uv_areas or min(uv_areas) < 1e-13:
                raise ValueError(f"Degenerate painted UV in {key}: {min(uv_areas, default=0)}")
            uv_areas.sort()
            coords = [v.co for v in me.vertices]
            bounds = [round(fn(p[i] for p in coords), 5) for fn in (min, max) for i in range(3)]
            templates[key] = obj
            audit[key] = dict(group=group, triangles=len(uv_areas), bounds_m=bounds,
                              uv0_area_min=round(uv_areas[0], 14), uv0_area_max=round(uv_areas[-1], 8),
                              texture_wh=list(tex.size), texture_sha256=digest,
                              material=mat.name, image=tex.name)
    return templates, audit


def camera(scene, name, loc, target, ortho=None, lens=26):
    data = bpy.data.cameras.new(name)
    obj = bpy.data.objects.new(name, data)
    scene.collection.objects.link(obj)
    obj.location = loc
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat('-Z', 'Y').to_euler()
    data.clip_start = 0.035
    data.clip_end = 300
    if ortho:
        data.type = "ORTHO"
        data.ortho_scale = ortho
    data.lens = lens
    return obj


def light(scene, name, kind, loc, color, energy):
    data = bpy.data.lights.new(name, kind)
    obj = bpy.data.objects.new(name, data)
    scene.collection.objects.link(obj)
    obj.location = loc
    data.color = color
    data.energy = energy
    return obj


def build(args):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    spec = json.loads(args.spec.read_text(encoding="utf-8-sig"))
    layout = compile_layout(spec)
    templates, audit = catalog()
    for group in sorted({p["group"] for p in layout["meshes"]}):
        scene.collection.children.link(bpy.data.collections.new(group))
    for p in layout["meshes"]:
        source = templates[p["key"]]
        instance = bpy.data.objects.new(p["label"], source.data)
        bpy.data.collections[p["group"]].objects.link(instance)
        instance.location = p["location_m"]
        instance.rotation_euler.z = math.radians(p["yaw"])
    for i, p in enumerate(layout["lights"]):
        color = (1, .74, .48) if p["warm"] else (.82, .91, 1)
        lamp = light(scene, f'{p["group"]}_Light_{i:02}', "POINT", p["xyz"], color, p["lumens"] * .043)
        lamp.data.shadow_soft_size = .35
    sun = light(scene, "Overhead diffuse light", "SUN", (0, 0, 12), (1, .90, .78), 2.3)
    sun.rotation_euler = tuple(math.radians(a) for a in (25, -32, -34))
    sun.data.angle = math.radians(16)
    scene.world = bpy.data.worlds.new("Facility ambient")
    scene.world.use_nodes = True
    background = scene.world.node_tree.nodes.get("Background")
    background.inputs["Color"].default_value = (.40, .46, .52, 1)
    background.inputs["Strength"].default_value = .52
    positions = [p["location_m"] for p in layout["meshes"]]
    centre = [(min(p[i] for p in positions) + max(p[i] for p in positions)) / 2 for i in (0,1)]
    span = max(max(p[i] for p in positions) - min(p[i] for p in positions) for i in (0,1))
    cx, cy = centre
    overview = camera(scene, "Facility overview", (cx + 27, cy - 3.8, 64),
                      (cx, cy, .65), ortho=span * 1.12)
    bpy.context.view_layer.update()
    target = Vector((cx, cy, .65))
    rotation = overview.rotation_euler.to_quaternion()
    right, up = (rotation @ Vector(axis) for axis in ((1, 0, 0), (0, 1, 0)))
    aspect = 1840 / 1040
    # Allow long north-south layouts to fill the shorter screen dimension.
    width = overview.data.ortho_scale
    for obj in scene.objects:
        if obj.type == "MESH":
            for corner in obj.bound_box:
                offset = obj.matrix_world @ Vector(corner) - target
                width = max(width, 2.06 * abs(right.dot(offset)), 2.06 * aspect * abs(up.dot(offset)))
    overview.data.ortho_scale = width
    scene.camera = overview
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 14
    scene.cycles.use_denoising = True
    scene.render.threads_mode = 'FIXED'
    scene.render.threads = 12
    scene.render.resolution_x, scene.render.resolution_y = 1840, 1040
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "AgX"
    for area in bpy.context.screen.areas:
        if area.type == "VIEW_3D":
            area.spaces.active.region_3d.view_perspective = "CAMERA"
            area.spaces.active.shading.color_type = 'TEXTURE'
    args.output.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(args.output.resolve()), relative_remap=True)
    bpy.ops.file.make_paths_relative()
    bpy.ops.wm.save_as_mainfile(filepath=str(args.output.resolve()))
    if args.audit:
        args.audit.write_text(json.dumps(audit, indent=2), encoding="utf-8")
    if not args.previews:
        return
    args.previews.mkdir(parents=True, exist_ok=True)
    # A neutral studio ground only appears in the review renders.
    bpy.ops.mesh.primitive_plane_add(size=300, location=(cx, cy, -3.17 if layout["flood_bay"] else -.24))
    ground = bpy.context.object
    m = bpy.data.materials.new("Review backdrop")
    m.diffuse_color = (.105, .13, .14, 1)
    ground.data.materials.append(m)
    scene.render.filepath = str((args.previews / "FacilityOverview.png").resolve())
    bpy.ops.render.render(write_still=True)
    # Interior and stair reference shots are tied to this authored tutorial.
    if spec != json.loads((SOURCE / "tutorial.json").read_text(encoding="utf-8-sig")):
        return
    for title, eye, target, lens in [
        ("ResearchRoom", (9.1,-5.0,2.18), (13.65,-8.55,1.10), 19),
        ("GlassLab", (11.9,-7.36,1.75), (11.0,-10.92,1.15), 21),
        ("ExhaustWall", (8.55,-7.6,1.8), (15.9,-7.7,2.8), 23),
        ("FloorServices", (-5.5,13.35,1.6), (-1.5,15.35,.72), 20),
        ("FloorCables", (5.7,-13.7,1.45), (6.05,-11.5,.04), 19),
        ("FenceStores", (-9.04,7.60,1.96), (-14.95,9.85,1.06), 22),
        ("FloodOverlook", (0.9,-.25,2.65), (-1.35,-5.65,-1.8), 18),
        ("StairAccess", (-2.86,-18.37,1.78), (-4.06,-24.22,1.87), 22),
        ("SecureStores", (-11.3,7.95,1.86), (-17.2,7.6,1.00), 22),
    ]:
        scene.camera = camera(scene, title, eye, target, lens=lens)
        scene.render.resolution_x, scene.render.resolution_y = 1300, 780
        scene.render.filepath = str((args.previews / (title + ".png")).resolve())
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--spec", type=Path, default=SOURCE / "tutorial.json")
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--audit", type=Path)
    parser.add_argument("--previews", type=Path)
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    build(parser.parse_args(arguments))
