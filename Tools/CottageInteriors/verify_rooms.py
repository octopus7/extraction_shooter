"""Read-only UE 5.8 checks for the placed Cottage interiors and player clearance."""
import hashlib
import json
from pathlib import Path

import unreal as u

project = Path(__file__).resolve().parents[2] / "TunaSweeper"
art = project / "SourceArt/Environment/CottageInteriors"
path = project / "Content/Maps/BunkerMap.umap"
layout = json.loads((art / 'room_placement_validation.json').read_text())
assert u.SystemLibrary.get_engine_version().startswith('5.8.')
original = hashlib.sha256(path.read_bytes()).digest()
world = u.EditorLoadingAndSavingUtils.load_map(layout['level'])
assert world.get_path_name().split('.')[0] == layout['level']
actors = u.GameplayStatics.get_all_actors_of_class(world, u.Actor)
labels = {a.get_actor_label(): a for a in actors}
checks = layout['placed']
assert {k for k in labels if k.startswith("Cottage_")} == {r['label'] for r in checks}
assert len(checks) == 31 and len({r['mesh'] for r in checks}) == 28


def match(v, target):
    assert all(abs(x - y) < .003 for x, y in zip((v.x, v.y, v.z), target)), (v, target)


for item in checks:
    actor = labels[item['label']]
    comp = actor.static_mesh_component
    match(actor.get_actor_location(), item['position_cm'])
    match(actor.get_actor_scale3d(), item['scale'])
    assert abs(actor.get_actor_rotation().yaw - item['yaw']) < .003
    assert comp.static_mesh.get_path_name().split('.')[0] == (
        '/Game/Environment/Bunker/CottageInteriors/Meshes/SM_Cottage_' + item['mesh'])
    assert comp.get_material(0).get_name() == 'M_Cottage_Surface'
    assert comp.get_editor_property('visible') and not comp.get_editor_property('hidden_in_game')
    assert not actor.get_editor_property('hidden') and actor.get_actor_enable_collision()
    assert str(comp.get_collision_profile_name()) == item['collision']

assert len(layout['hidden_with_no_collision']) == 21
for label in layout['hidden_with_no_collision']:
    actor = labels[label]
    comp = actor.static_mesh_component
    assert actor.get_editor_property('hidden') and not actor.get_actor_enable_collision()
    assert comp.get_editor_property('hidden_in_game') and not comp.get_editor_property('visible')
    assert comp.get_collision_enabled() == u.CollisionEnabled.NO_COLLISION and comp.static_mesh
for row in layout['repositioned']:
    match(labels[row['label']].get_actor_location(), row['to_cm'])
for name in ('Bunker Bed', 'Bunker Teddy Bear', 'Bedside Wardrobe', 'Bedside Difficulty Candlestick',
             'BP_BoilingPot', 'BaseFacilityQuestLights'):
    assert not labels[name].get_editor_property('hidden')
u.log('HOME_LAYOUT 31 visible / 21 hidden / 9 supported props')

# Test the 34 x 88 cm player capsule along approach paths with sliding doors open.
# The trace starts above the floor. Door motion and quest behaviour are outside this test.
doors = [a for a in actors if a.get_class().get_name() == 'BP_SlidingDoor_C']
assert len(doors) == 7


def sweep(p, q):
    hit = u.SystemLibrary.capsule_trace_single_by_profile(
        world, u.Vector(*p, 99), u.Vector(*q, 99), 34., 88., 'Pawn', False,
        doors, u.DrawDebugTrace.NONE, True)
    if not hit:
        return None
    info = hit.to_tuple()
    if info[0]:
        return next(x.get_actor_label() for x in info if isinstance(x, u.Actor))


routes = {
    'kitchen': [(-293, 168), (-413, 263), (-494, 346), (-558, 448), (-577, 510)],
    'pantry': [(-413, 263), (-456, 182), (-493, 111)],
    # Follow the angled doorway before turning towards the washer.
    'laundry': [(354, 133), (440, 156), (523, 86), (633, 63)],
    'washroom': [(590, 300), (624, 328), (641, 354)],
    'bath': [(440, 344), (379, 437), (273, 486)],
    'basin': [(379, 437), (488, 508), (536, 560)],
    'bedroom': [(258, -192), (361, -289), (400, -449), (496, -517)],
    'lounge': [(-144, 24), (-113, 129), (-46, 200)],
}
# A sweep into the fridge must actually block to rule out an empty query scene.
test = sweep((-364, 250), (-265, 345))
u.log('HOME_CONTROL ' + str(test))
assert test == 'Cottage_Refrigerator', test
failures = []
for room, points in routes.items():
    for p, q in zip(points, points[1:]):
        block = sweep(p, q)
        if block:
            failures.append((room, p, q, block))
assert not failures, failures
assert hashlib.sha256(path.read_bytes()).digest() == original
u.log('HOME_ROUTES_PASS ' + str(len(routes)))
