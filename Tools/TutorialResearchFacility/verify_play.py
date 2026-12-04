"""Walk the tutorial route using the possessed project character in UE 5.8 PIE.

Run the editor unattended with -saveddirsuffix=TRFPlayQA and execute this file
through the editor's Python console so Slate can continue ticking during PIE.
"""
import json
import math
from pathlib import Path
import sys
import time
import traceback

import unreal as u

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from assemble_layout import CABLE_MODULES, SOURCE, compile_layout
from verify_level import MAP, cable_capsule_passage, cable_surface_samples, collision_route, read, route_points

REPORT = HERE.parents[1] / "TunaSweeper/Saved/TRFWork/play.json"


def position(vector):
    return (vector.x, vector.y, vector.z)


def rounded(point):
    return [round(value, 2) for value in point]


def nearest_wire(samples, start, end):
    """Closest mesh sample to the continuous horizontal foot path between two PIE ticks."""
    dx, dy = end[0] - start[0], end[1] - start[1]
    length_sq = dx*dx + dy*dy

    def near(point):
        t = ((point[0]-start[0])*dx + (point[1]-start[1])*dy) / length_sq if length_sq else 0.
        t = max(0., min(1., t))
        feet = (start[0] + t*dx, start[1] + t*dy, start[2] + t*(end[2]-start[2]))
        return math.dist(point[:2], feet[:2]), point, feet

    return min(near(point) for point in samples)


def crosses_box(start,end,bounds):
    left,right = 0.,1.
    for a,b,lo,hi in zip(start,end,*bounds):
        if abs(b-a)<1e-7:
            if not lo<=a<=hi:
                return False
        else:
            t0,t1=sorted(((lo-a)/(b-a),(hi-a)/(b-a)))
            left,right=max(left,t0),min(right,t1)
            if left>right:
                return False
    return True

