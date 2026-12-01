"""Walk the tutorial route using the possessed project character in UE 5.7 PIE.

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
from assemble_layout import SOURCE, compile_layout
from verify_level import MAP, collision_route, read, route_points

REPORT = HERE.parents[1] / "TunaSweeper/Saved/TRFWork/play.json"


def position(vector):
    return (vector.x, vector.y, vector.z)


def rounded(point):
    return [round(value, 2) for value in point]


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
        assert len(self.names) == len(self.points)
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
        self.last_game, self.previous = game, feet
        self.report.update(last_feet_cm=rounded(feet), min_foot_z_cm=round(self.lowest, 2),
                           max_foot_z_cm=round(self.highest, 2), largest_frame_displacement_cm=round(self.longest_step, 2),
                           actual_route_length_m=round(self.length / 100, 3),
                           actual_horizontal_length_m=round(self.horizontal / 100, 3))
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
            self.reach(feet, game)
            if final:
                self.report.update(exit_foot_z_cm=round(feet[2], 2), walk_seconds=round(game-self.begin_game, 3))
                if self.report["entry_foot_z_cm"] - self.lowest < 210 or feet[2] - self.lowest < 210:
                    raise AssertionError("The character did not descend and climb the full staircase level")
                self.report["walk_passed"] = True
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
                    raise RuntimeError("PIE ended before arrival at the exit foyer")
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
