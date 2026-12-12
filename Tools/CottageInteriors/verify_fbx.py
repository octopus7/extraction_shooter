"""Audit original dimensions and every serialized FBX. Run in a fresh Blender."""
import hashlib
import json
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils import Vector
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft as c

entries = []
for group in ("Kitchen", "BathroomLaundry", "Furniture"):
    data = json.loads((c.OUT / "Manifests" / (group + ".json")).read_text())
    entries.extend(data["assets"])

assert len(entries) == len(c.TARGETS) == 28
assert {entry["previous"] for entry in entries} == {v["name"] for v in c.TARGETS.values()}
assert {p.stem for p in (c.OUT / "Models").glob("*.fbx")} == {e["name"] for e in entries}


def bounds(obj):
    corners = [obj.matrix_world @ Vector(p) for p in obj.bound_box]
    return [op(p[i] for p in corners)*100 for op in (min, max) for i in range(3)]


def inspect(entry):
    name = entry["name"]
    asset = c.OUT / "Models" / (name + ".fbx")
    target = c.TARGETS[name.removeprefix("SM_Cottage_")]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(asset), colors_type='LINEAR', use_anim=False)
    objects = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    models = [o for o in objects if not o.name.startswith("UCX_")]
    boxes = sorted((o for o in objects if o.name.startswith("UCX_")), key=lambda o: o.name)
    assert len(models) == 1 and models[0].name == name
    assert len(boxes) == entry["collision_boxes"]
    for i, (box, spec) in enumerate(zip(boxes, entry["collisions_cm"])):
        assert box.name == f'UCX_{name}_{i:02}'
        limits = [p+sign*s*.5 for sign in (-1, 1) for p, s in zip(spec["center"], spec["size"])]
        assert np.allclose(bounds(box), limits, atol=.001), box.name
    obj = models[0]
    mesh = obj.data
    assert len(mesh.materials) == 1 and mesh.materials[0].name == "M_Cottage_Surface"
    assert entry["bounds_cm"] == target["bounds_cm"]
    error = float(np.max(np.abs(np.subtract(bounds(obj), target["bounds_cm"]))))
    assert error < .001 and obj.location.length < 1e-6, (name, error, obj.location)
    assert not mesh.validate(verbose=True, clean_customdata=False), name
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bad_edges = sum(not edge.is_manifold or not edge.is_contiguous for edge in bm.edges)
    bm.free()
    assert not bad_edges, (name, bad_edges)
    mesh.calc_loop_triangles()
    assert len(mesh.loop_triangles) == len(mesh.polygons) == entry["triangles"]
    minimum = min(t.area for t in mesh.loop_triangles)
    assert minimum > 1e-12, (name, minimum)
    n = len(mesh.loops)
    mesh.calc_tangents()
    for axis in ('normal', 'tangent', 'bitangent'):
        values = np.empty(n*3, dtype=np.float32)
        mesh.loops.foreach_get(axis, values)
        lengths = np.linalg.norm(values.reshape(-1, 3), axis=1)
        assert np.all(np.abs(lengths-1) < .01), (name, axis, lengths.min())
    mesh.free_tangents()
    uv = np.empty(n*2, dtype=np.float32)
    mesh.uv_layers.active.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 3, 2).astype(float)
    tiled = uv*4
    cell = np.floor(tiled).astype(int)
    assert np.all(cell[:, 1:] == cell[:, :1])
    assert np.all((tiled-cell > .04) & (tiled-cell < .96)), name
    a, b = uv[:, 1]-uv[:, 0], uv[:, 2]-uv[:, 0]
    area = np.abs(a[:, 0]*b[:, 1] - b[:, 0]*a[:, 1])
    assert np.all(area > 1.e-13), (name, area.min())
    finish = np.empty(n*4, dtype=np.float32)
    mesh.color_attributes.active_color.data.foreach_get("color", finish)
    finish = finish.reshape(-1, 3, 4)
    mask = cell[:, 0, 0] + 4*(3-cell[:, 0, 1])
    tiles = set()
    for key, (x, y, metal, rough) in c.TILES.items():
        faces = mask == x + 4*y
        if faces.any():
            tiles.add(key)
            assert np.allclose(finish[faces], [metal, rough, 0, 1], atol=.005), (name, key)
    assert tiles == set(entry["tiles"]), (name, tiles)
    print("FBX_OK", name, entry["triangles"], "tris", flush=True)
    return dict(name=name, sha256=hashlib.sha256(asset.read_bytes()).hexdigest(),
                max_bounds_error_cm=error, min_area_m2=minimum, min_uv_area=float(area.min()/2),
                triangles=len(mesh.loop_triangles), collision_boxes=len(boxes),
                closed_and_oriented=True, vertex_finish_matches_atlas=True)


checks = [inspect(entry) for entry in entries]
metadata = dict(assets=entries, material="M_Cottage_Surface", texture="T_Cottage_Atlas",
                tiles=c.TILES, axes="X width, front -Y in Blender, Z up, bottom centre pivot",
                triangles=sum(r["triangles"] for r in checks),
                collisions=sum(r["collision_boxes"] for r in checks))
report = dict(passed=True, blender=bpy.app.version_string, assets=checks)
(c.OUT / "model_manifest.json").write_text(json.dumps(metadata, indent=2))
(c.OUT / "fbx_validation.json").write_text(json.dumps(report, indent=2))
print("COTTAGE_FBX_PASS", len(checks), metadata["triangles"], metadata["collisions"])