class WalkTest:
    def __init__(self):
        self.started = time.monotonic()
        self.stage = "initializing"
        self.handle = None
        self.isolated = False
        self.busy = False
        self.report = dict(passed=False, walk_passed=False, error=None, map=MAP, movement="APawn::AddMovementInput",
                           reached=[], actual_route_length_m=0.0)

    def save(self):
        self.report["stage"] = self.stage
        REPORT.parent.mkdir(parents=True, exist_ok=True)
        temporary = REPORT.with_suffix(".tmp")
        temporary.write_text(json.dumps(self.report, indent=2), encoding="utf-8")
        temporary.replace(REPORT)

    def start(self):
        saved = Path(u.Paths.project_saved_dir()).resolve()
        self.isolated = u.SystemLibrary.is_unattended() and saved.name == "Saved_TRFPlayQA"
        if not self.isolated:
            raise RuntimeError("Tutorial PIE verification requires unattended -saveddirsuffix=TRFPlayQA")
        self.layout = compile_layout(read(SOURCE / "tutorial.json"))
        self.points = [tuple(100 * value for value in p) for p in route_points(self.layout)]
        turns = [f"HallTurn{i:02d}" for i in range(1, len(self.layout["spine"]) - 1)]
        self.names = (["EntryFoyer", "EntryThreshold", "EntryLanding", "EntryRampFoot"] + turns +
                      ["ExitRampFoot", "ExitLanding", "ExitThreshold", "ExitFoyer"])
        if self.layout["extraction"]:
            self.names.extend(("ExtractionHallEntrance", "ExtractionPoint"))
        assert len(self.names) == len(self.points)
        # Cross the threshold onto each authored finish and return to the hall.
        finishes = {room["name"]: room for room in self.layout["rooms"] if room.get("floor_module")}
        for door in self.layout["doorways"]:
            if door["room"] not in finishes:
                continue
            x, y = door["centre"]
            nx, ny = door["into"]
            hall = ((x - 2*nx)*100, (y - 2*ny)*100, 0)
            interior = ((x + 1.7*nx)*100, (y + 1.7*ny)*100, 0)
            for i, (a, b) in enumerate(zip(self.points, self.points[1:])):
                if abs(math.dist(a, hall) + math.dist(hall, b) - math.dist(a, b)) < .01:
                    name = door["room"]
                    room = finishes[name]
                    x0, y0 = room["bounds"][:2]
                    inside = [(name+"Floor", interior)]
                    for label, px, py in room.get("walk_checks", []):
                        inside.append((name+label, ((x0+px)*100, (y0+py)*100, 0)))
                    path = [(name+"Approach", hall), *inside]
                    path.extend((label+"Return", point) for label, point in reversed(inside[:-1]))
                    path.append((name+"Return", hall))
                    self.points[i+1:i+1] = [point for _, point in path]
                    self.names[i+1:i+1] = [label for label, _ in path]
                    break
            else:
                raise AssertionError(f"Missing walk route to {door['room']}")
        bay = self.layout.get("flood_bay")
        if bay:
            x,y = bay["center"]
            nx,ny = bay["normal"]
            centerline = ((x-2*nx)*100,(y-2*ny)*100,0)
            for i,(a,b) in enumerate(zip(self.points,self.points[1:])):
                if abs(math.dist(a,centerline)+math.dist(b,centerline)-math.dist(a,b)) < .01:
                    self.points.insert(i+1, ((x-1.1*nx)*100,(y-1.1*ny)*100,0))
                    self.names.insert(i+1, "OverlookJump")
                    break
            else:
                raise AssertionError("Overlook is not adjacent to the walk route")
        route_m = sum(math.dist(a, b) for a, b in zip(self.points, self.points[1:])) / 100
        self.report.update(engine=u.SystemLibrary.get_engine_version(), planned_route_length_m=round(route_m, 3),
                           planned_checkpoints=self.names)
        self.levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
        self.editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
        if not self.levels.load_level(MAP):
            raise RuntimeError(f"Unable to load {MAP}")
        self.stage = "waiting_for_editor"
        self.ticks = 0
        self.save()
        u.EditorPythonScripting.set_keep_python_script_alive(True)
        self.handle = u.register_slate_post_tick_callback(self.tick)

    def start_walk(self, world, pawn, game_time):
        if not isinstance(pawn, u.TunaSweeperTopDownCharacter):
            raise AssertionError(f"Wrong project character: {pawn.get_class().get_path_name()}")
        assert pawn.get_controller() == u.GameplayStatics.get_player_controller(world, 0)
        assert world.get_name().endswith(MAP.rsplit("/", 1)[-1]), world.get_name()
        self.world = world
        self.pawn = pawn
        self.camera_manager = u.GameplayStatics.get_player_camera_manager(world,0)
        self.vent_bounds = []
        cables = {r["label"]: r for r in self.layout["meshes"] if r["key"] in CABLE_MODULES}
        local_samples = {}
        passages = {}
        self.centerline_cables = {}
        self.crossed_cables = {}
        self.sight_samples = 0
        for actor in u.GameplayStatics.get_all_actors_of_class(world,u.StaticMeshActor):
            label = actor.get_actor_label()
            if label.startswith("Exhaust_"):
                origin,extent = actor.get_actor_bounds(False)
                self.vent_bounds.append((position(origin-extent),position(origin+extent)))
            if label in cables:
                component = actor.static_mesh_component
                key = cables[label]["key"]
                mesh = component.static_mesh
                assert mesh and mesh.get_name() == "SM_TRF_" + key, label
                assert component.get_collision_enabled() == u.CollisionEnabled.NO_COLLISION, label
                if key not in local_samples:
                    local_samples[key] = cable_surface_samples(mesh)
                transform = component.get_world_transform()
                samples = [position(u.MathLibrary.transform_location(transform, p)) for p in local_samples[key]]
                floor_z = component.get_world_location().z
                passages[label] = cable_capsule_passage(world, pawn, samples, floor_z)
                xy = cables[label]["location_m"][:2]
                spine = self.layout["spine"]
                if any(abs(math.dist(a, xy) + math.dist(xy, b) - math.dist(a, b)) < 1e-6
                       for a, b in zip(spine, spine[1:])):
                    self.centerline_cables[label] = (samples, floor_z)
        self.report.update(cable_instances_without_collision=sorted(passages), cable_capsule_passages=passages)
        assert set(passages) == set(cables), ("Missing cable placements in PIE", set(cables) - set(passages))
        exposed_types = {cables[label]["key"] for label, passage in passages.items() if passage}
        assert exposed_types == set(local_samples), ("No exposed player-sized cable passage", set(local_samples)-exposed_types)
        self.wire_tolerance = min(20., pawn.capsule_component.get_scaled_capsule_radius() / 2)
        self.half = pawn.capsule_component.get_scaled_capsule_half_height()
        center = position(pawn.get_actor_location())
        spawn = tuple(100 * c for c in self.layout["spawn_m"])
        starts = u.GameplayStatics.get_all_actors_of_class(world, u.PlayerStart)
        authored = [a for a in starts if math.dist(position(a.get_actor_location()), spawn) < 1]
        assert len(authored) == 1, f"Expected one authored PlayerStart at {spawn}"
        feet = (center[0], center[1], center[2] - self.half)
        self.report.update(pawn=pawn.get_class().get_path_name(), player_start_cm=rounded(spawn),
                           spawn_capsule_center_cm=rounded(center), entry_foot_z_cm=round(feet[2], 2))
        if math.dist(center[:2], spawn[:2]) > 35 or abs(feet[2] - self.points[0][2]) > 12:
            raise AssertionError(f"PIE did not start on the entry foyer at the PlayerStart: {feet}, {spawn}")
        try:
            self.report["collision_route"] = collision_route(world, self.layout, pawn)
        except Exception:
            # Capture traversal evidence even if a room-door or floor trace fails.
            self.report["collision_route_error"] = traceback.format_exc()
        self.stage = "walking"
        self.index = 0
        self.length = 0.0
        self.horizontal = 0.0
        self.lowest = self.highest = feet[2]
        self.longest_step = 0.0
        self.begin_game = self.last_game = game_time
        self.previous = feet
        self.reach(feet, game_time)

    def reach(self, feet, game_time):
        self.report["reached"].append(dict(checkpoint=self.names[self.index], target_cm=rounded(self.points[self.index]),
                                           feet_cm=rounded(feet), seconds=round(game_time-self.begin_game, 3)))
        self.index += 1
        self.best = math.inf
        self.progress_time = time.monotonic()
        self.progress_game = game_time
        self.report["actual_route_length_m"] = round(self.length / 100, 3)
        self.report["next_checkpoint"] = self.names[self.index] if self.index < len(self.names) else None
        self.save()

    def walk(self):
        now = time.monotonic()
        game = u.GameplayStatics.get_time_seconds(self.world)
        if now - self.progress_time > 28 or game - self.progress_game > 8:
            raise AssertionError(f"No forward progress toward {self.names[self.index]}: {self.report.get('last_feet_cm')}")
        if game <= self.last_game:
            return
        center = position(self.pawn.get_actor_location())
        feet = (center[0], center[1], center[2] - self.half)
        step = math.dist(self.previous, feet)
        speed = self.pawn.character_movement.get_editor_property("max_walk_speed")
        if step > max(90.0, 2 * speed * (game - self.last_game) + 35.0):
            raise AssertionError(f"Discontinuous character movement: {self.previous} -> {feet}")
        self.length += step
        self.horizontal += math.dist(self.previous[:2], feet[:2])
        self.longest_step = max(self.longest_step, step)
        self.lowest, self.highest = min(self.lowest, feet[2]), max(self.highest, feet[2])
        previous = self.previous
        self.last_game, self.previous = game, feet
        camera = position(self.camera_manager.get_camera_location())
        if math.dist(camera,center)>100:
            assert not any(crosses_box(camera,center,box) for box in self.vent_bounds), ("Exhaust wall blocks player",center,camera)
            self.sight_samples += 1
        for label, (samples, floor_z) in self.centerline_cables.items():
            distance, surface, crossing = nearest_wire(samples, previous, feet)
            if distance <= self.wire_tolerance and abs(crossing[2] - floor_z) < self.half:
                assert self.pawn.character_movement.is_moving_on_ground() and abs(crossing[2] - floor_z) < 10, (
                    "Cable obstructs walk", label, crossing)
                best = self.crossed_cables.get(label)
                if best is None or distance < best["xy_distance_cm"]:
                    self.crossed_cables[label] = dict(xy_distance_cm=round(distance, 2), surface_cm=rounded(surface),
                                                       feet_cm=rounded(crossing))
        self.report.update(last_feet_cm=rounded(feet), min_foot_z_cm=round(self.lowest, 2),
                           max_foot_z_cm=round(self.highest, 2), largest_frame_displacement_cm=round(self.longest_step, 2),
                           actual_route_length_m=round(self.length / 100, 3),
                           actual_horizontal_length_m=round(self.horizontal / 100, 3))
        if getattr(self, "jump_begin", None) is not None:
            bay = self.layout["flood_bay"]
            nx,ny = bay["normal"]
            clearance = -sum((v-100*w)*n for v,w,n in zip(feet,bay["center"],(nx,ny)))
            self.jump_closest = min(self.jump_closest,clearance)
            self.jump_peak = max(self.jump_peak,feet[2])
            assert clearance > 0 and feet[2] > -5, ("Railing crossed", feet)
            self.pawn.add_movement_input(u.Vector(nx,ny,0),1)
            if game-self.jump_begin > .18:
                self.pawn.stop_jumping()
            if game-self.jump_begin > 1.8 and self.pawn.character_movement.is_moving_on_ground():
                assert self.jump_peak > 20 and self.jump_closest < 65, (self.jump_peak,self.jump_closest)
                self.report["overlook_jump"] = dict(landed_on_walkway=True, max_foot_z_cm=round(self.jump_peak,2),
                                                    closest_to_edge_cm=round(self.jump_closest,2))
                self.jump_begin = None
            return
        target = self.points[self.index]
        dx, dy = target[0] - feet[0], target[1] - feet[1]
        distance = math.hypot(dx, dy)
        if distance < self.best - 3:
            self.best, self.progress_time, self.progress_game = distance, now, game
        final = self.index == len(self.points) - 1
        xy_tolerance = 13 if final else 22
        z_tolerance = 12 if final else 30
        if distance <= xy_tolerance and abs(feet[2] - target[2]) <= z_tolerance:
            if final and not self.pawn.character_movement.is_moving_on_ground():
                return
            if self.names[self.index] == "OverlookJump":
                self.jump_begin, self.jump_peak, self.jump_closest = game, feet[2], math.inf
                self.pawn.jump()
            self.reach(feet, game)
            if final:
                self.report.update(exit_foot_z_cm=round(feet[2], 2), walk_seconds=round(game-self.begin_game, 3))
                if self.report["entry_foot_z_cm"] - self.lowest < 210 or feet[2] - self.lowest < 210:
                    raise AssertionError("The character did not descend and climb the full staircase level")
                assert self.crossed_cables.keys() == self.centerline_cables.keys(), (
                    "Missed centerline cable surfaces", self.centerline_cables.keys() - self.crossed_cables.keys())
                assert self.sight_samples > 0, "No active player camera sampled"
                self.report.update(walk_passed=True, cable_runs_walked=sorted(self.crossed_cables),
                                   grounded_cable_crossings=self.crossed_cables, clear_camera_samples=self.sight_samples,
                                   exhaust_actors_checked=len(self.vent_bounds))
                self.finish(self.report.get("collision_route_error"))
            return
        if distance > .01:
            direction = u.Vector(dx / distance, dy / distance, 0)
            self.pawn.add_movement_input(direction, min(1.0, max(.28, distance / 75)))

    def tick(self, _delta):
        if self.busy:
            return
        self.busy = True
        try:
            elapsed = time.monotonic() - self.started
            if elapsed > 300 or (self.stage != "walking" and elapsed > 120):
                raise TimeoutError(f"Timed out in {self.stage}")
            self.ticks += 1
            if self.stage == "waiting_for_editor" and self.ticks >= 12:
                self.stage = "waiting_for_possession"
                self.levels.editor_request_begin_play()
            elif self.stage == "waiting_for_possession":
                world = self.editor.get_game_world()
                if world and self.levels.is_in_play_in_editor():
                    pawn = u.GameplayStatics.get_player_pawn(world, 0)
                    game = u.GameplayStatics.get_time_seconds(world)
                    if pawn and game >= .25 and (not isinstance(pawn, u.Character) or
                                                  pawn.character_movement.is_moving_on_ground()):
                        self.start_walk(world, pawn, game)
            elif self.stage == "walking":
                if not self.levels.is_in_play_in_editor():
                    raise RuntimeError("PIE ended before the final route checkpoint")
                self.walk()
        except Exception:
            self.finish(traceback.format_exc())
        finally:
            self.busy = False

    def finish(self, error=None):
        self.report.update(passed=not error, error=error, elapsed_seconds=round(time.monotonic() - self.started, 2))
        self.stage = "failed" if error else "complete"
        self.save()
        if error:
            u.log_error(error)
        u.log("TRF_WALK_" + ("FAILED" if error else "PASSED"))
        if self.handle is not None:
            u.unregister_slate_post_tick_callback(self.handle)
            self.handle = None
        if self.isolated:
            if hasattr(self, "levels") and self.levels.is_in_play_in_editor():
                self.levels.editor_request_end_play()
            u.EditorPythonScripting.set_keep_python_script_alive(False)
            u.SystemLibrary.quit_editor()


if __name__ == "__main__":
    walk_test = WalkTest()
    try:
        walk_test.start()
    except Exception:
        walk_test.finish(traceback.format_exc())
