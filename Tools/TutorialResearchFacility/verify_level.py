"""Read-only UE 5.8 verification of the saved game assets and assembled tutorial map."""
from collections import Counter
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import sys
import traceback

import unreal as u

sys.path.insert(0, str(Path(__file__).resolve().parent))
from assemble_layout import CABLE_MODULES, FAMILIES, FLOOR_MODULES, NONBLOCKING, SOURCE, compile_layout, local_xy
from assemble_unreal import PANEL_SPARKS, SPARK_SOCKET

DEST = "/Game/Environment/TutorialResearchFacility"
MAP = "/Game/Maps/TutorialResearchFacilityMap"
REPORT = SOURCE / "validation.json"


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def xyz(v):
    return [v.x, v.y, v.z]


def close(actual, expected, tolerance, label):
    if len(actual) != len(expected) or max(abs(a - b) for a, b in zip(actual, expected)) > tolerance:
        raise AssertionError(f"{label}: {actual} vs {expected}")


def copy_lod(mesh, lod_type):
    lod = u.GeometryScriptMeshReadLOD(lod_type=lod_type, lod_index=0)
    result = u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
        mesh, u.DynamicMesh(), u.GeometryScriptCopyMeshFromAssetOptions(), lod, None)
    return next(o for o in result if isinstance(o, u.DynamicMesh)) if isinstance(result, tuple) else result


def verify_assets():
    editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
    mel = u.MaterialEditingLibrary
    seen_materials, seen_textures, seen_files = set(), set(), set()
    results = {}
    for group in FAMILIES:
        group_path = SOURCE / group
        for spec in read(group_path / "manifest.json")["assets"]:
            key = spec["key"]
            mesh = u.load_asset(f"{DEST}/Meshes/SM_TRF_{key}")
            assert isinstance(mesh, u.StaticMesh), key
            if "spark_socket_m" in spec:
                socket = mesh.find_socket(spec["spark_socket_name"])
                assert socket, key
                close(xyz(socket.get_editor_property("relative_location")), [v * 100 for v in spec["spark_socket_m"]], .05, key)
            slots = list(mesh.get_editor_property("static_materials"))
            assert len(slots) == 1, key
            material = slots[0].get_editor_property("material_interface")
            expected = f"{DEST}/Materials/M_TRF_{key}"
            assert material.get_path_name().split(".")[0] == expected and expected not in seen_materials, key
            seen_materials.add(expected)
            # NullRHI has no compiled shader resource. Check the serialized
            # expression graph, including masked and emissive branches.
            nodes = set()
            pending = [mel.get_material_property_input_node(material, getattr(u.MaterialProperty, "MP_" + name))
                       for name in ("BASE_COLOR", "METALLIC", "NORMAL", "ROUGHNESS", "OPACITY", "OPACITY_MASK", "EMISSIVE_COLOR")]
            while pending:
                node = pending.pop()
                if node and node not in nodes:
                    nodes.add(node)
                    pending.extend(mel.get_inputs_for_material_expression(material, node))
            textures = {n.get_editor_property("texture") for n in nodes if isinstance(n, u.MaterialExpressionTextureSample)}
            declared = {name: group_path / spec[role] for name, role in
                        (("BASE_COLOR", "texture"), ("NORMAL", "normal_texture"), ("ROUGHNESS", "roughness_texture"))
                        if role in spec}
            assert len(textures) == len(declared), (key, textures)
            for name, path in declared.items():
                node = mel.get_material_property_input_node(material, getattr(u.MaterialProperty, "MP_" + name))
                image = node.get_editor_property("texture")
                tpath = image.get_path_name().split(".")[0]
                assert image in textures and tpath == f"{DEST}/Textures/{path.stem}" and tpath not in seen_textures, key
                assert bool(image.get_editor_property("srgb")) == (name == "BASE_COLOR"), (key, name)
                if name == "NORMAL":
                    assert image.get_editor_property("compression_settings") == u.TextureCompressionSettings.TC_NORMALMAP
                    assert image.get_editor_property("flip_green_channel"), key
                seen_textures.add(tpath)
                pixels = path.read_bytes()
                digest = hashlib.sha256(pixels).hexdigest()
                assert digest not in seen_files, key
                seen_files.add(digest)
                wh = list(struct.unpack(">II", pixels[16:24]))
                built = image.blueprint_get_built_texture_size().export_text()
                close([float(re.search(axis + r"=([-+0-9.eE]+)", built).group(1)) for axis in ("X", "Y")], wh, 0, key)
                if name == "BASE_COLOR":
                    source_wh = wh
            assert material.get_editor_property("two_sided") == bool(spec.get("two_sided", False)), key
            if spec.get("emissive_strength", 0):
                assert mel.get_material_property_input_node(material, u.MaterialProperty.MP_EMISSIVE_COLOR)
            if key in ("GlassWall2", "Glovebox", "FloodWater2"):
                assert material.get_editor_property("blend_mode") == u.BlendMode.BLEND_TRANSLUCENT, key
                assert mel.get_material_property_input_node(material, u.MaterialProperty.MP_OPACITY), key
            tris = copy_lod(mesh, u.GeometryScriptLODType.SOURCE_MODEL).get_triangle_count()
            assert tris == spec["triangles"], (key, tris, spec["triangles"])
            source_uvs = editor.get_num_uv_channels(mesh, 0)
            render_lod = copy_lod(mesh, u.GeometryScriptLODType.RENDER_DATA)
            uvs = u.GeometryScript_MeshQueries.get_num_uv_sets(render_lod)
            collisions = editor.get_simple_collision_count(mesh) + editor.get_convex_collision_count(mesh)
            assert source_uvs >= 1 and uvs >= 2, (key, source_uvs, uvs)
            assert collisions == spec["collision_count"], (key, collisions, spec["collision_count"])
            if key in CABLE_MODULES:
                assert collisions == 0, (key, "Unexpected cable collision geometry", collisions)
            b = mesh.get_bounds()
            lohi = [100 * x for x in spec["bounds_m"]]
            close(xyz(b.origin - b.box_extent) + xyz(b.origin + b.box_extent), lohi, .16, key)
            results[key] = dict(group=group, triangles=tris, source_uv_channels=source_uvs,
                                render_uv_channels=uvs, simple_collision=collisions,
                                texture_wh=source_wh, texture_maps=list(declared))
    return results


