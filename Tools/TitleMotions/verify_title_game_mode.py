"""Read-only IntroMap PIE regression: fixed camera, looping blink, menu and no gameplay pawn.

Run in a separate UnrealEditor process with -ExecutePythonScript=<this file>.
Never saves assets or alters the user's editor session.
"""
import json
import time
import traceback
from pathlib import Path
import unreal

OUT = Path(__file__).resolve().parents[2] / 'TunaSweeper/Saved/Automation/TitleGameMode.json'
OUT.parent.mkdir(parents=True, exist_ok=True)
report = {'status': 'running'}
OUT.write_text(json.dumps(report), encoding='utf-8')
unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/IntroMap')
camera, = [a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
           if isinstance(a, unreal.CameraActor)]
base_location = camera.get_actor_location()
base_rotation = camera.get_actor_rotation()
menu_class = unreal.EditorAssetLibrary.load_blueprint_class('/Game/UI/WBP_IntroMenu')
gameplay_class = unreal.EditorAssetLibrary.load_blueprint_class('/Game/Core/BP_TunaSweeperGameMode')
assert menu_class and gameplay_class, 'Required gameplay/menu assets must load before PIE'
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
started = time.monotonic()
frames = 0
busy = False


def tick(delta):
    global frames, busy
    if busy:
        return
    busy = True
    frames += 1
    try:
        assert time.monotonic() - started < 180, 'PIE timed out'
        if frames == 10:
            levels.editor_request_begin_play()
        if frames < 100:
            return
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:
            return
        pc = unreal.GameplayStatics.get_player_controller(world, 0)
        assert pc, 'Title must retain the local player controller'
        pawns = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Pawn)
        report['pawns'] = [p.get_class().get_name() for p in pawns]
        report['controller'] = pc.get_class().get_name()
        report['view_target'] = pc.get_view_target().get_class().get_name()
        assert not pawns, 'IntroMap must not spawn gameplay or spectator pawns: ' + str(report['pawns'])
        assert pc.get_controlled_pawn() is None, 'Title controller must not possess a pawn'
        assert isinstance(pc.get_view_target(), unreal.CameraActor), 'Title camera must remain active'
        view = pc.get_view_target()
        assert view.get_actor_location() == base_location, 'Title camera drifted from its authored location'
        assert view.get_actor_rotation() == base_rotation, 'Title camera rotated away from its authored view'
        report['fixed_camera_frames'] = report.get('fixed_camera_frames', 0) + 1
        face, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.SkeletalMeshActor)
        component = face.skeletal_mesh_component
        position = component.get_position()
        blink = component.get_anim_instance().get_curve_value('Blink')
        report['max_blink'] = max(report.get('max_blink', 0.0), blink)
        report['min_blink'] = min(report.get('min_blink', 1.0), blink)
        if position < report.get('previous_position', 0.0):
            report['looped'] = True
        report['previous_position'] = position
        if report['fixed_camera_frames'] < 180 or not report.get('looped'):
            return
        assert report['min_blink'] < 0.05 and report['max_blink'] > 0.9, 'Blink did not open and close'
        menus = unreal.WidgetLibrary.get_all_widgets_of_class(world, menu_class, False)
        # The developer logo can still be playing on a first launch.
        if not any(w.is_in_viewport() for w in menus):
            assert time.monotonic() - started < 60, 'Title menu did not appear after startup'
            return
        report['menu_visible'] = True
        gameplay = unreal.get_default_object(gameplay_class)
        assert gameplay.get_editor_property('default_pawn_class'), 'Gameplay must retain its default pawn'
        report['gameplay_pawn'] = gameplay.get_editor_property('default_pawn_class').get_name()
        report['status'] = 'passed'
    except Exception:
        report['status'] = 'failed'
        report['error'] = traceback.format_exc()
    finally:
        busy = False
        if report['status'] != 'running':
            OUT.write_text(json.dumps(report, indent=2), encoding='utf-8')
            unreal.log('TITLE_GAME_MODE_RESULT ' + json.dumps(report))
            unreal.unregister_slate_post_tick_callback(handle)
            levels.editor_request_end_play()
            unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
