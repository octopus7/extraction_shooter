"""Run with PythonScript, SequencerScripting and GeometryScripting enabled."""
import unreal as ue

level = '/Game/Maps/IntroMap'
root = '/Game/TitleScene/'
world = ue.EditorLoadingAndSavingUtils.load_map(level)
assert world and not world.get_world_settings().get_editor_property('default_game_mode')
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
camera, = [a for a in actors if isinstance(a, ue.CameraActor)]
motion, = [a for a in actors if isinstance(a, ue.LevelSequenceActor)]
sequence = motion.get_sequence()
assert sequence.get_path_name() == root + 'Sequences/LS_Title.LS_Title'
settings = motion.get_editor_property('playback_settings')
assert settings.auto_play and settings.loop_count.value == -1
assert sequence.get_playback_end() == 600 and sequence.get_display_rate().numerator == 30
binding, = sequence.get_bindings()
keys = binding.get_tracks()[0].get_sections()[0].get_all_channels()[1].get_keys()
assert [round(keys[i].get_value(), 2) for i in (0, 15, 30, 45, 60)] == [0, 4.5, 0, -4.5, 0]
meshes = [a.static_mesh_component for a in actors if isinstance(a, ue.StaticMeshActor)]
assert len(meshes) == 10
character, = [c for c in meshes if c.static_mesh.get_name() == 'SM_Low_VC']
assert character.get_material(0).get_name() == 'M_VertexToon'
# The renderer may expose the Nanite fallback. Read the authored mesh instead.
mesh = ue.DynamicMesh()
copy_options = ue.GeometryScriptCopyMeshFromAssetOptions()
copy_options.set_editor_property('apply_build_settings', False)
copy_options.set_editor_property('request_tangents', False)
_, status = ue.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
    character.static_mesh, mesh, copy_options, ue.GeometryScriptMeshReadLOD())
assert status == ue.GeometryScriptOutcomePins.SUCCESS
assert mesh.get_triangle_count() == 459021 and mesh.get_mesh_per_vertex_colors()[2]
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
for component, vertices, triangles in [(card, 4, 2), (surface, 536936, 826815)]:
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
assert root + 'Nature/T_LilySoft' in visited
ue.log('TITLE_SCENE_VERIFIED packages={} camera={}'.format(len(visited), camera.get_path_name()))
