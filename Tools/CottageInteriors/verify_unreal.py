"""Inspect the serialized showcases and mesh packages using UE 5.8 Python."""
import hashlib
import json
from pathlib import Path

import unreal

ROOT = Path(__file__).resolve().parents[2]
CONTENT = ROOT / "TunaSweeper/Content"
ART = ROOT / "TunaSweeper/SourceArt/Environment/CottageInteriors"
ORIGINAL = "/Game/Environment/Bunker/InteriorAdditions"
OLD_LEVEL = ORIGINAL + "/Maps/L_InteriorAdditions_Showcase"
DEST = "/Game/Environment/Bunker/CottageInteriors"
LEVEL = DEST + "/Maps/L_CottageInteriors_Showcase"
TEXTURE = DEST + "/Textures/T_Cottage_Atlas"
MATERIAL = DEST + "/Materials/M_Cottage_Surface"


def in_scope(path):
    # The bed and teddy are authored independently under Agit/Bedroom.
    return not path.startswith("Environment/Bunker/Agit/Bedroom/")


def fingerprints():
    paths = [CONTENT / "Maps/BunkerMap.umap"]
    for folder in ("Agit", "InteriorAdditions"):
        paths.extend(p for p in (CONTENT / "Environment/Bunker" / folder).rglob("*")
                     if p.suffix in (".umap", ".uasset"))
    return {p.relative_to(CONTENT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(paths) if in_scope(p.relative_to(CONTENT).as_posix())}


def xyz(v):
    return [v.x, v.y, v.z]


def describe(a):
    r = a.get_actor_rotation()
    return {"location": xyz(a.get_actor_location()), "rotation": [r.roll, r.pitch, r.yaw],
            "scale": xyz(a.get_actor_scale3d())}


def read_scene(level):
    world = unreal.EditorLoadingAndSavingUtils.load_map(level)
    assert world and world.get_path_name().split('.')[0] == level
    records = {}
    for kind in (unreal.StaticMeshActor, unreal.TextRenderActor, unreal.DirectionalLight, unreal.CameraActor):
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, kind):
            name = actor.get_actor_label()
            assert name not in records, name
            item = describe(actor)
            item["type"] = actor.get_class().get_name()
            if kind == unreal.StaticMeshActor:
                mesh = actor.static_mesh_component.get_editor_property("static_mesh")
                item["mesh"] = mesh.get_path_name().split('.')[0] if mesh else None
            elif kind == unreal.DirectionalLight:
                light = actor.get_component_by_class(unreal.DirectionalLightComponent)
                item["angle"] = light.get_editor_property("light_source_angle")
                item["intensity"] = light.get_editor_property("intensity")
                color = light.get_editor_property("light_color")
                item["color"] = [color.r, color.g, color.b, color.a]
            elif kind == unreal.TextRenderActor:
                text = actor.get_component_by_class(unreal.TextRenderComponent)
                item['text'] = str(text.get_editor_property("text"))
                item['world_size'] = text.get_editor_property("world_size")
            records[name] = item
    return records


def check_layout():
    src, dst = read_scene(OLD_LEVEL), read_scene(LEVEL)
    pair = {k: k.replace("SM_InteriorAdditions_", "SM_Cottage_") for k in src
            if k not in ("SM_InteriorAdditions_Bed", "Label_SM_InteriorAdditions_Bed")}
    assert set(dst) == set(pair.values()), set(dst) ^ set(pair.values())
    placements = {}
    for name, updated in pair.items():
        old, new = src[name], dst[updated]
        assert old["type"] == new["type"]
        for attr in ("location", "rotation", "scale"):
            if name == "Showcase_OverviewCamera" and attr == "rotation":
                assert new["rotation"][1] < 0
                continue
            assert max(abs(x-y) for x, y in zip(old[attr], new[attr])) < .0001, (name, attr, old, new)
        if name.startswith("SM_"):
            assert old['mesh'] == ORIGINAL + '/Meshes/' + name
            assert new['mesh'] == DEST + '/Meshes/' + updated
            placements[updated] = {prop: new[prop] for prop in ("location", "rotation", "scale")}
        elif name.startswith("Label_"):
            assert old["text"] == new["text"] and old["world_size"] == new["world_size"]
    assert len(placements) == 28 and len([k for k in dst if k.startswith("Label_")]) == 28
    light, = [v for v in dst.values() if v['type'] == "DirectionalLight"]
    assert light == dst["Showcase_Key"] and light['angle'] == 45.
    assert all(light[k] == src["Showcase_Key"][k] for k in ("intensity", "color")), light
    return dict(original=OLD_LEVEL, saved=LEVEL, unchanged_model_transforms=placements,
                unchanged_labels=28, directional_lights=1, key=light, camera=dst["Showcase_OverviewCamera"])


