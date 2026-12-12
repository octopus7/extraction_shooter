"""Shared centimetre modelling and atlas shading for the Cottage collection.

Pieces are authored around their local origin in metres. We collapse the finished
assembly into one draw section using corner colour R/G for metal and roughness.
"""
import json
import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector, Matrix

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "TunaSweeper/SourceArt/Environment"
OUT = ART / "CottageInteriors"
SCRATCH = ROOT / "TunaSweeper/Saved/CottageInteriors"
PREVIOUS = ART / "InteriorAdditions"
TARGETS = {a["name"].removeprefix("SM_InteriorAdditions_"): a
           for a in json.loads((PREVIOUS / "model_manifest.json").read_text())["assets"]
           if a["name"] != "SM_InteriorAdditions_Bed"}
TILES = {
    "Pink": (0, 0, .04, .39), "Ivory": (1, 0, .02, .31),
    "Oak": (2, 0, 0, .54), "Walnut": (3, 0, 0, .55),
    "Steel": (0, 1, .69, .31), "Iron": (1, 1, .44, .52),
    "Brass": (2, 1, .72, .26), "Glass": (3, 1, .16, .17),
    "Gingham": (0, 2, 0, .87), "Rug": (1, 2, 0, .94),
    "Lace": (2, 2, 0, .87), "Floral": (3, 2, .01, .58),
    "Sage": (0, 3, .01, .47), "Terracotta": (1, 3, .01, .52),
    "Turquoise": (2, 3, .06, .21), "Linen": (3, 3, 0, .91),
}
objects = {}
records = []
parts = []
boxes = []


def setup(group, draft=False):
    global category, preview, shader
    category, preview = group, draft
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.scene.unit_settings.system = "METRIC"
    for sub in ("Models", "Previews", "Manifests"):
        (OUT / sub).mkdir(exist_ok=True, parents=True)
    SCRATCH.mkdir(exist_ok=True, parents=True)
    atlas = bpy.data.images.load(str(OUT / "Textures/T_Cottage_Atlas.png"))
    atlas.pack()
    atlas.filepath = "//Textures/T_Cottage_Atlas.png"
    shader = bpy.data.materials.new("M_Cottage_Surface")
    shader.use_nodes = True
    nodes = shader.node_tree.nodes
    wire = shader.node_tree.links.new
    bs = nodes.get("Principled BSDF")
    tex = nodes.new("ShaderNodeTexImage")
    tex.location = (-700, 320)
    tex.image = atlas
    attr = nodes.new("ShaderNodeVertexColor")
    attr.layer_name = "Finish"
    attr.location = (-720, -80)
    sep = nodes.new("ShaderNodeSeparateColor")
    sep.location = (-440, -110)
    wire(attr.outputs[0], sep.inputs[0])
    wire(tex.outputs["Color"], bs.inputs["Base Color"])
    wire(sep.outputs[0], bs.inputs["Metallic"])
    wire(sep.outputs[1], bs.inputs["Roughness"])


def begin(short_name):
    global key
    assert not parts and not boxes and short_name not in objects
    assert TARGETS[short_name]["category"] == category
    key = short_name


def tile_uv(mat, u, v):
    x, y = TILES[mat][:2]
    return ((x + .05 + .90 * min(1, max(0, u))) / 4,
            (3 - y + .05 + .90 * min(1, max(0, v))) / 4)


def _shape(bm, name, mat, bevel=0, smooth=True, uv=None, loc=(0, 0, 0), rot=(0, 0, 0)):
    # Do topology operations in centimetres, before converting the mesh to metres.
    if uv is not None:
        assert len(uv) == len(bm.verts) and not bevel, name
        channel = bm.loops.layers.uv.new("UVMap")
        bm.verts.index_update()
        for face in bm.faces:
            for loop in face.loops:
                loop[channel].uv = tile_uv(mat, *uv[loop.vert.index])
    bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=.0001)
    bmesh.ops.dissolve_degenerate(bm, edges=list(bm.edges), dist=.0001)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    if bevel:
        bm.normal_update()
        edges = [e for e in bm.edges if e.is_manifold and e.calc_face_angle() > .4]
        if edges:
            bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=3, profile=.5,
                            affect='EDGES', clamp_overlap=True)
    bm.normal_update()
    for face in bm.faces:
        face.smooth = smooth
    if smooth:
        for e in bm.edges:
            if e.is_manifold and e.calc_face_angle() > 1.06:
                e.smooth = False
    if uv is None:
        channel = bm.loops.layers.uv.new("UVMap")
        lo = [min(v.co[i] for v in bm.verts) for i in range(3)]
        extent = [max(.001, max(v.co[i] for v in bm.verts) - lo[i]) for i in range(3)]
        for f in bm.faces:
            axis = max(range(3), key=lambda i: abs(f.normal[i]))
            a, b = [(1, 2), (0, 2), (0, 1)][axis]
            if mat in ("Oak", "Walnut") and extent[a] < extent[b]:
                a, b = b, a
            w = max(extent[a], extent[b])
            aspect = .62 if mat in ("Oak", "Walnut") else 1
            for loop in f.loops:
                p = loop.vert.co
                u = .5 + (p[a] - lo[a] - extent[a]*.5) / max(w*aspect, extent[a])
                v = .5 + (p[b] - lo[b] - extent[b]*.5) / max(w*aspect, extent[b])
                loop[channel].uv = tile_uv(mat, u, v)
    bm.transform(Matrix.Scale(.01, 4))
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = Vector(loc) * .01
    obj.rotation_euler = rot
    if smooth and bevel:
        mod = obj.modifiers.new("Planar highlights", 'WEIGHTED_NORMAL')
        mod.keep_sharp = True
    _, _, metal, rough = TILES[mat]
    finish = mesh.color_attributes.new(name="Finish", type="FLOAT_COLOR", domain="CORNER")
    finish.data.foreach_set("color", [metal, rough, 0, 1] * len(mesh.loops))
    mesh.color_attributes.active_color = finish
    mesh.materials.append(shader)
    parts.append((obj, mat))
    return obj


