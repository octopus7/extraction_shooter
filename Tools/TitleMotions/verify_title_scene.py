"""Run with PythonScript, SequencerScripting and GeometryScripting enabled."""
import unreal as ue

level = '/Game/Maps/IntroMap'
root = '/Game/TitleScene/'
world = ue.EditorLoadingAndSavingUtils.load_map(level)
assert world and not world.get_world_settings().get_editor_property('default_game_mode')
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
camera, = [a for a in actors if isinstance(a, ue.CameraActor)]
canopy, = [a for a in actors if isinstance(a, ue.SpotLight) and a.get_actor_label() == 'Canopy Dapple']
assert canopy.get_actor_location().z > camera.get_actor_location().z
light = canopy.get_component_by_class(ue.SpotLightComponent)
assert light.get_editor_property('intensity') > 0
mask = light.get_editor_property('light_function_material')
assert mask.get_path_name() == root + 'Effects/M_CanopyDapple.M_CanopyDapple'
assert mask.get_editor_property('material_domain') == ue.MaterialDomain.MD_LIGHT_FUNCTION
scalar = ue.MaterialEditingLibrary.get_material_default_scalar_parameter_value
assert scalar(mask, 'Period') >= 20 and 0 < scalar(mask, 'Travel') < 0.25
assert scalar(mask, 'Softness') > 0 and scalar(mask, 'Density') > 0
motion, = [a for a in actors if isinstance(a, ue.LevelSequenceActor)]
sequence = motion.get_sequence()
assert sequence.get_path_name() == root + 'Sequences/LS_Title.LS_Title'
settings = motion.get_editor_property('playback_settings')
assert not settings.auto_play, 'The title must keep the authored camera transform'
meshes = [a.static_mesh_component for a in actors if isinstance(a, ue.StaticMeshActor)]
assert len(meshes) == 10
character, = [c for c in meshes if c.static_mesh.get_name() == 'SM_Body_50pct']
assert character.get_material(0).get_name() == 'M_TitleBody'
face, = [a for a in actors if isinstance(a, ue.SkeletalMeshActor)]
assert face.get_attach_parent_actor() == character.get_owner()
component = face.skeletal_mesh_component
assert component.get_relative_transform() == ue.Transform()
skin = component.get_skeletal_mesh_asset()
assert skin.get_name() == 'SK_FaceBlink' and component.get_material(0).get_name() == 'M_BlinkToon'
data = component.get_editor_property('animation_data')
assert data.saved_playing and data.saved_looping and data.saved_play_rate == 1
assert data.anim_to_play.get_name() == 'A_FaceBlink' and data.anim_to_play.get_play_length() == 12
assert 'Blink' in map(str, skin.get_all_morph_target_names())
assert 'Blink' in map(str, ue.AnimationLibrary.get_animation_curve_names(data.anim_to_play, ue.RawCurveTrackTypes.RCT_FLOAT))
# The title body should render the full authored LOD, not the reduced Nanite fallback.
assert not character.static_mesh.get_editor_property('nanite_settings').enabled, 'Title body uses Nanite'
# UE skips 26 degenerate triangles when building the regular vertex/index buffers.
assert character.static_mesh.get_num_triangles(0) == 904299, 'Unexpected title body render LOD'
mesh = ue.DynamicMesh()
copy_options = ue.GeometryScriptCopyMeshFromAssetOptions()
copy_options.set_editor_property('apply_build_settings', False)
copy_options.set_editor_property('request_tangents', False)
_, status = ue.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
    character.static_mesh, mesh, copy_options, ue.GeometryScriptMeshReadLOD())
assert status == ue.GeometryScriptOutcomePins.SUCCESS
assert mesh.get_triangle_count() == 904325 and mesh.get_num_uv_sets() > 0
assert all(c.static_mesh.get_name() != 'SM_LilyOfTheValley' for c in meshes)
card, = [c for c in meshes if c.static_mesh.get_name() == 'SM_LilySoftCard']
assert card.get_material(0).get_editor_property('blend_mode') == ue.BlendMode.BLEND_TRANSLUCENT
assert card.get_material(0).get_editor_property('translucency_pass') == ue.MaterialTranslucencyPass.MTP_BEFORE_DOF
pp = camera.camera_component.get_editor_property('post_process_settings')
assert pp.override_depth_of_field_enabled and pp.depth_of_field_enabled
assert pp.override_depth_of_field_focal_distance and pp.override_depth_of_field_fstop
flowers, = [c for c in meshes if c.static_mesh.get_name() == 'SM_ForgetMeNots']
focus = pp.depth_of_field_focal_distance
assert card.get_world_location().x < flowers.get_world_location().x < focus
assert abs(focus - character.get_world_location().x) < 35
assert not card.get_editor_property('cast_shadow')
surface, = [c for c in meshes if c.static_mesh.get_name() == 'Surface0']
shore, = [c for c in meshes if c.static_mesh.get_name() == 'Backing1']
for component, vertices, triangles in [(card, 4, 2), (surface, 536936, 826815), (shore, 75375, 110276)]:
    geometry = ue.DynamicMesh()
    _, status = ue.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
        component.static_mesh, geometry, copy_options, ue.GeometryScriptMeshReadLOD())
    assert status == ue.GeometryScriptOutcomePins.SUCCESS
    assert (geometry.get_vertex_count(), geometry.get_triangle_count()) == (vertices, triangles)
for component in meshes:
    assert component.static_mesh.get_path_name().startswith(root)
    assert component.get_material(0).get_path_name().startswith(root)
registry = ue.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous([root.rstrip('/'), '/Game/Maps'], True)
options = ue.AssetRegistryDependencyOptions(include_hard_package_references=True,
                                            include_soft_package_references=True)
pending, visited = [level], set()
while pending:
    package = pending.pop()
    if package in visited:
        continue
    assert package == level or package.startswith(root), package
    assert ue.EditorAssetLibrary.does_asset_exist(package), package
    visited.add(package)
    pending.extend(str(p) for p in registry.get_dependencies(package, options)
                   if str(p).startswith('/Game/'))
assert root + 'Character/NewToonProfile' in visited
assert root + 'Character/Body/T_TitleBody' in visited
assert root + 'Character/Face/T_FaceRetopo' in visited
assert root + 'Nature/T_LilySoft' in visited
ue.log('TITLE_SCENE_VERIFIED packages={} camera={}'.format(len(visited), camera.get_path_name()))
