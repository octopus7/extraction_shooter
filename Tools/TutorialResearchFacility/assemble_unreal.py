"""Build a new tutorial-facility map with the existing static-mesh kit.

Use UE 5.8 UnrealEditor-Cmd with -run=pythonscript -script=<this file>.
TRF_MAP is the new /Game/Maps/<name> package. TRF_SPEC is the JSON layout
specification and defaults to the authored tutorial.json. Inputs may be shared
by multiple runs. Each output map must have a new package name.
"""
from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import re
import sys
import tempfile

import unreal as u

sys.path.insert(0, str(Path(__file__).resolve().parent))
from assemble_layout import FAMILIES, FLOOR_MODULES, NONBLOCKING, SOURCE, compile_layout, local_xy

MESH_FOLDER = "/Game/Environment/TutorialResearchFacility/Meshes"
PANEL_SPARKS = "/Game/Environment/TutorialResearchFacility/FX/P_TRF_OpenPanelSparks"
SPARK_SOCKET = "SparkTerminal"


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def map_filename(package):
    prefix = "/Game/Maps/"
    name = package.removeprefix(prefix)
    # A map's package and contained UWorld share the same Unreal object name.
    invalid = set("\\\":*?<>|' ,/.&!~\n\r\t@#(){}[]=;^%$`")
    if not package.startswith(prefix) or not name or any(c in invalid for c in name):
        raise ValueError("TRF_MAP must be a new package directly under /Game/Maps, without an extension")
    content = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))
    return content / "Maps" / (name + ".umap")


def ensure_new(package, filename):
    if filename.exists() or filename.with_suffix(".uasset").exists() or u.EditorAssetLibrary.does_asset_exist(package):
        raise FileExistsError(f"An Unreal package already exists at {package}")


@contextmanager
def reserve_output(filename):
    # Concurrent commandlets targeting the same package must not replace one another.
    identity = os.path.normcase(str(filename.resolve())).encode("utf8")
    name = "trf-map-" + hashlib.sha256(identity).hexdigest() + ".lock"
    lock = Path(tempfile.gettempdir()) / name
    if os.name == "nt":
        # Windows removes this reservation even when the process exits unexpectedly.
        handle = os.open(lock, os.O_CREAT | os.O_EXCL | os.O_RDWR | os.O_TEMPORARY)
        try:
            yield
        finally:
            os.close(handle)
    else:
        import fcntl
        with lock.open("a+b") as handle:
            fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
            yield


def load_meshes(layout):
    available = set()
    for group in FAMILIES:
        manifest = read_json(SOURCE / group / "manifest.json")
        available.update(spec["key"] for spec in manifest["assets"])
    keys = {row["key"] for row in layout["meshes"]}
    if keys - available:
        raise ValueError(f"Unknown tutorial mesh keys: {sorted(keys-available)}")
    meshes = {}
    for key in sorted(keys):
        path = f"{MESH_FOLDER}/SM_TRF_{key}"
        mesh = u.load_asset(path)
        if not isinstance(mesh, u.StaticMesh):
            raise FileNotFoundError(path)
        meshes[key] = mesh
    return meshes


def cm(point):
    return u.Vector(*(v * 100 for v in point))


def spawn(actor_type, label, group, point, yaw=0, pitch=0):
    rotation = u.Rotator(pitch=pitch, yaw=yaw, roll=0)
    actor = u.EditorLevelLibrary.spawn_actor_from_class(actor_type, cm(point), rotation)
    if not actor:
        raise RuntimeError(f"Failed to spawn {label}")
    actor.set_actor_label(label)
    actor.set_folder_path("TutorialResearchFacility/" + group)
    return actor


def attach_panel_sparks(panel, row):
    mesh = panel.static_mesh_component
    system = u.load_asset(PANEL_SPARKS)
    if not isinstance(system, u.ParticleSystem) or not mesh.does_socket_exist(SPARK_SOCKET):
        raise RuntimeError(f"Missing spark system or terminal socket for {row['label']}")
    emitter = spawn(u.Emitter, row["label"] + "_Sparks", row["group"], row["location_m"])
    snap = u.AttachmentRule.SNAP_TO_TARGET
    emitter.attach_to_actor(panel, SPARK_SOCKET, snap, snap, snap, False)
    emitter.particle_system_component.set_template(system)
    return emitter