def verify_level():
    world = u.EditorLoadingAndSavingUtils.load_map(MAP)
    assert isinstance(world, u.World), MAP
    layout = compile_layout(read(SOURCE / "tutorial.json"))
    labels = {a.get_actor_label(): a for a in u.GameplayStatics.get_all_actors_of_class(world, u.StaticMeshActor)}
    if layout["training"]:
        verify_training(world, layout)
        labels.pop("VRTraining_DoorFrame")
        labels.pop("VRTraining_RemoteDoorFrame")
    if layout["flood_bay"]:
        barrier = labels.pop("Overlook_PawnBarrier").static_mesh_component
        assert barrier.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN) == u.CollisionResponseType.ECR_BLOCK
        assert barrier.get_collision_response_to_channel(u.CollisionChannel.ECC_VISIBILITY) == u.CollisionResponseType.ECR_IGNORE
    jibs = {a.get_actor_label(): a for a in u.GameplayStatics.get_all_actors_of_class(world, u.WallJibSeat)}
    assert set(jibs) == {r["jib_actor"] for r in layout["meshes"] if "jib_actor" in r}
    assert set(labels) == {r["label"] for r in layout["meshes"] if "jib_actor" not in r}
    assert CABLE_MODULES <= NONBLOCKING, CABLE_MODULES - NONBLOCKING
    counts = Counter()
    for p in layout["meshes"]:
        if "jib_actor" in p:
            components = jibs[p["jib_actor"]].get_components_by_class(u.StaticMeshComponent)
            component, = [c for c in components if c.static_mesh and c.static_mesh.get_name() == "SM_TRF_" + p["key"]]
        else:
            component = labels[p["label"]].static_mesh_component
        if p["key"] in NONBLOCKING:
            assert component.get_collision_enabled() == u.CollisionEnabled.NO_COLLISION, p["label"]
        if "lamp_rgb" in p:
            data = component.get_editor_property("custom_primitive_data").get_editor_property("data")
            close(list(data)[:3], [v-1 for v in p["lamp_rgb"]], .001, p["label"])
        assert component.static_mesh.get_name() == "SM_TRF_" + p["key"], p["label"]
        close(xyz(component.get_world_location()), [100 * n for n in p["location_m"]], .06, p["label"])
        close(xyz(component.get_world_scale()), p.get("scale", [1, 1, 1]), 1e-5, p["label"])
        angle = component.get_world_rotation()
        assert abs((angle.yaw - p["yaw"] + 180) % 360 - 180) < .02, p["label"]
        assert abs(angle.pitch - p.get("pitch", 0)) < .02, p["label"]
        counts[p["key"]] += 1
    panels = {r["label"] for r in layout["meshes"] if r["key"] == "OpenPowerPanel"}
    system = u.load_asset(PANEL_SPARKS)
    assert isinstance(system, u.ParticleSystem)
    sparks = {a.get_actor_label(): a for a in u.GameplayStatics.get_all_actors_of_class(world, u.Emitter)
              if a.particle_system_component.template == system}
    assert set(sparks) == {name + "_Sparks" for name in panels}
    for name in panels:
        panel, emitter = labels[name], sparks[name + "_Sparks"]
        assert emitter.get_attach_parent_actor() == panel and str(emitter.get_attach_parent_socket_name()) == SPARK_SOCKET
        assert emitter.particle_system_component.get_editor_property("auto_activate")
        terminal = panel.static_mesh_component.get_socket_location(SPARK_SOCKET)
        close(xyz(emitter.get_actor_location()), xyz(terminal), .05, name)
    assert counts["SteelStairs"] == counts["StairDoorFrame"] == counts["StairDoorLeaf"] == 2
    assert counts["DoorBay4"] == counts["SecurityDoor"] == len(layout["rooms"])
    starts = u.GameplayStatics.get_all_actors_of_class(world, u.PlayerStart)
    assert len(starts) == 1
    close(xyz(starts[0].get_actor_location()), [100 * c for c in layout["spawn_m"]], .05, "PlayerStart")
    lamps = {actor.get_actor_label(): actor for actor in u.GameplayStatics.get_all_actors_of_class(world, u.Light)}
    volumes = u.GameplayStatics.get_all_actors_of_class(world, u.PostProcessVolume)
    exposure = next(v for v in volumes if v.get_actor_label() == "Facility_Exposure")
    passes = exposure.get_editor_property("settings").get_editor_property("weighted_blendables").get_editor_property("array")
    assert any(p.get_editor_property("object").get_name() == "M_TRF_ExteriorVoid" and
               p.get_editor_property("weight") == 1 for p in passes)
    for i, p in enumerate(layout["lights"]):
        lamp = lamps[f"Practical_{i:02}_{p['group']}"]
        if "target" in p:
            assert isinstance(lamp, u.SpotLight), p
            target = u.Vector(*(v*100 for v in p["target"]))
            aim = (target - lamp.get_actor_location()).normal()
            assert aim.dot(lamp.get_actor_forward_vector()) > .999, p
            if p.get("pool") == "daylight":
                comp = lamp.light_component
                close([comp.get_editor_property(key) for key in
                       ("inner_cone_angle", "outer_cone_angle", "source_radius", "temperature")],
                      [p["inner_deg"], p["outer_deg"], p["source_radius_m"]*100, p["kelvin"]], .01, "Daylight")
                assert comp.get_editor_property("cast_shadows") and comp.get_editor_property("use_temperature")
        if "rgb" in p:
            tint = lamp.light_component.get_light_color()
            close([tint.r, tint.g, tint.b], p["rgb"], .012, p["group"])
    extraction = layout["extraction"]
    if extraction:
        actor_class = u.EditorAssetLibrary.load_blueprint_class(extraction["blueprint"])
        points = u.GameplayStatics.get_all_actors_of_class(world, actor_class)
        assert len(points) == 1 and points[0].get_actor_label() == "Tutorial_ExtractionPoint", points
        point = points[0]
        close(xyz(point.get_actor_location()), [100*v for v in extraction["center_m"]], .1, "Extraction center")
        assert str(point.get_editor_property("target_level_name")) == extraction["target_level"]
        assert point.get_editor_property("extraction_hold_seconds") > 0 and point.get_editor_property("extraction_radius") > 0
        for channel in ("smoke_signal_base_color", "smoke_signal_top_color"):
            color = point.get_editor_property(channel)
            assert color.g > color.r * 2 and color.g > color.b * 2
        assert point.get_editor_property("enable_smoke_signal_effect") and not point.get_editor_property("extraction_particle_system")
        assert point.get_editor_property("smoke_signal_sprite_material").get_name() == "M_TRF_ExtractionSmoke"
    return layout, counts