def check_material():
    mat = unreal.load_asset(MATERIAL)
    atlas = unreal.load_asset(TEXTURE)
    assert isinstance(mat, unreal.Material) and isinstance(atlas, unreal.Texture2D)
    assert atlas.get_editor_property("srgb") and not atlas.get_editor_property("never_stream")
    assert atlas.get_editor_property("lod_group") == unreal.TextureGroup.TEXTUREGROUP_WORLD
    assert not mat.get_editor_property("two_sided") and mat.get_editor_property("blend_mode") == unreal.BlendMode.BLEND_OPAQUE
    node = unreal.MaterialEditingLibrary.get_material_property_input_node
    prop = unreal.MaterialProperty
    sample = node(mat, prop.MP_BASE_COLOR)
    assert isinstance(sample, unreal.MaterialExpressionTextureSample) and sample.get_editor_property("texture") == atlas
    vertex = node(mat, prop.MP_METALLIC)
    assert isinstance(vertex, unreal.MaterialExpressionVertexColor) and node(mat, prop.MP_ROUGHNESS) == vertex
    return mat


def check_render(mesh):
    reader = unreal.GeometryScriptMeshReadLOD()
    reader.set_editor_property("lod_type", unreal.GeometryScriptLODType.RENDER_DATA)
    info = unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
        mesh, unreal.DynamicMesh(), unreal.GeometryScriptCopyMeshFromAssetOptions(), reader, None)
    dyn = next(x for x in info if isinstance(x, unreal.DynamicMesh))
    q = unreal.GeometryScript_MeshQueries
    assert q.get_has_vertex_colors(dyn) and q.get_has_triangle_normals(dyn), mesh.get_name()
    assert q.get_num_uv_sets(dyn) >= 2
    assert dyn.get_triangle_count() == mesh.get_num_triangles(0)
    for i in range(dyn.get_triangle_count()):
        _, ok, normals, tangents, bitangents = q.get_triangle_normal_tangents(dyn, i)
        assert ok, (mesh.get_name(), i)
        for tri in (normals, tangents, bitangents):
            for v in (tri.vector0, tri.vector1, tri.vector2):
                assert .99 < v.length() < 1.01, (mesh.get_name(), i, tri)
    return dyn.get_triangle_count()


def bounds(mesh):
    b = mesh.get_bounds()
    return xyz(b.origin - b.box_extent) + xyz(b.origin + b.box_extent)


def inspect(entry, mat, editor):
    name = entry["name"]
    mesh = unreal.load_asset(DEST + '/Meshes/' + name)
    original = unreal.load_asset(ORIGINAL + '/Meshes/' + entry['previous'])
    assert isinstance(mesh, unreal.StaticMesh) and isinstance(original, unreal.StaticMesh)
    err = max(abs(a-b) for a, b in zip(bounds(mesh), bounds(original)))
    assert err < .01 and max(abs(a-b) for a, b in zip(bounds(mesh), entry["bounds_cm"])) < .01, (name, err)
    assert mesh.get_num_triangles(0) == entry["triangles"], (name, mesh.get_num_triangles(0), entry["triangles"])
    assert mesh.get_num_triangles(0) != original.get_num_triangles(0), name
    count = editor.get_simple_collision_count(mesh) + editor.get_convex_collision_count(mesh)
    assert count == entry['collision_boxes'], (name, count, entry['collision_boxes'])
    assert len(mesh.get_editor_property('static_materials')) == 1 and mesh.get_material(0) == mat, name
    settings = editor.get_lod_build_settings(mesh, 0)
    for k in ("generate_lightmap_u_vs", "use_full_precision_u_vs", "use_high_precision_tangent_basis"):
        assert settings.get_editor_property(k), (name, k)
    assert not settings.get_editor_property('recompute_normals') and not settings.get_editor_property('recompute_tangents')
    assert mesh.get_editor_property("light_map_coordinate_index") == 1
    data = mesh.get_editor_property("asset_import_data")
    assert data.get_editor_property('vertex_color_import_option') == unreal.VertexColorImportOption.REPLACE
    assert data.get_editor_property('normal_import_method') == unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
    checked = check_render(mesh)
    unreal.log("COTTAGE_CHECKED " + name)
    return dict(name=name, bounds_cm=bounds(mesh), previous_bounds_error_cm=err,
                triangles=checked, material_slots=1, simple_collisions=count, lightmap_channel=1,
                tangent_frames_verified=True)


def main():
    version = unreal.SystemLibrary.get_engine_version()
    assert version.startswith("5.8.")
    manifest = json.loads((ART / "model_manifest.json").read_text())
    assert len(manifest["assets"]) == 28
    before = fingerprints()
    scene = check_layout()
    assert set(scene['unchanged_model_transforms']) == {e["name"] for e in manifest["assets"]}
    mat = check_material()
    editor = (unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
              or unreal.get_default_object(unreal.StaticMeshEditorSubsystem))
    assets = [inspect(e, mat, editor) for e in manifest["assets"]]
    assert fingerprints() == before, "Original assets changed during check"
    report = dict(engine=version, passed=True, mode="fresh process reload",
                  showcase=scene, texture=TEXTURE, material=MATERIAL, assets=assets,
                  triangles=sum(a["triangles"] for a in assets),
                  collisions=sum(a["simple_collisions"] for a in assets),
                  max_size_or_pivot_error_cm=max(a["previous_bounds_error_cm"] for a in assets))
    (ART / "unreal_reload_validation.json").write_text(json.dumps(report, indent=2))
    unreal.log("COTTAGE_RELOAD_PASS " + str(len(assets)))


if __name__ == "__main__":
    main()