def practical_light(index, row):
    label = f"Practical_{index:02}_{row['group']}"
    actor = spawn(u.SpotLight if "target" in row else u.PointLight, label, "Lighting", row["xyz"])
    light = actor.light_component
    light.set_mobility(u.ComponentMobility.MOVABLE)
    if "target" in row:
        actor.set_actor_rotation(u.MathLibrary.find_look_at_rotation(cm(row["xyz"]), cm(row["target"])), False)
        light.set_editor_property("inner_cone_angle", row.get("inner_deg", 27.0))
        light.set_editor_property("outer_cone_angle", row.get("outer_deg", 52.0))
    light.set_editor_property("intensity_units", u.LightUnits.LUMENS)
    light.set_intensity(row["lumens"])
    light.set_editor_property("attenuation_radius", row["radius_m"] * 100)
    light.set_editor_property("source_radius", row.get("source_radius_m", .10) * 100)
    light.set_editor_property("cast_shadows", row.get("pool") in ("overlook", "daylight"))
    if "rgb" in row:
        light.set_light_color(u.LinearColor(*row["rgb"], 1))
    light.set_editor_property("use_temperature", "rgb" not in row)
    light.set_editor_property("temperature", row.get("kelvin", 3900.0 if row["warm"] else 5100.0))
    return actor


def light_map(layout, center):
    for index, row in enumerate(layout["lights"]):
        practical_light(index, row)
    for label, pitch, yaw, intensity, rgb, shadows in (
        ("Overhead_Bounce", -61, -43, 1.65, (.86, .91, 1), True),
        ("Soft_Fill", -47, 135, .82, (1, .91, .78), False),
    ):
        actor = spawn(u.DirectionalLight, label, "Lighting", (*center, 15), yaw, pitch)
        light = actor.light_component
        light.set_mobility(u.ComponentMobility.MOVABLE)
        light.set_light_color(u.LinearColor(*rgb, 1))
        light.set_intensity(intensity)
        light.set_editor_property("light_source_angle", 8.0)
        light.set_editor_property("cast_shadows", shadows)
        light.set_forward_shading_priority(1 if shadows else 0)
    volume = spawn(u.PostProcessVolume, "Facility_Exposure", "Lighting", (*center, 0))
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for name, value in {
        "override_auto_exposure_method": True, "auto_exposure_method": u.AutoExposureMethod.AEM_MANUAL,
        "override_auto_exposure_bias": True, "auto_exposure_bias": -1.10,
        "override_auto_exposure_apply_physical_camera_exposure": True, "auto_exposure_apply_physical_camera_exposure": False,
        "override_bloom_intensity": True, "bloom_intensity": 0.0,
        "override_film_grain_intensity": True, "film_grain_intensity": 0.0,
    }.items():
        settings.set_editor_property(name, value)
    void_pass = u.load_asset("/Game/Environment/TutorialResearchFacility/Materials/M_TRF_ExteriorVoid")
    if not void_pass:
        raise FileNotFoundError("Missing facility exterior post-process material")
    blendables = u.WeightedBlendables()
    blendables.set_editor_property("array", [u.WeightedBlendable(weight=1.0, object=void_pass)])
    settings.set_editor_property("weighted_blendables", blendables)
    volume.set_editor_property("settings", settings)