def tagged(world, name):
    actors = u.GameplayStatics.get_all_actors_with_tag(world, "VRTraining." + name)
    assert len(actors) == 1, (name, actors)
    return actors[0]


def verify_training(world, layout):
    t = layout["training"]
    for name, key, cls in (("WeaponCrate", "weapon_crate", u.TunaSweeperLootContainerActor),
                            ("FoodCrate", "food_crate", u.TunaSweeperLootContainerActor),
                            ("FirstEnemy", "first_enemy", u.TargetPoint), ("SecondEnemy", "second_enemy", u.TargetPoint),
                            ("RemoteDoor", "powered_gate", u.TunaSweeperSlidingDoorActor),
                            ("RemotePanel", "remote_panel", u.VRTutorialDoorPanel)):
        actor = tagged(world, name)
        assert isinstance(actor, cls)
        close(xyz(actor.get_actor_location()), [100*v for v in t[key]["xyz"]], .1, name)
    for name, contents, finish in (("WeaponCrate", 8054, "Metal"), ("FoodCrate", 8055, "Wood")):
        actor = tagged(world, name)
        assert actor.get_contents_id() == contents
        assert actor.get_body_mesh_component().static_mesh.get_name() == f"SM_LC_{finish}_Body"
        assert actor.get_lid_mesh_component().static_mesh.get_name() == f"SM_LC_{finish}_Lid"
    assert tagged(world, "Door").get_component_by_class(u.StaticMeshComponent).static_mesh.get_name() == "SM_TRF_SecurityDoor"
    assert not tagged(world, "RemoteDoor").get_editor_property("auto_open_on_player_proximity")
    assert tagged(world, "RemotePanel").get_component_by_class(u.StaticMeshComponent).static_mesh.get_name() == "SM_TRF_PowerPanel"
    for role in ("DoorFrame", "RemoteDoorFrame"):
        assert tagged(world, role).static_mesh_component.static_mesh.get_name() == "SM_TRF_DoorBay4"
    assert isinstance(tagged(world, "Director"), u.VRTutorialDirector)
    assert tagged(world, "Hatch").get_editor_property("extraction_hold_seconds") == 4.0
    assert u.GameplayStatics.get_all_actors_of_class(world, u.NavMeshBoundsVolume)
    assert any(nav.get_editor_property("runtime_generation") == u.RuntimeGenerationType.DYNAMIC
               for nav in u.GameplayStatics.get_all_actors_of_class(world, u.RecastNavMesh))


