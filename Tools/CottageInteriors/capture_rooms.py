"""Offscreen review of the saved level. Never run this script in a shared session."""
import json
import time
import traceback
import hashlib
from pathlib import Path
import unreal as u

assert u.SystemLibrary.is_unattended()
assert "-executepythonscript" in u.SystemLibrary.get_command_line().lower()
assert "-renderoffscreen" in u.SystemLibrary.get_command_line().lower()
root = Path(__file__).resolve().parents[2]
art = root / "TunaSweeper/SourceArt/Environment/CottageInteriors"
level = '/Game/Maps/BunkerMap'
package = root / 'TunaSweeper/Content/Maps/BunkerMap.umap'
original = hashlib.sha256(package.read_bytes()).hexdigest()
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
shots = [
    ("Kitchen", (-455,263,57), (-675,-7,1025), 46),
    ("KitchenDetail", (-362,438,84), (-402,-323,488), 44),
    ("Laundry", (718,65,99), (-445,35,375), 40),
    ("Bath", (394,572,66), (-568,-303,761), 44),
    ("Washroom", (709,394,51), (-161,-61,376), 33),
    ("Lounge", (76,137,68), (-325,-291,506), 51),
    ("Bedroom", (571,-387,56), (-536,115,634), 51),
    ("Interior", (398,109,43), (-844,-7,1453), 56),
    ("Overview", (0,8,51), (-1150,0,2870), 55)
]
clock = time.monotonic
start = clock()
stage, index, busy = "open", 0, False
task = camera = None
results = []


def next_stage(state):
    global stage, frames, since
    frames = 0
    stage = state
    since = clock()
    u.log("COTTAGE_REVIEW " + str((index, state)))


def stop(error=None):
    u.unregister_slate_post_tick_callback(handle)
    unchanged = original == hashlib.sha256(package.read_bytes()).hexdigest()
    if error:
        u.log_error(error)
    data = dict(engine=u.SystemLibrary.get_engine_version(), level=level, captures=results,
                power="restored lights for capture only", saved_level_unchanged=unchanged, passed=not error and unchanged and len(shots)==len(results))
    (art/'rooms_capture.json').write_text(json.dumps(data, indent=2))
    # Let the -ExecutePythonScript host queue its own deferred exit on the
    # next editor tick, after the Slate callback is no longer on the stack.
    u.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(seconds):
    global index, busy, task, camera, frames, path, changed
    if busy:
        return
    busy = True
    frames += 1
    try:
        assert clock()-start < 240, "Timeout at " + stage
        if stage == "open" and frames >= 6 and levels.get_viewport_config_keys():
            assert levels.load_level(level)
            world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
            saved = [a for a in actors.get_all_level_actors() if a.get_actor_label().startswith("Cottage_")]
            assert len(saved) == 31 and len({a.static_mesh_component.static_mesh.get_name() for a in saved}) == 28
            # Preview full power using only the existing lights, without changing game state.
            power = {"PointLightDinning", "PointLightBathroom", "PointLightBedroom",
                     "PointLightBedroomNightstand", "PointLightBedroomWall",
                     "PointLightWorkroom", "PointLightLaundryRoom", "PointLightLaundryRoom_ShortRange"}
            found = set()
            for a in actors.get_all_level_actors():
                key = a.get_actor_label()
                if key in power:
                    light = a.get_component_by_class(u.PointLightComponent)
                    light.set_visibility(key != 'PointLightLaundryRoom_ShortRange')
                    found.add(key)
            assert power == found, power - found
            # Increase shadow sampling only in this offscreen process.
            for command in ("r.Shadow.Virtual.SMRT.AdaptiveRayCount 0",
                            "r.Shadow.Virtual.SMRT.RayCountDirectional 64",
                            "r.Shadow.Virtual.SMRT.SamplesPerRayDirectional 12"):
                u.SystemLibrary.execute_console_command(world, command)
            next_stage("camera")
        elif stage == "camera" and frames>=10:
            label, target, offset, fov = shots[index]
            aim = u.Vector(*target)
            pos = aim + u.Vector(*offset)
            rot = u.MathLibrary.find_look_at_rotation(pos, aim)
            camera = actors.spawn_actor_from_class(u.CameraActor, pos, rot, transient=True)
            camera.camera_component.set_editor_property("field_of_view", fov)
            camera.camera_component.set_editor_property('aspect_ratio', 1.6)
            levels.editor_set_game_view(True)
            levels.pilot_level_actor(camera)
            levels.set_exact_camera_view(True)
            u.AutomationLibrary.set_editor_active_viewport_view_mode(u.ViewModeIndex.VMI_LIT)
            u.AutomationLibrary.finish_loading_before_screenshot()
            next_stage("warm")
        elif stage == "warm":
            levels.editor_invalidate_viewports()
            if frames >= 64 and clock()-since>3.2:
                path = art / 'Previews' / ("Room_" + shots[index][0] + ".png")
                changed = path.stat().st_mtime_ns if path.exists() else 0
                task = u.AutomationLibrary.take_high_res_screenshot(
                    2080, 1300, str(path), camera=camera, mask_enabled=False,
                    capture_hdr=False, delay=1., force_game_view=True)
                next_stage("pending")
        elif stage == "pending":
            levels.editor_invalidate_viewports()
            if task and task.is_task_done() and path.exists() and path.stat().st_mtime_ns>changed:
                img = path.read_bytes()
                assert len(img)>8192 and img[-8:-4]==b'IEND'
                results.append(dict(file=path.name,sha256=hashlib.sha256(img).hexdigest(),
                                    camera_offset_cm=list(shots[index][2]), target=list(shots[index][1]), fov=shots[index][3]))
                levels.eject_pilot_level_actor()
                actors.destroy_actor(camera)
                index += 1
                if index<len(shots):
                    next_stage("camera")
                else:
                    next_stage("finish")
        elif stage == "finish" and frames > 12:
            stop()
    except Exception:
        stop(traceback.format_exc())
    finally:
        busy=False


next_stage("open")
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle = u.register_slate_post_tick_callback(tick)
