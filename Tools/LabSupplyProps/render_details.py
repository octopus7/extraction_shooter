"""Studio proofs of the actual meshes. The contact sheet fits each silhouette independently."""
from pathlib import Path
import json
import math
import os
import bpy
from mathutils import Vector, Matrix

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'TunaSweeper/SourceArt/Environment/LabSupplyProps'
bpy.ops.wm.open_mainfile(filepath=str(OUT/'LabSupplyProps.blend'))
manifest = json.loads((OUT/'model_manifest.json').read_text())
originals = [bpy.data.objects[e['name']] for e in manifest['assets']]
scene = bpy.data.scenes.new('Catalog')
bpy.context.window.scene = scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 28
scene.cycles.use_denoising = True
scene.render.threads_mode = 'FIXED'
scene.render.threads = 12
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.world = bpy.data.worlds.new('Neutral fill')
scene.world.use_nodes = True
background = scene.world.node_tree.nodes['Background']
background.inputs[0].default_value = (.72,.78,.86,1)
background.inputs[1].default_value = .55


def add(name,data):
    obj = bpy.data.objects.new(name,data)
    scene.collection.objects.link(obj)
    return obj


camera = add('Catalog camera',bpy.data.cameras.new('Orthographic'))
camera.data.type = 'ORTHO'
camera.data.clip_end = 120
scene.camera = camera
for pos,power,size,color in [((-5,-6,11),1480,5,(1,.90,.79)),
                             ((1,8,8),1230,4,(.86,.93,1)),((8,-3,7),680,5,(.94,.98,1))]:
    light = add('Softbox',bpy.data.lights.new('Studio','AREA'))
    light.location = pos
    light.rotation_euler = (-light.location).to_track_quat('-Z','Y').to_euler()
    light.data.energy = power
    light.data.shape = 'DISK'
    light.data.size = size
    light.data.color = color
floor = bpy.data.meshes.new('Sweep')
floor.from_pydata([(-48,-48,0),(48,-48,0),(48,48,0),(-48,48,0)],[],[(0,1,2,3)])
add('Warm grey sweep',floor)
paper = bpy.data.materials.new('Warm grey')
paper.diffuse_color = (.44,.43,.40,1)
floor.materials.append(paper)
ink = bpy.data.materials.new('Lettering')
ink.use_nodes=True
emission = ink.node_tree.nodes.new('ShaderNodeEmission')
emission.inputs[0].default_value = (.027,.045,.048,1)
ink.node_tree.links.new(emission.outputs[0],ink.node_tree.nodes['Material Output'].inputs[0])
fontpath = Path('C:/Windows/Fonts/malgunbd.ttf')
font = bpy.data.fonts.load(str(fontpath)) if fontpath.is_file() else None
names=['금속 작업대','개방형 철제 선반','낮은 수납장','이동식 카트','작업용 의자','벽걸이 제어함',
       '대형 분석 장비','실험 싱크대','시료 용기와 트레이','팔레트','밀폐형 보급 상자','박스 적재 묶음']
angles = [-29,-28,28,32,33,30,27,25,29,29,31,30]


def setup(tilt, span, width, height):
    t=math.radians(tilt)
    camera.location=(0,-22*math.cos(t),22*math.sin(t))
    camera.rotation_euler=(math.pi/2-t,0,0)
    camera.data.ortho_scale=span
    scene.render.resolution_x=width
    scene.render.resolution_y=height
    bpy.context.view_layer.update()
    return math.sin(t),math.cos(t)


def pose(i, center, width, height, basis):
    sn,cs=basis
    theta=math.radians(angles[i])
    obj=add('Display '+originals[i].name,originals[i].data)
    obj.color=(.11,.33,0,1)
    obj.rotation_euler.z=theta
    points=[Matrix.Rotation(theta,3,'Z') @ v.co for v in obj.data.vertices]
    px=[p.x for p in points]
    py=[sn*p.y+cs*p.z for p in points]
    scale=min(width/(max(px)-min(px)),height/(max(py)-min(py)))
    obj.scale=(scale,)*3
    obj.location=(center[0]-scale*(min(px)+max(px))/2,
                  (center[1]-scale*(min(py)+max(py))/2)/sn,0)
    return obj


def caption(i,x,y):
    curve=bpy.data.curves.new('Caption','FONT')
    if font:
        curve.font=font
    curve.body=f'{i+1:02}   '+(names[i] if font else manifest['assets'][i]['key'])
    curve.align_x='CENTER'
    curve.align_y='CENTER'
    curve.size=.148 if font else .10
    curve.materials.append(ink)
    obj=add('Caption',curve)
    obj.matrix_world=camera.matrix_world @ Matrix.Translation((x,y,-4))
    obj.visible_shadow=False
    obj.visible_diffuse=False
    obj.visible_glossy=False


def render(name):
    scene.render.filepath=str(OUT/'Previews'/(name+'.png'))
    bpy.ops.render.render(scene=scene.name,write_still=True)


if not os.getenv('LSP_SHEET_ONLY'):
    for i,entry in enumerate(manifest['assets']):
        obj=pose(i,(0,.01),1.68,1.51,setup(27 if i not in (7,8,9,11) else 32,2,800,800))
        render('Model_'+entry['key'])
        if i==0:
            strength=bpy.data.materials['M_LSP_Surface'].node_tree.nodes['DirtStrength']
            for label,value in [('Base',0),('Dust',1.8)]:
                strength.inputs[1].default_value=value
                render('CloseWear_'+label)
            strength.inputs[1].default_value=.35
        bpy.data.objects.remove(obj,do_unlink=True)

basis=setup(25,8,2160,1512)
for i in range(12):
    x=(i%4-1.5)*1.96
    y=(1-i//4)*1.82
    pose(i,(x,y+.135),1.66,1.32,basis)
    caption(i,x,y-.69)
render('Models_12_Sheet')
print('LSP_DETAIL_RENDERS_PASSED')