def check_training_gates(world, layout, pawn):
    """Test the full closed width, then leave both gates open for the traversal check."""
    cap = pawn.capsule_component
    radius, half = cap.get_scaled_capsule_radius(), cap.get_scaled_capsule_half_height()
    results = {}
    for name, key in (("Door", "manual_gate"), ("RemoteDoor", "powered_gate")):
        gate = tagged(world, name)
        pose = layout["training"][key]
        center, yaw = pose["xyz"], pose["yaw"]
        def passage(along):
            trace = [u.Vector(*(100*n for n in local_xy(center[:2], yaw, along, across)), 100*center[2]+half+3)
                     for across in (-.76, .76)]
            hit = u.SystemLibrary.capsule_trace_single_by_profile(
                world, *trace, radius, half-1, "Pawn", False, [pawn], u.DrawDebugTrace.NONE, True)
            return next((a for a in hit.to_tuple() if isinstance(a, u.Actor)), None) if hit else None
        gate.set_door_open(False, True)
        blocked = [passage(offset) for offset in (-1.55, -.65, 0, .65, 1.55)]
        assert all(blocked) and blocked[2] == gate, (name, "closed", blocked)
        gate.set_door_open(True, True)
        open_hits = [passage(offset) for offset in (-.4, 0, .4)]
        assert not any(open_hits), (name, "open", open_hits)
        results[name] = {"blocked_sweeps": len(blocked), "clear_sweeps": len(open_hits)}
    return results