def surface(name, verts_cm, faces, mat='Ivory', bevel=0, smooth=False, uv=None):
    mesh = bpy.data.meshes.new("Section")
    mesh.from_pydata(verts_cm, [], faces)
    mesh.update()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bpy.data.meshes.remove(mesh)
    return _shape(bm, name, mat, bevel, smooth, uv=uv)


def box(name, loc, size, mat='Oak', bevel=1, rot=(0, 0, 0)):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Diagonal((*size, 1)))
    return _shape(bm, name, mat, min(bevel, min(size)*.48), loc=loc, rot=rot)


def cylinder(name, loc, radius, depth, mat='Ivory', axis=(0, 0, 1), vertices=32, bevel=.3):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=vertices,
                          radius1=radius, radius2=radius, depth=depth)
    return _shape(bm, name, mat, min(bevel, radius*.45, depth*.45),
                  loc=loc, rot=Vector(axis).to_track_quat('Z', 'Y').to_euler())


def sphere(name, loc, size, mat='Ivory', rot=(0, 0, 0), segments=20, rings=12):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=.5,
                             matrix=Matrix.Diagonal((*size, 1)))
    return _shape(bm, name, mat, loc=loc, rot=rot)


def _grid(name, rows, mat, loc, rot=(0, 0, 0)):
    n = len(rows[0])
    faces = []
    for i in range(len(rows)):
        a, b = n*i, n*((i+1) % len(rows))
        for j in range(n):
            k = (j+1) % n
            faces.append((a+j, a+k, b+k, b+j))
    obj = surface(name, [p for row in rows for p in row], faces, mat, smooth=True)
    obj.location = Vector(loc) * .01
    obj.rotation_euler = rot
    return obj


def lathe(name, profile, loc=(0, 0, 0), mat='Ivory', scale=(1, 1, 1), segments=48):
    angles = [math.tau*i/segments for i in range(segments)]
    return _grid(name, [[(r*math.cos(a)*scale[0], r*math.sin(a)*scale[1], z*scale[2])
                        for a in angles] for r, z in profile], mat, loc)


def ring(name, loc, major, minor, mat='Brass', axis=(0, 0, 1), scale=(1, 1, 1), segments=40, sides=8):
    profile = [(major + minor*math.cos(math.tau*i/sides), minor*math.sin(math.tau*i/sides))
               for i in range(sides)]
    obj = lathe(name, profile, loc, mat, scale, segments)
    obj.rotation_euler = Vector(axis).to_track_quat('Z', 'Y').to_euler()
    return obj


def pipe(name, points, radius, mat='Brass', cyclic=False, steps=4, sides=8):
    # Parallel transport the section along a cubic centreline to avoid twisting
    # when a spout or pull crosses vertical.
    pts = [Vector(p) for p in points]
    if cyclic and (pts[0]-pts[-1]).length < .0001:
        pts.pop()
    tangent = []
    for i, p in enumerate(pts):
        a = p-pts[i-1] if cyclic or i else pts[1]-p
        b = pts[(i+1) % len(pts)]-p if cyclic or i+1 < len(pts) else a
        tangent.append((a.normalized()+b.normalized()).normalized())
    path = []
    for i in range(len(pts) if cyclic else len(pts)-1):
        j = (i+1) % len(pts)
        a, d = pts[i], pts[j]
        length = (d-a).length / 3
        b, c = a+tangent[i]*length, d-tangent[j]*length
        for k in range(steps):
            t = k/steps
            path.append(a*(1-t)**3 + b*3*t*(1-t)**2 + c*3*t*t*(1-t) + d*t**3)
    if not cyclic:
        path.append(pts[-1])
    rings = []
    n = len(path)
    for i, p in enumerate(path):
        direction = (path[(i+1) % n] - path[i-1]).normalized()
        if not cyclic and i in (0, n-1):
            direction = tangent[0 if i == 0 else -1]
        if i == 0:
            axis = direction.orthogonal().normalized()
        else:
            axis = last.rotation_difference(direction) @ axis
        other = direction.cross(axis)
        rings.append([p + radius*(math.cos(math.tau*j/sides)*axis + math.sin(math.tau*j/sides)*other)
                      for j in range(sides)])
        last = direction
    faces = []
    for i in range(n if cyclic else n-1):
        a, b = sides*i, sides*((i+1) % n)
        for j in range(sides):
            k = (j+1) % sides
            faces.append((a+j, a+k, b+k, b+j))
    if not cyclic:
        faces.extend([tuple(range(sides)), tuple(range((n-1)*sides, n*sides))])
    return surface(name, [p for row in rings for p in row], faces, mat, smooth=True)


