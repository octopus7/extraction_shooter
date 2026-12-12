"""Blender 4.5 batch builder. Use -- Furniture, -- BathroomLaundry or -- Kitchen."""
import importlib
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft as c


MODULES = {"Kitchen": "kitchen", "BathroomLaundry": "bathroom", "Furniture": "furniture"}


def catalog(items, output, quick=False, angle=30, columns=None):
    """Render a contact sheet of actual meshes, normalized only for inspection."""
    scene = bpy.context.scene
    orient = math.radians(angle)
    horizontal = Vector((1, 0, 0))
    up = Vector((0, math.sin(orient), math.cos(orient)))
    towards = horizontal.cross(up)
    pitch = 2.32
    cols = columns or min(4 if len(items) % 4 == 0 else 5, len(items))
    rows = math.ceil(len(items) / cols)
    for i, obj in enumerate(items):
        obj.rotation_euler.z = math.radians(-23)
        rot = obj.rotation_euler.to_matrix()
        coords = [rot @ v.co for v in obj.data.vertices]
        xs, ys = [p.x for p in coords], [up.dot(p) for p in coords]
        s = 1.94 / max(max(xs)-min(xs), max(ys)-min(ys))
        obj.scale = (s, s, s)
        row, col = divmod(i, cols)
        count = min(cols, len(items) - row * cols)
        x = (col-(count-1)*.5)*pitch - .5*s*(min(xs)+max(xs))
        y = ((rows-1)*.5-row)*pitch*.91 - .5*s*(min(ys)+max(ys))
        obj.location = (x, y/up.y, 0)

    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 4 if quick else 20
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.view_settings.view_transform = 'AgX'
    scene.view_settings.look = 'AgX - Medium High Contrast'
    scene.world = bpy.data.worlds.new('Softbox')
    scene.world.use_nodes = True
    sky = scene.world.node_tree.nodes["Background"].inputs
    sky["Strength"].default_value = .52
    sky["Color"].default_value = (.78, .83, 1, 1)
    bpy.ops.mesh.primitive_plane_add(size=140, location=(0, 0, -.004))
    ground = bpy.context.object
    ground.name = "Studio"
    mat = bpy.data.materials.new("Porcelain sweep")
    mat.diffuse_color = (.63, .51, .4, 1)
    ground.data.materials.append(mat)
    for direction, strength, softness, color in [
            ((-5, -6, 9), 3.6, 32, (1, .89, .79)),
            ((6, -3, 4), 1.25, 50, (.88, .94, 1)),
            ((0, 5, 4), 2, 30, (1, .86, .67))]:
        bpy.ops.object.light_add(type='SUN', location=direction)
        light = bpy.context.object
        light.rotation_euler = (-light.location).to_track_quat('-Z', 'Y').to_euler()
        light.data.energy = strength
        light.data.angle = math.radians(softness)
        light.data.color = color
    bpy.ops.object.camera_add(location=towards*40)
    camera = bpy.context.object
    camera.rotation_euler = (-towards).to_track_quat('-Z', 'Y').to_euler()
    camera.data.type = 'ORTHO'
    camera.data.ortho_scale = max(pitch*cols, pitch*.91*rows) + .25
    scene.camera = camera
    cell = 310 if quick else 510
    scene.render.resolution_x = cell*cols
    scene.render.resolution_y = round(cell*.91*rows)
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'JPEG' if output.suffix == '.jpg' else 'PNG'
    scene.render.image_settings.quality = 95
    scene.render.filepath = str(output)
    bpy.ops.render.render(write_still=True)


def main(args):
    group = args[0]
    draft = '--draft' in args
    c.setup(group, draft)
    module = importlib.import_module(MODULES[group])
    if draft and '--only' in args:
        for routine in args[args.index('--only')+1:]:
            getattr(module, routine)()
    else:
        module.build()
        assert set(c.objects) == {k for k, v in c.TARGETS.items() if v['category'] == group}
    if draft:
        path = c.SCRATCH / (group + '.jpg')
    else:
        path = c.OUT / 'Previews' / (group + '.png')
        data = dict(category=group, assets=c.records)
        (c.OUT / 'Manifests' / (group + '.json')).write_text(json.dumps(data, indent=2))
        for i, obj in enumerate(c.objects.values()):
            row, col = divmod(i, 4)
            obj.location = ((col-1.5)*3.1, (1-row)*3.1, 0)
        # Save true-size geometry separately from the display layout.
        bpy.ops.object.select_all(action='DESELECT')
        bpy.ops.wm.save_as_mainfile(filepath=str(c.OUT / f'Cottage_{group}.blend'), compress=True)
    catalog(list(c.objects.values()), path, draft)
    print("COTTAGE_SHEET", path)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index('--')+1:])