def route_points(layout):
    def flight(stair, reverse):
        x, y = stair["low"]
        dx, dy = stair["outward"]
        distances = (8, 6, 4, 0) if reverse else (0, 4, 6, 8)
        return [(x + dx*t, y + dy*t, 2.4 * max(0, min(t / 4, 1))) for t in distances]
    points = flight(layout["stairs"][0], True) + [(*p, 0) for p in layout["spine"][1:-1]] + flight(layout["stairs"][-1], False)
    if layout["extraction"]:
        points.extend((layout["extraction"]["entrance_m"], layout["extraction"]["center_m"]))
    return points


def cable_surface_samples(mesh):
    """Keep an actual upper-surface vertex per 12 cm square in mesh-local space."""
    desc = mesh.get_static_mesh_description(0)
    assert desc, mesh.get_name()
    cells = {}
    for index in range(desc.get_vertex_count()):
        vertex = u.VertexID(index)
        if desc.is_vertex_valid(vertex):
            p = desc.get_vertex_position(vertex)
            cell = (math.floor(p.x / 12), math.floor(p.y / 12))
            if cell not in cells or cells[cell].z < p.z:
                cells[cell] = p
    assert cells, mesh.get_name()
    center = mesh.get_bounds().origin
    return sorted(cells.values(), key=lambda p: math.hypot(p.x - center.x, p.y - center.y))


def cable_capsule_passage(world, pawn, samples, floor_z):
    """Find a supported, two-sided passage through a real vertex of this placement (cm)."""
    capsule = pawn.capsule_component
    radius = capsule.get_scaled_capsule_radius()
    half = capsule.get_scaled_capsule_half_height()
    opts = ("Pawn", False, [pawn], u.DrawDebugTrace.NONE, True)
    floors = {"SM_TRF_" + key for key in FLOOR_MODULES}

    def supported(x, y):
        contact = u.SystemLibrary.sphere_trace_single_by_profile(
            world, u.Vector(x, y, floor_z + 20), u.Vector(x, y, floor_z - 8), 2., *opts)
        hit = contact.to_tuple() if contact else ()
        return hit and hit[0] and abs(hit[5].z - floor_z) < 1.5 and any(
            isinstance(a, u.StaticMeshActor) and a.static_mesh_component.static_mesh and
            a.static_mesh_component.static_mesh.get_name() in floors for a in hit)

    span = radius + 15
    diagonal = span / math.sqrt(2)
    for x, y, z in samples:
        if not supported(x, y):
            continue
        for dx, dy in ((span, 0), (0, span), (diagonal, diagonal), (diagonal, -diagonal)):
            before, after = (x-dx, y-dy), (x+dx, y+dy)
            if not (supported(*before) and supported(*after)):
                continue
            # CharacterMovement keeps a grounded capsule roughly 2 cm above its floor.
            center_z = floor_z + half + 2
            block = u.SystemLibrary.capsule_trace_single_by_profile(
                world, u.Vector(*before, center_z), u.Vector(*after, center_z), radius, half, *opts)
            if not (block and block.to_tuple()[0]):
                return dict(surface_cm=[round(v, 2) for v in (x, y, z)],
                            from_xy_cm=[round(v, 2) for v in before], to_xy_cm=[round(v, 2) for v in after])
    return None