def overview(layout, center):
    cx, cy = center
    camera = spawn(u.CameraActor, "Tutorial_Overview", "Overview", (cx - 15, cy, 50))
    rotation = u.MathLibrary.find_look_at_rotation(camera.get_actor_location(), cm((cx, cy, .8)))
    camera.set_actor_rotation(rotation, False)
    component = camera.camera_component
    component.set_editor_property("projection_mode", u.CameraProjectionMode.ORTHOGRAPHIC)
    floors = [r["location_m"] for r in layout["meshes"] if r["key"] in FLOOR_MODULES]
    # Keep the shipped overview framing for its layout, and include larger or translated variants.
    half_w = max(abs(y-cy)+1 for _, y, _ in floors)
    half_h = max(abs(x-cx)+1 for x, _, _ in floors)
    if layout["extraction"]:
        corners = layout["extraction"]["corners_m"]
        half_w = max(half_w, max(abs(y-cy) for _, y in corners))
        half_h = max(half_h, max(abs(x-cx) for x, _ in corners))
    width_m = max(68, 2.12 * half_w, 2.12 * half_h * component.get_editor_property("aspect_ratio"))
    component.set_editor_property("ortho_width", width_m * 100)


def overlook_barrier(bay):
    # Pawn-only barrier follows the full railing and overlaps its end posts.
    x, y = bay["center"]
    yaw = 90 if bay["tangent"][1] else 0
    actor = spawn(u.StaticMeshActor, "Overlook_PawnBarrier", "Overlook", (x,y,2.1), yaw)
    comp = actor.static_mesh_component
    comp.set_static_mesh(u.load_asset("/Engine/BasicShapes/Cube.Cube"))
    actor.set_actor_scale3d(u.Vector(bay["length_m"]+.15,.14,4.4))
    comp.set_visibility(False)
    comp.set_hidden_in_game(True)
    comp.set_cast_shadow(False)
    comp.set_collision_profile_name("InvisibleWall")
    comp.set_collision_enabled(u.CollisionEnabled.QUERY_ONLY)
    comp.set_collision_response_to_all_channels(u.CollisionResponseType.ECR_IGNORE)
    comp.set_collision_response_to_channel(u.CollisionChannel.ECC_PAWN, u.CollisionResponseType.ECR_BLOCK)


def extraction_point(extraction):
    point_class = u.EditorAssetLibrary.load_blueprint_class(extraction["blueprint"])
    if not point_class:
        raise FileNotFoundError(extraction["blueprint"])
    point = spawn(point_class, "Tutorial_ExtractionPoint", "ExtractionHall", extraction["center_m"])
    point.set_editor_property("target_level_name", extraction["target_level"])
    # Use the actor's animated sprites with an unlit smoke material for this underground room.
    smoke = u.load_asset("/Game/Environment/TutorialResearchFacility/Materials/M_TRF_ExtractionSmoke")
    if not smoke:
        raise FileNotFoundError("M_TRF_ExtractionSmoke")
    point.set_editor_property("extraction_particle_system", None)
    point.set_editor_property("smoke_signal_sprite_material", smoke)
    point.set_editor_property("enable_fallback_particle_effect", False)
    point.set_editor_property("enable_smoke_signal_effect", True)
    point.set_editor_property("smoke_signal_base_height", 15.0)
    point.set_editor_property("smoke_signal_column_height", 280.0)
    point.set_editor_property("smoke_signal_top_diameter", 205.0)
    point.set_editor_property("smoke_signal_wind_speed_cm_per_second", 26.0)
    point.set_editor_property("smoke_signal_base_color", u.LinearColor(.035, 1.0, .15, 1.0))
    point.set_editor_property("smoke_signal_top_color", u.LinearColor(.11, .53, .16, 1.0))
    return point


def training_actor(cls, role, pose):
    tag = "VRTraining." + role
    actor = spawn(cls, "VRTraining_" + role, "Training", pose["xyz"], pose["yaw"])
    actor.set_editor_property("tags", [*actor.get_editor_property("tags"), tag])
    return actor


def supply_crate(role, pose, finish, definition, contents, hinge):
    actor = training_actor(u.TunaSweeperLootContainerActor, role, pose)
    actor.set_editor_property("use_component_mesh_presentation", True)
    actor.set_editor_property("lid_pivot_relative_location", u.Vector(*hinge))
    actor.get_lid_pivot_component().set_relative_location(u.Vector(*hinge), False, False)
    for part, comp in (("Body", actor.get_body_mesh_component()), ("Lid", actor.get_lid_mesh_component())):
        mesh = u.load_asset(f"/Game/Interaction/LootContainerSet/Meshes/SM_LC_{finish}_{part}")
        if not mesh:
            raise FileNotFoundError(f"Loot container mesh {finish} {part}")
        comp.set_static_mesh(mesh)
        comp.set_editor_property("override_materials", [])
        comp.set_relative_location(u.Vector(), False, False)
        comp.set_relative_scale3d(u.Vector(1, 1, 1))
    actor.set_container_data_ids(definition, contents)


