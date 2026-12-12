"""Review the 28 saved Blender assets at physical scale in three small vignettes."""
import math
from pathlib import Path
import sys

import bpy
from mathutils import Vector, Matrix

root = Path(__file__).resolve().parents[2]
art = root / 'TunaSweeper/SourceArt/Environment/CottageInteriors'
draft = '--draft' in sys.argv
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
collection = scene.collection
library = {}
used = set()
for group in ('Kitchen', 'BathroomLaundry', 'Furniture'):
    with bpy.data.libraries.load(str(art / ('Cottage_' + group + '.blend'))) as (src, out):
        out.objects = [name for name in src.objects if name.startswith("SM_Cottage_")]
    for obj in out.objects:
        library[obj.name.removeprefix("SM_Cottage_")] = obj
assert len(library) == 28


def place(name, x, y, z=0, yaw=0):
    obj = library[name].copy()
    assert all(abs(s-1) < .00001 for s in obj.scale)
    collection.objects.link(obj)
    obj.location = base + turn @ Vector((x/100, y/100, z/100))
    obj.rotation_euler = (turn @ Matrix.Rotation(math.radians(yaw), 3, 'Z')).to_euler()
    used.add(name)


def painted(name, color):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    return mat


cream = painted("Warm biscuit", (.88, .69, .48))
trim = painted("Caramel edge", (.44, .198, .079))
floor = painted("Toasted vanilla", (.66, .44, .27))
back = painted("Studio sweep", (.29, .188, .152))
milk = painted("Buttermilk", (.88, .774, .585))


def island(x, y, heading, w, d):
    global base, turn
    base = Vector((x/100, y/100, 0))
    turn = Matrix.Rotation(math.radians(heading), 3, 'Z')
    for z, size, h, mat in [(-.24, -.07, .12, trim), (-.136, .015, .088, cream),
                            (-.048, 0, .096, floor)]:
        bpy.ops.mesh.primitive_cube_add(size=1, location=base + Vector((0, 0, z)))
        obj = bpy.context.object
        obj.dimensions = (w/100+size, d/100+size, h)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        obj.rotation_euler = turn.to_euler()
        obj.data.materials.append(mat)
        edge = obj.modifiers.new("Soft rim", "BEVEL")
        edge.width = .042
        edge.segments = 4
        obj.modifiers.new("Clean top", "WEIGHTED_NORMAL")


def panel(x, y, width, height):
    for h, w, d, thick, material in [
        (height/2, width, 9, height, milk),
        (height, width+3, 13, 5, cream),
        (7, width+1, 12, 12, trim),
        (16, width+1, 11, 6, cream)]:
        loc = base + turn @ Vector((x/100, y/100, h/100))
        bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
        obj = bpy.context.object
        obj.dimensions = (w/100, d/100, thick/100)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        obj.rotation_euler = turn.to_euler()
        obj.data.materials.append(material)
        edge = obj.modifiers.new("Moulding", "BEVEL")
        edge.width = .019
        edge.segments = 3
        obj.modifiers.new("Plane normals", "WEIGHTED_NORMAL")


island(-297, 122, -12, 466, 426)
panel(0, 207, 460, 252)
place("Refrigerator", -157, 145)
place("SinkCabinet", 1, 145)
place("StoveOven", 157, 145)
place("ElectricKettle", 74, 160, 93.02, -14)
place("FoldedNapkin", 66, 123, 93.02, -8)
place("CookingPot", 135.4, 134.3, 120.46, 6)
place("WindowCurtains", -14, 191, 143)
place("MilkCan", 183, 52)
place("PantryShelf", -181, -23, 0, 86)
place("RoundRug", 3, -87)
place("DiningTable", 3, -87, 1.4)
place("CanisterSet", 0, -62, 63.9, -6)
place("Stool", -107, -127)
place("Stool", 115, -89)

island(234, 161, 11, 416, 345)
panel(0, 166, 407, 139)
place("LaundryShelf", -116, 98)
place("WashingMachine", -116, 98)
place("LaundryHamper", -128, -4, 0, 12)
place("DetergentSet", -91, 86, 160.52)
place("BedroomCabinet", 3, 110)
place("TowelStack", 3, 103, 89.8, -8)
place("Toilet", 143, 105, 0, -17)
place("Bathtub", 65, -64, 0, math.degrees(-1.45))
place("Washbasin", 78, 133.5, 68)

island(68, -280, -14, 393, 321)
place("Sofa", -21, 86)
place("Nightstand", 145, 88)
place("BedsideLamp", 145, 88, 70.99)
place("OvalRug", -15, -66)
place("CoffeeTable", -15, -64, 1.36)
place("FloorCushion", 130, -94, 0, 22)
assert used == library.keys()

bpy.ops.mesh.primitive_plane_add(size=180, location=(0, 0, -.302))
bpy.context.object.data.materials.append(back)
scene.world = bpy.data.worlds.new("Milk glass")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs["Color"].default_value = (.82, .85, 1, 1)
scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = .55
for loc, power, size, tint in [((-5, -5, 9), 1350, 5.3, (1, .81, .65)),
                               ((6, -1, 7), 850, 5, (1, .91, .83)),
                               ((-1, 6, 6), 1850, 5, (1, .71, .48))]:
    bpy.ops.object.light_add(type='AREA', location=loc)
    light = bpy.context.object
    light.data.shape = 'DISK'
    light.data.size = size
    light.data.energy = power
    light.data.color = tint
    light.rotation_euler = (-light.location).to_track_quat('-Z', 'Y').to_euler()
aim = Vector((-.51, -.21, .56))
bpy.ops.object.camera_add(location=aim + Vector((0, -13, 11.6)))
cam = bpy.context.object
cam.rotation_euler = (aim-cam.location).to_track_quat('-Z', 'Y').to_euler()
cam.data.type = "ORTHO"
cam.data.ortho_scale = 13.12
scene.camera = cam
scene.render.engine = 'CYCLES'
scene.cycles.samples = 4 if draft else 36
scene.cycles.use_denoising = True
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.render.resolution_x, scene.render.resolution_y = 2080, 1344
scene.render.resolution_percentage = 50 if draft else 100
scene.render.filepath = str(root/'TunaSweeper/Saved/CottageInteriors/Room.png' if draft
                            else art/'Previews/Cottage.png')
bpy.ops.render.render(write_still=True)
