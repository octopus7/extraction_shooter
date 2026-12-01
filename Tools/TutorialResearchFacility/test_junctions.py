"""Check the two exposed facility joints against the authored mesh and collision bounds."""
import json
import math
import unittest

from assemble_layout import Facility, SOURCE, compile_layout, extraction_hall
from generate_variant import generate_variant


def placed_box(row, bounds, origin, forward):
    """Project an authored box onto the longitudinal and transverse axes of a joint."""
    x, y, z = row["location_m"]
    a = math.radians(row["yaw"])
    c, s = round(math.cos(a)), round(math.sin(a))
    dx, dy = forward
    points = [(x - origin[0] + i*c - j*s, y - origin[1] + i*s + j*c)
              for i in (bounds[0], bounds[3]) for j in (bounds[1], bounds[4])]
    along = [px*dx + py*dy for px, py in points]
    across = [py*dx - px*dy for px, py in points]
    return min(along), max(along), min(across), max(across), z + bounds[2], z + bounds[5]


class FacilityJunctions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        spec = json.loads((SOURCE / "tutorial.json").read_text(encoding="utf-8-sig"))
        cls.layouts = {"tutorial": compile_layout(spec)}
        # Both the lab glazing and excavation entrance face all four directions across these layouts.
        for seed in (0, 1, 3, 5):
            cls.layouts[seed] = compile_layout(generate_variant(spec, seed))
        cls.assets = {}
        for family in ("Architecture", "GlassLab", "Excavation"):
            manifest = json.loads((SOURCE / family / "manifest.json").read_text(encoding="utf-8-sig"))
            cls.assets.update((item["key"], item) for item in manifest["assets"])

    def test_world_space_training_placements_stay_on_the_canonical_floor_plan(self):
        self.assertIn("manual_gate", self.layouts["tutorial"]["training"])
        for seed, layout in self.layouts.items():
            if seed != "tutorial":
                self.assertIsNone(layout["training"], seed)

    def test_lab_glass_starts_at_room_face_and_uses_contiguous_panels(self):
        for seed, layout in self.layouts.items():
            with self.subTest(seed=seed):
                lab = [r for r in layout["meshes"] if r["group"] == "Lab"]
                door = next(r for r in lab if r["key"] == "DoorBay4")
                into = next(d["into"] for d in layout["doorways"] if d["room"] == "Lab")
                origin = door["location_m"]
                concrete = placed_box(door, self.assets["DoorBay4"]["bounds_m"], origin, into)
                panels = sorted(placed_box(r, self.assets["GlassWall2"]["bounds_m"], origin, into)
                                for r in lab if r["key"] == "GlassWall2" and (r["yaw"] - door["yaw"]) % 180 == 90)
                self.assertTrue(panels)
                end = concrete[1]
                for panel in panels:
                    self.assertAlmostEqual(panel[0], end, msg="Overlapping or separated glass wall sockets")
                    end = panel[1]

    def test_earth_meets_the_concrete_sill_across_the_exit(self):
        for seed, layout in self.layouts.items():
            with self.subTest(seed=seed):
                exit_stair = layout["stairs"][-1]
                axes = exit_stair["low"], exit_stair["outward"]
                hall = next(r for r in layout["meshes"] if r["key"] == "ExcavationHall")
                earth = placed_box(hall, self.assets[hall["key"]]["collision"][0]["bounds_m"], *axes)
                tiles = [placed_box(r, self.assets["Floor2"]["bounds_m"], *axes)
                         for r in layout["meshes"] if r["group"] == "Exit" and r["key"] == "Floor2"]
                paving_edge = max(tile[1] for tile in tiles)
                self.assertAlmostEqual(earth[5], max(tile[5] for tile in tiles))
                caps = []
                for r in layout["meshes"]:
                    if r["group"] != "Shell" or r["key"] not in ("Wall1", "Wall2", "CornerIn", "CornerOut"):
                        continue
                    for lo, hi in self.assets[r["key"]]["collision_boxes"]:
                        box = placed_box(r, lo + hi, *axes)
                        if abs(box[5] - earth[5]) < 1e-6 and box[0] <= paving_edge < box[1]:
                            caps.append(box)
                for offset in (-1.9, -1.4, -.7, 0, .7, 1.4, 1.9):
                    with self.subTest(offset=offset):
                        sill_edge = max(box[1] for box in caps if box[2] <= offset <= box[3])
                        self.assertAlmostEqual(earth[0], sill_edge, msg="Earth overlaps or falls short of the concrete cap")

    def test_excavation_reserves_its_far_edge_after_seating_on_the_sill(self):
        for forward, occupied in (((1, 0), (22, 0)), ((-1, 0), (-24, 0)),
                                  ((0, 1), (0, 22)), ((0, -1), (0, -24))):
            with self.subTest(forward=forward):
                stair = {"outward": forward, "low": (0, 0), "rise_m": 2.4}
                with self.assertRaisesRegex(ValueError, "overlaps"):
                    extraction_hall(Facility(), stair, {occupied})


if __name__ == "__main__":
    unittest.main()