def control_sightlines(world, layout, pawn):
    screens = next((p for p in layout["meshes"] if p["key"] == "MonitorWall"), None)
    if not screens:
        return {}
    display = next(a for a in read(SOURCE / "ControlDisplays/manifest.json")["assets"] if a["key"] == "MonitorWall")
    rig = read(SOURCE / "CommandJib/manifest.json")["rig"]

    def world_point(placement, offset):
        x, y, z = placement["location_m"]
        px, py = local_xy((x, y), placement["yaw"], *offset[:2])
        return u.Vector(px * 100, py * 100, (z + offset[2]) * 100)

    targets = [world_point(screens, point) for point in display["screen_centers_m"]]
    assert len(targets) == display["grid_rows"] * display["grid_columns"] == 12
    views = {}
    for p in layout["meshes"]:
        if p["group"] != screens["group"] or p["key"] not in ("WorkChair", "CommanderJibSeat"):
            continue
        offset = (0, 0, 1.18)
        if p["key"] == "CommanderJibSeat":
            # The arm's symmetric end angles place the raised seat directly over the pickup seat.
            dx, dy, dz = map(sum, zip(rig["seat_surface_m"], rig["eye_from_surface_m"]))
            offset = (dx, dy, dz + 2 * rig["half_travel_m"])
        eye = world_point(p, offset)
        for i, target in enumerate(targets):
            end = target + (target - eye).normal() * 8
            hit = u.SystemLibrary.line_trace_single(world, eye, end, u.TraceTypeQuery.TRACE_TYPE_QUERY1,
                                                     True, [pawn], u.DrawDebugTrace.NONE, True)
            actors = [] if not hit else [v.get_actor_label() for v in hit.to_tuple() if isinstance(v, u.Actor)]
            assert screens["label"] in actors, ("Blocked monitor", p["label"], i + 1, actors)
        views[p["label"]] = len(targets)
    assert len(views) == 7
    return views