def training_course(world, layout, hatch):
    t = layout["training"]
    if not t:
        return
    hatch.set_editor_property("tags", [*hatch.get_editor_property("tags"), "VRTraining.Hatch"])
    hatch.set_editor_property("extraction_hold_seconds", 4.0)
    supply_crate("WeaponCrate", t["weapon_crate"], "Metal", 7002, 8054, (0, -47.5, 50))
    supply_crate("FoodCrate", t["food_crate"], "Wood", 7001, 8055, (0, -40, 46))
    # Target points keep the combatants from acquiring the player across earlier lessons.
    training_actor(u.TargetPoint, "FirstEnemy", t["first_enemy"])
    training_actor(u.TargetPoint, "SecondEnemy", t["second_enemy"])

    frame_mesh = u.load_asset(MESH_FOLDER + "/SM_TRF_DoorBay4")
    for name, role in (("manual_gate", "DoorFrame"), ("powered_gate", "RemoteDoorFrame")):
        gate = t[name]
        x, y, z = gate["xyz"]
        # The frame's pivot is the end of the four-metre corridor, not the hinge.
        side = local_xy((x, y), gate["yaw"], -2, -.10)
        frame = training_actor(u.StaticMeshActor, role, dict(xyz=(*side, z), yaw=gate["yaw"]))
        frame.static_mesh_component.set_static_mesh(frame_mesh)
        frame.static_mesh_component.set_mobility(u.ComponentMobility.STATIC)

    gate = t["manual_gate"]
    x, y, z = gate["xyz"]
    # Swing forward from the right jamb to clear the gas pipe on the opposite wall.
    hinge = local_xy((x, y), gate["yaw"], .98, 0)
    door = training_actor(u.TunaSweeperDoorActor, "Door", dict(xyz=(*hinge, z), yaw=gate["yaw"]+180))
    door.set_editor_properties(dict(door_body_extent=u.Vector(98, 5, 118.5),
                                    open_hinge_relative_rotation=u.Rotator(yaw=-90),
                                    door_body_relative_location=u.Vector(98, 0, 118.5),
                                    door_mesh_relative_location=u.Vector(),
                                    door_mesh_relative_scale=u.Vector(1, 1, 1),
                                    interactable_relative_location=u.Vector(98, 0, 105)))
    leaf = door.get_component_by_class(u.StaticMeshComponent)
    leaf.set_static_mesh(u.load_asset(MESH_FOLDER + "/SM_TRF_SecurityDoor"))
    leaf.set_relative_location(u.Vector(), False, False)
    leaf.set_relative_scale3d(u.Vector(1, 1, 1))

    powered = training_actor(u.TunaSweeperSlidingDoorActor, "RemoteDoor", t["powered_gate"])
    powered.set_editor_properties(dict(door_width=200.0, door_height=240.0, door_thickness=12.0,
                                       panel_travel_distance=105.0, door_frame_mesh=None,
                                       auto_open_on_player_proximity=False))
    panel = training_actor(u.VRTutorialDoorPanel, "RemotePanel", t["remote_panel"])
    panel.get_component_by_class(u.StaticMeshComponent).set_static_mesh(u.load_asset(MESH_FOLDER + "/SM_TRF_PowerPanel"))
    training_actor(u.VRTutorialDirector, "Director", dict(xyz=layout["spawn_m"], yaw=layout["spawn_yaw"]))

    # The raised entry, encounters and hatch must share navigation in the saved map.
    floors = [m["location_m"] for m in layout["meshes"] if m["key"] in FLOOR_MODULES]
    xs, ys, zs = zip(*floors)
    center = ((min(xs)+max(xs))/2, (min(ys)+max(ys))/2, (min(zs)+max(zs))/2)
    extent = cm(((max(xs)-min(xs))/2+2, (max(ys)-min(ys))/2+2, (max(zs)-min(zs))/2+4))
    nav = spawn(u.NavMeshBoundsVolume, "VRTraining_Navigation", "Training", center)
    _, bounds = nav.get_actor_bounds(False)
    if min(bounds.x, bounds.y, bounds.z) <= 0:
        raise RuntimeError("Unable to create a navigation volume for the tutorial")
    nav.set_actor_scale3d(u.Vector(extent.x/bounds.x, extent.y/bounds.y, extent.z/bounds.z))
    nav_data = u.GameplayStatics.get_all_actors_of_class(world, u.RecastNavMesh)
    if not nav_data:
        nav_data = [spawn(u.RecastNavMesh, "VRTraining_Recast", "Training", center)]
    for data in nav_data:
        data.set_editor_property("runtime_generation", u.RuntimeGenerationType.DYNAMIC)
        data.set_editor_property("force_rebuild_on_load", True)
    u.SystemLibrary.execute_console_command(world, "RebuildNavigation")