def collision(loc, size):
    assert min(size) > 0
    boxes.append((Vector(loc), Vector(size)))


def _export(obj, hulls):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    helpers = []
    for i, (loc, size) in enumerate(hulls):
        name = f'UCX_{obj.name}_{i:02}'
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Diagonal((*size, 1)))
        bm.transform(Matrix.Translation(loc))
        mesh = bpy.data.meshes.new(name)
        bm.to_mesh(mesh)
        bm.free()
        helper = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(helper)
        helper.select_set(True)
        helpers.append(helper)
    bpy.ops.export_scene.fbx(filepath=str(OUT / "Models" / (obj.name + ".fbx")),
                             object_types={'MESH'}, use_selection=True, apply_unit_scale=True,
                             apply_scale_options='FBX_SCALE_NONE', axis_forward='-Y', axis_up='Z',
                             mesh_smooth_type='FACE', bake_anim=False, path_mode='STRIP',
                             colors_type='LINEAR', use_tspace=True)
    for h in helpers:
        bpy.data.objects.remove(h, do_unlink=True)
    obj.select_set(False)


def _fix_pinches(mesh):
    # UVs can coincide at cloth tucks or along the rim where a profile folds
    # back. Open only these triangles within the same swatch, close to their
    # original texel. This also makes the tangent frame well defined.
    layer = mesh.uv_layers.active.data
    count = 0
    for tri in mesh.loop_triangles:
        i, j, k = tri.loops
        a, b, d = layer[i].uv, layer[j].uv, layer[k].uv
        if abs((b.x-a.x)*(d.y-a.y)-(d.x-a.x)*(b.y-a.y)) > 1e-11:
            continue
        longest = max(((a, b, d), (b, d, a), (d, a, b)), key=lambda p: (p[1]-p[0]).length)
        p, q, tip = longest
        vec = q-p
        if vec.length < .0002:
            q.x += .0005
            vec = q-p
        tip += Vector((-vec.y, vec.x)).normalized() * .0005
        count += 1
    return count


def end():
    assert parts and boxes, key
    target = TARGETS[key]
    name = "SM_Cottage_" + key
    bpy.ops.object.select_all(action='DESELECT')
    for p, _ in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0][0]
    # Apply modifiers in one operation before joining, so each component keeps
    # its own highlights. Move to a zero transform before doing the final fit.
    bpy.ops.object.convert(target='MESH')
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = name
    mesh = obj.data
    mesh.name = name
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    lo = Vector(min(v.co[i] for v in mesh.vertices) for i in range(3))
    hi = Vector(max(v.co[i] for v in mesh.vertices) for i in range(3))
    origin = (lo + hi) / 2
    origin.z = lo.z
    scale = Vector(cm*.01/(hi[i]-lo[i]) for i, cm in enumerate(target["size_cm"]))
    mesh.transform(Matrix.Diagonal((*scale, 1)) @ Matrix.Translation(-origin))
    hulls = [((p*.01-origin)*scale, size*.01*scale) for p, size in boxes]
    # Triangulate once so Blender, the FBX importer and UE agree on concave
    # lids, cutouts and upholstered surfaces. Preserve split corner normals.
    tri = obj.modifiers.new("Game topology", 'TRIANGULATE')
    tri.keep_custom_normals = True
    bpy.ops.object.modifier_apply(modifier=tri.name)
    mesh = obj.data
    mesh.update()
    assert len(mesh.materials) == 1 and mesh.color_attributes.get("Finish"), name
    assert len(mesh.uv_layers) == 1, name
    mesh.calc_loop_triangles()
    bad = [t.index for t in mesh.loop_triangles if t.area < 1.e-12]
    if bad:
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bm.faces.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[bm.faces[i] for i in bad], context='FACES')
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        mesh.calc_loop_triangles()
    pinches = _fix_pinches(mesh)
    records.append(dict(name=name, category=category, previous=target['name'],
                        size_cm=target["size_cm"], bounds_cm=target["bounds_cm"],
                        components=len(parts), tiles=sorted(set(mat for _, mat in parts)),
                        triangles=len(mesh.loop_triangles), collision_boxes=len(boxes),
                        collisions_cm=[dict(center=list(p*100), size=list(size*100)) for p, size in hulls]))
    print(name, len(mesh.loop_triangles), "triangles,", len(parts), "pieces, fit",
          [round(x, 3) for x in scale], "slivers", len(bad), "UV tucks", pinches, flush=True)
    if not preview:
        _export(obj, hulls)
    objects[key] = obj
    parts.clear()
    boxes.clear()
    return obj