def collision_route(world, layout, pawn):
    """Check support, height and clearance at player-size intervals in a live physics world."""
    capsule = pawn.capsule_component
    radius = capsule.get_scaled_capsule_radius()
    half = capsule.get_scaled_capsule_half_height()
    opts = ("Pawn", False, [pawn], u.DrawDebugTrace.NONE, True)

    def check(points):
        samples = 0
        maximum = 0
        for a, b in zip(points, points[1:]):
            span = math.dist(a[:2], b[:2])
            n = max(1, math.ceil(span / .32))
            for i in range(n+1):
                x, y, z = [100*(a[k] + (b[k] - a[k])*i/n) for k in range(3)]
                # A point ray can pass exactly between four abutting Chaos
                # hulls. Use a small contact patch, then sweep the actual pawn.
                hit = u.SystemLibrary.sphere_trace_single_by_profile(
                    world, u.Vector(x,y,z+45), u.Vector(x,y,z-46), 2.0, *opts)
                assert hit and hit.to_tuple()[0], ("Missing floor", x, y, z)
                impact = hit.to_tuple()[5]
                err = abs(impact.z - z)
                assert err < 19, ("Unexpected floor or step height", x, y, z, impact.z)
                maximum = max(maximum, err)
                center = u.Vector(x,y,impact.z + half + 11)
                block = u.SystemLibrary.capsule_trace_single_by_profile(
                    world, center, center+u.Vector(0,0,.1), radius, half, *opts)
                assert not (block and block.to_tuple()[0]), ("Obstructed route", x, y, z, block.to_tuple())
                samples += 1
        return samples, round(maximum, 2)

    gates = check_training_gates(world, layout, pawn) if layout["training"] else {}
    samples, z_error = check(route_points(layout))
    doors = {}
    for door in layout["doorways"]:
        x, y = door["centre"]
        dx, dy = door["into"]
        doors[door["room"]] = check([(x-1.3*dx, y-1.3*dy, 0), (x+1.9*dx, y+1.9*dy, 0)])[0]
    result = dict(route_support_and_capsule_samples=samples, max_floor_profile_error_cm=z_error,
                  rooms_checked=doors, capsule_radius_cm=radius, capsule_half_height_cm=half)
    if gates:
        result["training_gates"] = gates
        # Go around the open leaf inside Systems before turning back to its wall-mounted control.
        result["training_panel_route_samples"] = check([(2, 0, 0), (2, 4.65, 0), (.10, 4.65, 0), (-.65, 3.72, 0)])[0]
        result["training_food_route_samples"] = check([(3.1, -14, 0), (4.05, -14.22, 0)])[0]
    if layout["extraction"]:
        x, y, z = layout["extraction"]["center_m"]
        # Sample a 6 x 8 m usable area around the smoke column, including the full extraction ring.
        result["extraction_hall_floor_samples"] = sum(check([(x-3, y+dy, z), (x+3, y+dy, z)])[0]
                                                       for dy in range(-4, 5))
    result["control_visible_screens_per_seat"] = control_sightlines(world, layout, pawn)
    floor_contacts = 0
    for p in layout["meshes"]:
        if p["key"] not in ("FloorHatch", "LinearDrain2"):
            continue
        x, y, _ = p["location_m"]
        contact = u.SystemLibrary.sphere_trace_single_by_profile(
            world, u.Vector(100*x, 100*y, 12), u.Vector(100*x, 100*y, -8), 1.8, *opts)
        assert contact and contact.to_tuple()[0] and abs(contact.to_tuple()[5].z) < .5, p["label"]
        assert any(isinstance(actor, u.StaticMeshActor) and actor.static_mesh_component.static_mesh.get_name()
                   == "SM_TRF_CorridorSlab2" for actor in contact.to_tuple()), p["label"]
        floor_contacts += 1
    result["flush_floor_hardware_contacts"] = floor_contacts
    bay = layout.get("flood_bay")
    if bay:
        tests = 0
        for along in (-2.95,-2,-1,0,1,2,2.95):
            x,y = [100*(c+along*t) for c,t in zip(bay["center"],bay["tangent"])]
            nx,ny = bay["normal"]
            for height in (half+3, 145, 240, 330):
                hit = u.SystemLibrary.capsule_trace_single_by_profile(
                    world,u.Vector(x-60*nx,y-60*ny,height),u.Vector(x+60*nx,y+60*ny,height),radius,half,*opts)
                assert hit and hit.to_tuple()[0], ("Open overlook edge",x,y,height)
                tests += 1
        result["blocked_overlook_sweeps"] = tests
    gas_hits = 0
    for row in layout["meshes"]:
        if row["key"] != "GasPipeBarrier":
            continue
        x,y,_ = row["location_m"]
        yaw=math.radians(row["yaw"])
        front=(math.sin(yaw),-math.cos(yaw))
        for z in (46,82):
            start=u.Vector(100*x+100*front[0],100*y+100*front[1],z)
            hit = u.SystemLibrary.capsule_trace_single_by_profile(world,start,u.Vector(100*x,100*y,z),20,35,*opts)
            assert hit and hit.to_tuple()[0], ("Missing gas pipe collision", row["label"],z)
            actors = [item for item in hit.to_tuple() if isinstance(item,u.Actor)]
            assert any(a.get_actor_label()==row["label"] for a in actors), (row["label"],hit.to_tuple())
            gas_hits += 1
    result["gas_pipe_obstruction_sweeps"] = gas_hits
    return result


def run():
    report = {"passed": False, "engine": u.SystemLibrary.get_engine_version(), "map": MAP}
    try:
        assets = verify_assets()
        layout, counts = verify_level()
        assert set(assets) == set(counts), "Not every reusable mesh is shown in the map"
        for key in assets:
            assets[key]["instances"] = counts[key]
        report.update(meshes=assets, unique_meshes=len(assets), unique_materials=len(assets),
                      cable_instances_without_collision={k: counts[k] for k in sorted(CABLE_MODULES) if counts[k]},
                      unique_basecolor_textures=len(assets), static_mesh_instances=sum(counts.values()),
                      unique_triangles=sum(item["triangles"] for item in assets.values()),
                      placed_triangles=sum(item["triangles"] * item["instances"] for item in assets.values()),
                      corridor_length_m=sum(math.dist(a, b) for a,b in zip(layout["spine"],layout["spine"][1:])),
                      stair_rise_m=[s["rise_m"] for s in layout["stairs"]], passed=True)
    except Exception:
        report["error"] = traceback.format_exc()
        u.log_error(report["error"])
        raise
    finally:
        REPORT.write_text(json.dumps(report, indent=2), encoding="utf-8")


if __name__ == "__main__":
    run()