def populate(world, layout, meshes):
    settings = world.get_world_settings()
    settings.set_editor_property("kill_z", -1200)
    settings.set_editor_property("force_no_precomputed_lighting", True)
    for row in layout["meshes"]:
        if "jib_actor" in row:
            if row["label"] == row["jib_actor"]:
                spawn(u.WallJibSeat, row["label"], row["group"], row["location_m"], row["yaw"])
            continue
        actor = spawn(u.StaticMeshActor, row["label"], row["group"], row["location_m"], row["yaw"])
        component = actor.static_mesh_component
        component.set_static_mesh(meshes[row["key"]])
        component.set_mobility(u.ComponentMobility.STATIC)
        component.set_editor_property("generate_overlap_events", False)
        if row["key"] == "OpenPowerPanel":
            attach_panel_sparks(actor, row)
        if "lamp_rgb" in row:
            # Zero-initialised custom data keeps ordinary fixtures white.
            component.set_default_custom_primitive_data_vector3(0, u.Vector(*(v-1 for v in row["lamp_rgb"])))
        if row["key"] in NONBLOCKING:
            component.set_collision_profile_name("NoCollision")
            component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
            actor.set_actor_enable_collision(False)
    if layout["flood_bay"]:
        overlook_barrier(layout["flood_bay"])
    extraction = layout["extraction"]
    if extraction:
        hatch = extraction_point(extraction)
        training_course(world, layout, hatch)
    spawn(u.PlayerStart, "Tutorial_Entry_PlayerStart", "Entry", layout["spawn_m"], layout["spawn_yaw"])
    xs, ys = zip(*layout["spine"])
    center = ((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2)
    light_map(layout, center)
    overview(layout, center)


def assemble(spec, package):
    filename = map_filename(package)
    with reserve_output(filename):
        ensure_new(package, filename)
        layout = compile_layout(read_json(spec))
        meshes = load_meshes(layout)
        world = u.EditorLoadingAndSavingUtils.new_blank_map(False)
        if not world:
            raise RuntimeError("Unable to create a blank editor world")
        populate(world, layout, meshes)
        ensure_new(package, filename)
        if not u.EditorLoadingAndSavingUtils.save_map(world, package) or not filename.is_file():
            raise RuntimeError(f"Failed to save {package}")
    u.log(f"TRF_ASSEMBLED {package} | {len(layout['meshes'])} mesh placements, {len(meshes)} mesh assets")


if __name__ == "__main__":
    if not re.search(r'(?:^|[\s"])-run="?pythonscript(?:[\s"]|$)', u.SystemLibrary.get_command_line(), re.I):
        raise RuntimeError("Run this map builder in a separate UnrealEditor-Cmd -run=pythonscript process")
    source = Path(os.environ.get("TRF_SPEC") or SOURCE / "tutorial.json")
    assemble(source, os.environ.get("TRF_MAP", ""))
