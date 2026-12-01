"""Compile a grid-aligned modular research facility to editable mesh placements.

Coordinates are metres in Unreal world axes (+X north, +Y east), with a floor
datum at Z=0. Doors and corners reserve their own spans before straight walls
are selected. The editor and Blender consume the same transforms.
"""
import argparse
from collections import Counter
import json
import math
from pathlib import Path


SOURCE = Path(__file__).resolve().parents[2] / "TunaSweeper/SourceArt/Environment/TutorialResearchFacility"
FAMILIES = ("Architecture", "Furnishings", "Access", "FenceKit", "GlassLab", "FloodKit",
            "UpperWall", "Ventilation", "FloorServices", "LabFloor", "CorridorFloor", "FloorHardware",
            "ServerPower", "ClinicalWork", "OfficeClutter", "ControlDisplays", "OperatorConsole", "CommandJib",
            "Excavation", "OpenPanel")
FLOOR_MODULES = {"Floor2", "CorridorSlab2", "LabTileFloor2", "ClinicTileFloor2"}
CABLE_MODULES = {"FloorCableRun", "FloorCableSlack", "FloorCableElbow"}
NONBLOCKING = CABLE_MODULES | {"FloodWater2", "FloorHatch", "LinearDrain2", "PaperSpill", "ShiftFolder"}
WALL_THICKNESS_M = 0.2
CARDINALS = ((1, 0), (0, 1), (-1, 0), (0, -1))
QUADRANTS = ((1, 1), (-1, 1), (-1, -1), (1, -1))


def add(p, v, n=1):
    return p[0] + v[0] * n, p[1] + v[1] * n


def turn(v):
    return -v[1], v[0]


def direction(a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    if bool(dx) == bool(dy):
        raise ValueError(f"Expected a nonzero cardinal span, got {a} to {b}")
    return (int(math.copysign(1, dx)), 0) if dx else (0, int(math.copysign(1, dy)))


def orientation(v):
    return CARDINALS.index(v) * 90


def edge(a, b):
    return tuple(sorted((a, b)))


def local_xy(xy, yaw, along, across):
    a = math.radians(yaw)
    return (round(xy[0] + along * math.cos(a) - across * math.sin(a), 5),
            round(xy[1] + along * math.sin(a) + across * math.cos(a), 5))


def cells(bounds):
    x0, y0, x1, y1 = bounds
    if x1 <= x0 or y1 <= y0 or any(type(v) is not int or v % 2 for v in bounds):
        raise ValueError(f"Bounds must enclose complete 2 m floor tiles: {bounds}")
    return {(x, y) for x in range(x0, x1, 2) for y in range(y0, y1, 2)}


def unit_zones(tiles):
    return {(x + dx, y + dy): zone for (x, y), zone in tiles.items()
            for dx in (0, 1) for dy in (0, 1)}


def perimeter(zones):
    outline = {}
    for x, y in zones:
        for n, a, b in (
            ((1, 0), (x + 1, y), (x + 1, y + 1)), ((-1, 0), (x, y), (x, y + 1)),
            ((0, 1), (x, y + 1), (x + 1, y + 1)), ((0, -1), (x, y), (x + 1, y)),
        ):
            if add((x, y), n) not in zones:
                outline[edge(a, b)] = n
    return outline


def straight_walls(edge_specs):
    """Cover collinear one-metre edges that share an outward normal and base height."""
    remaining = dict(edge_specs)
    for first in sorted(edge_specs):
        if first not in remaining:
            continue
        normal, base = spec = remaining[first]
        tangent = (normal[1], -normal[0])
        start = min(first, key=lambda p: p[0] * tangent[0] + p[1] * tangent[1])
        while remaining.get(edge(add(start, tangent, -1), start)) == spec:
            start = add(start, tangent, -1)
        while remaining.get(edge(start, add(start, tangent))) == spec:
            end = add(start, tangent)
            second = edge(end, add(end, tangent))
            length = 2 if remaining.get(second) == spec else 1
            del remaining[edge(start, end)]
            if length == 2:
                del remaining[second]
            yield start, tangent, length, base
            start = add(start, tangent, length)


class Facility:
    def __init__(self):
        self.meshes = []
        self.lights = []
        self.doorways = []
        self.shells = []
        self.count = Counter()
        self.wall_positions = []

    def mesh(self, key, xy, z, yaw, group):
        self.count[group, key] += 1
        row = dict(label=f"{group}_{key}_{self.count[group, key]:03d}", key=key,
                   location_m=[*xy, z], yaw=yaw % 360, group=group)
        self.meshes.append(row)
        return row

    def light(self, xy, z, group, warm=False, power=1150, radius=5.5):
        self.lights.append(dict(xyz=[*xy, z], group=group, warm=warm, lumens=power, radius_m=radius))

    def fixture(self, xy, z, yaw, group, warm=False, pool=None):
        self.mesh("WallLamp", xy, z, yaw, group)
        if pool:
            # Aim below the fixture, just into the circulation space.
            kelvin, power, throw, across = {
                "turn": (3950, 1280, 4.4, 1.65), "hall": (4800, 980, 4.1, 1.35),
                "reader": (3550, 890, 3.8, 1.15), "overlook": (5600, 1050, 4.3, 1.25)
            }[pool]
            self.lights.append(dict(xyz=[*local_xy(xy,yaw,0,-.23), z-.11], group=group,
                                    target=[*local_xy(xy,yaw,.28, -across), 0], kelvin=kelvin,
                                    lumens=power, radius_m=throw, pool=pool, warm=warm))
        else:
            self.light(local_xy(xy, yaw, 0, -0.68), z - 0.16, group, warm)

    def shell(self, tiles, exits, height=0, group="Shell", floor_modules=None):
        zones = unit_zones(tiles)
        for (x, y), zone in sorted(tiles.items()):
            if not zone.endswith("Foundation") and zone != "FloodBay":
                key = (floor_modules or {}).get(zone, "Floor2")
                # Quarter turns vary the surface grain while preserving both joint grids.
                yaw = 90 * ((x // 2 + 2 * (y // 2)) % 4) if key in ("CorridorSlab2", "LabTileFloor2") else 0
                self.mesh(key, (x + 1, y + 1), height, yaw, zone)
        outside = perimeter(zones)
        left = set(outside)
        def wall_base(edge_key):
            a, b = edge_key
            mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            inside = tuple(map(math.floor, add(mid, outside[edge_key], -0.4)))
            return height - 0.6 if zones[inside].endswith(("Stairwell", "Foundation")) else height

        def reserve(a, b):
            k = edge(a, b)
            if k not in left:
                raise ValueError(f"Conflicting wall sockets in {group}: {k}")
            left.remove(k)

        # One occupied quadrant = concave interior faces. Three = a projecting
        # corner around a missing quadrant. Each endpoint is one metre away.
        corners = {}
        for x, y in sorted({v for e in outside for v in e}):
            quads = [((x - int(sx < 0), y - int(sy < 0)) in zones) for sx, sy in QUADRANTS]
            total = sum(quads)
            if total == 2 and quads[0] == quads[2]:
                raise ValueError(f"Diagonal-only junction at {(x, y)}")
            if total not in (1, 3):
                continue
            i = quads.index(total == 1)
            corners[x, y] = (total, i)

        # A mixed-height re-entrant corner cannot use a single L-shaped mesh.
        # Butt its orthogonal straight walls together. The 20 cm end offset is
        # recovered at the outer face of the next convex elbow on the same run.
        straight_corners = set()
        for p, (total, i) in corners.items():
            rays = (CARDINALS[i], turn(CARDINALS[i]))
            bases = [wall_base(edge(p, add(p, r))) for r in rays]
            if total != 3 or bases[0] == bases[1]:
                continue
            for base, ray in sorted(zip(bases, rays), key=lambda pair: pair[0]):
                q = add(p, ray)
                length = 1
                while q not in corners:
                    following = add(q, ray)
                    k = edge(q, following)
                    if k not in left or wall_base(k) != base:
                        break
                    q = following
                    length += 1
                if q not in corners or corners[q][0] != 1 or q in straight_corners:
                    continue
                n = outside[edge(p, add(p, ray))]
                t = (n[1], -n[0])
                start = add(p if t == ray else q, ray, WALL_THICKNESS_M)
                for j in range(length):
                    reserve(add(p, ray, j), add(p, ray, j + 1))
                for j in range(0, length, 2):
                    size = min(2, length - j)
                    self.mesh(f"Wall{size}", add(start, t, j), base, orientation(t), group)
                straight_corners.update((p, q))
                break

        for (x, y), (total, i) in corners.items():
            if (x, y) in straight_corners:
                continue
            v = CARDINALS[i]
            for ray in (v, turn(v)):
                reserve((x, y), add((x, y), ray))
            base = wall_base(edge((x, y), add((x, y), v)))
            self.mesh("CornerIn" if total == 1 else "CornerOut", (x, y), base, i * 90, group)
        for mid, normal in exits:
            t = turn(normal)
            for j in (-1, 0):
                a, b = add(mid, t, j), add(mid, t, j + 1)
                if outside.get(edge(a, b)) != normal:
                    raise ValueError(f"Portal is not on a perimeter facing {normal}: {mid}")
                reserve(a, b)

        for p, t, length, base in straight_walls({k: (outside[k], wall_base(k)) for k in left}):
            yaw = orientation(t)
            self.mesh(f"Wall{length}", p, base, yaw, group)
            centre = add(p, t, length / 2)
            front = local_xy(centre, yaw, 0, -0.5)
            if length == 2 and zones.get(tuple(map(math.floor, front))) == "Hall":
                self.wall_positions.append((centre, yaw))
        self.shells.append(dict(group=group, floor_tiles=len(tiles), perimeter_m=len(outside),
                                open_widths_m=[2] * len(exits)))

    def partition(self, room, zones, room_names=()):
        name = room["name"]
        room_outline = perimeter({p: g for p, g in zones.items() if g == name})
        seam = {}
        shared = {}
        for k, room_out in room_outline.items():
            a, b = k
            mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            neighbour = zones.get(tuple(map(math.floor, add(mid, room_out, 0.5))))
            if neighbour == "Hall":
                seam[k] = (-room_out[0], -room_out[1])
            elif neighbour in room_names and name < neighbour:
                # The first room owns the shared partition even when the input room order changes.
                shared.setdefault(neighbour, {})[k] = (room_out, 0)
        for neighbour in sorted(shared):
            for p, tangent, length, base in straight_walls(shared[neighbour]):
                self.mesh(f"Wall{length}", p, base, orientation(tangent), name)
        if not seam or len(set(seam.values())) != 1:
            raise ValueError(f"{name} must meet the hallway on one straight side")
        n = next(iter(seam.values()))
        t = (n[1], -n[0])
        yaw = orientation(t)
        start = min((v for k in seam for v in k), key=lambda p: p[0] * t[0] + p[1] * t[1])
        offset = room["door_offset"]
        if not isinstance(offset, int) or not 0 <= offset <= len(seam) - 4:
            raise ValueError(f"No space for 4 m door bay in {name}")
        j = 0
        while j < len(seam):
            p = add(start, t, j)
            if j == offset:
                length, key = 4, "DoorBay4"
            else:
                available = offset - j if j < offset else len(seam) - j
                length = min(2, available)
                key = room.get("window_module", "Window2") if length == 2 and room["windows"] else f"Wall{length}"
            for d in range(length):
                if edge(add(p, t, d), add(p, t, d + 1)) not in seam:
                    raise ValueError(f"Discontinuous shared wall in {name}")
            self.mesh(key, p, 0, yaw, name)
            if key == "DoorBay4":
                centre = add(p, t, 2)
                self.mesh("SecurityDoor", local_xy(p, yaw, 1.02, 0.09), 0.015, yaw + 90, name)
                self.mesh("CardReader", local_xy(p, yaw, 3.48, -0.01), 1.19, yaw, name)
                self.fixture(local_xy(centre, yaw, 0, -0.012), 2.7, yaw, name, pool="reader")
                self.doorways.append(dict(room=name, centre=centre, into=n, width_m=2, height_m=2.4))
            j += length

    def stair(self, low, outward, group, opens_into_hall=False):
        yaw = orientation(outward)
        trans = lambda along, across=0: local_xy(low, yaw, along, across)
        threshold = tuple(map(int, trans(6)))
        floor_points = [trans(6, -2), trans(10, 2)]
        x, y = zip(*floor_points)
        bounds = tuple(map(int, (min(x), min(y), max(x), max(y))))
        portals = [(threshold, (-outward[0], -outward[1]))]
        if opens_into_hall:
            portals.append((trans(10), outward))
        self.shell({c: group for c in cells(bounds)}, portals, 2.4, group)
        self.mesh("SteelStairs", low, 0, yaw, group)
        self.mesh("StairDoorFrame", threshold, 2.4, yaw, group)
        self.mesh("StairDoorLeaf", trans(6, -0.90), 2.40, yaw - 90, group)
        # Two retaining panels meet the underside of the raised foyer floor.
        for across in (2, 0):
            self.mesh("Wall2", trans(6, across), 2.4 - 0.13 - 3.0, yaw - 90, group)
        if opens_into_hall:
            self.fixture(trans(8, 1.985), 4.77, yaw, group, True)
        else:
            self.fixture(trans(9.985), 4.77, yaw - 90, group, True)
        self.light(trans(3.5), 3.6, group, False, 950, 4)
        return dict(group=group, low=low, outward=outward, threshold=threshold, foyer=trans(8),
                    rise_m=2.4, run_m=4, landing_m=2)

    def dress(self, room, zones, room_names):
        name = room["name"]
        x0, y0, x1, y1 = room["bounds"]
        desk = None
        for key, x, y, z, yaw in room["props"]:
            if key == "CommanderJibSeat":
                # Older saved layout specs locate the freestanding chair 1.30 m inside the rear wall.
                x, y = local_xy((x, y), yaw, 0, -1.30)
                key, yaw = "CommanderJibWallMount", yaw + 90
            xy = (x0 + x, y0 + y)
            if key == "OpenPowerPanel":
                # Partition thickness falls into this room when the adjacent room owns the wall.
                neighbour = zones.get(tuple(map(math.floor, local_xy(xy, yaw, 0, .5))))
                inset = WALL_THICKNESS_M if neighbour in room_names and neighbour < name else 0
                xy = local_xy(xy, yaw, 0, -inset - .001)
            row = self.mesh(key, xy, z, yaw, name)
            if key == "CommanderJibWallMount":
                self.wall_jib(row)
            elif key == "LabDesk":
                desk = row
            elif key == "MonitorWall":
                # The display bank casts a soft pool along its plinth and the front aisle.
                for lateral in (-1.6, 1.6):
                    pos = local_xy(row["location_m"][:2], yaw, lateral, -.72)
                    self.light(pos, z + 1.55, name, power=430, radius=3.5)
                    self.lights[-1]["rgb"] = [.40, .78, .94]
        for key, dx, dy, z, angle in room.get("desktop", []):
            if desk is None:
                raise ValueError(f"{name} has desk props without a desk")
            self.mesh(key, local_xy(desk["location_m"][:2], desk["yaw"], dx, dy),
                      z + desk["location_m"][2], desk["yaw"] + angle, name)
        for x, y, z, yaw in room["fixtures"]:
            self.fixture((x0 + x, y0 + y), z, yaw, name, warm=True)
            if "fixture_rgb" in room:
                self.meshes[-1]["lamp_rgb"] = room["fixture_rgb"]
                self.lights[-1].update(rgb=room["fixture_rgb"], lumens=1550, radius_m=4.6)
        self.light(((x0 + x1) / 2, (y0 + y1) / 2), 2.8, name, "fixture_rgb" not in room, 1450, 6)

    def wall_jib(self, mount):
        rig = json.loads((SOURCE / "CommandJib/manifest.json").read_text(encoding="utf-8-sig"))["rig"]
        px, py, pz = rig["pivot_m"]
        length, drop = rig["arm_length_m"], rig["half_travel_m"]
        yaw = mount["yaw"]
        x, y, z = mount["location_m"]
        group = mount["group"]
        shoulder = local_xy((x, y), yaw, px, py)
        wrist = local_xy(shoulder, yaw, math.sqrt(length**2 - drop**2), 0)
        arm = self.mesh("CommanderJibArm", shoulder, z + pz, yaw, group)
        arm["pitch"] = -math.degrees(math.asin(drop / length))
        seat = self.mesh("CommanderJibSeat", wrist, z + pz - drop, yaw, group)
        for part in (mount, arm, seat):
            part["jib_actor"] = mount["label"]

    def hall_lamps(self, spine):
        used = set()
        for a, b in zip(spine, spine[1:]):
            t = direction(a, b)
            length = int(math.dist(a, b))
            for i in range(2, length, 5):
                target = add(a, t, i)
                choices = [(math.dist(xy, target), xy, yaw) for xy, yaw in self.wall_positions
                           if xy not in used and all(math.dist(xy, old) > 3.9 for old in used)]
                if not choices:
                    continue
                dist, xy, yaw = min(choices)
                if dist < 4.8:
                    at_turn = any(math.dist(xy, bend) < 3.4 for bend in spine[1:-1])
                    self.fixture(local_xy(xy, yaw, 0, -0.012), 2.55, yaw, "Hall",
                                 pool="turn" if at_turn else "hall")
                    used.add(xy)


def flood_site(tiles, preferred):
    """Find a 6 x 6 m recess touching only one straight, six-metre hallway edge."""
    options = []
    for x, y in (p for p in tiles if tiles[p] == "Hall"):
        for normal in CARDINALS:
            tangent = (normal[1], -normal[0])
            near = add((x + 1, y + 1), normal)
            origin = add(near, tangent, -1)
            samples = [add(add(near, tangent, s), normal, d) for s in (0, 2, 4) for d in (1, 3, 5)]
            patch = {(a - 1, b - 1) for a, b in samples}
            if patch.intersection(tiles):
                continue
            facing = {add((x, y), tangent, s) for s in (0, 2, 4)}
            neighbours = {add(p, n, 2) for p in patch for n in CARDINALS}
            # Also keep the outside corner posts clear of diagonal attachments.
            diagonal = {add(add(p, (1, 0), dx), (0, 1), dy) for p in patch for dx in (-2,2) for dy in (-2,2)}
            allowed = facing | {add((x,y), tangent, s) for s in (-2,6)}
            if neighbours.intersection(tiles) != facing or any(tiles.get(p) != "Hall" for p in facing) or (diagonal.intersection(tiles) - allowed):
                continue
            mid = add(origin, tangent, 3)
            options.append((math.dist(mid, preferred), origin, tangent, normal, patch))
    if not options:
        raise ValueError("No clear hallway frontage for the flooded service bay")
    return min(options, key=lambda row: row[:4])[1:]


def furnish_flood(kit, site):
    origin, tangent, normal, patch = site
    yaw = orientation(tangent)
    def spot(along, across):
        return add(add(origin, tangent, along), normal, across)
    first = len(kit.meshes)
    kit.shell(dict.fromkeys(patch, "LowerFloor"), [], -3, "LowerFloor")
    # Lower the retaining-wall caps under the walkway tile to avoid coplanar faces.
    for row in kit.meshes[first:]:
        x,y,_ = row["location_m"]
        on_rim = (x-origin[0])*normal[0] + (y-origin[1])*normal[1] == 0
        if on_rim and (row["key"].startswith("Corner") or
                       row["key"].startswith("Wall") and row["yaw"] % 180 == yaw % 180):
            row["location_m"][2] -= .008
    for x, y in sorted(patch):
        kit.mesh("FloodWater2", (x + 1, y + 1), -2.52, 0, "LowerFloor")
    for s in (0, 2, 4):
        kit.mesh("FloodGuardrail2", spot(s, 0), 0, yaw, "Overlook")
    kit.mesh("FloodTarpPallet", spot(2.0, 2.55), -3, yaw + 7, "LowerFloor")
    kit.mesh("FloodValvePipe", spot(3.8, 5.25), -3, yaw, "LowerFloor")
    kit.mesh("FloodPump", spot(4.82, 2.22), -3, yaw + 90, "LowerFloor")
    for s in (1,5):
        kit.fixture(spot(s, 5.98), -.82, yaw, "LowerFloor")
    kit.fixture(spot(.015, 1.55), .95, yaw+90, "Overlook", pool="overlook")
    return dict(center=spot(3, 0), normal=normal, tangent=tangent, length_m=6,
                floor_z_m=-3, water_z_m=-2.52)


def corridor_cover(kit, spine):
    used = []
    for i, (a, b) in enumerate(zip(spine, spine[1:])):
        mid = tuple((v+w)/2 for v,w in zip(a,b))
        options = []
        for wall, yaw in kit.wall_positions:
            pos = local_xy(wall, yaw, 0, -.66)
            if math.dist(mid, pos) > 3.4 or any(math.dist(pos,p) < 5 for p in used):
                continue
            if any(math.dist(pos,p) < 2.25 for p in spine):
                continue
            if any(math.dist(pos,d["centre"]) < 2.65 for d in kit.doorways):
                continue
            options.append((math.dist(mid,pos),pos,yaw))
        if options:
            _,pos,yaw = min(options)
            kit.mesh("MaintenanceCart" if i % 2 == 0 else "SupplyStillage", pos, 0, yaw, "HallCover")
            used.append(pos)
            if math.dist(a,b) >= 10 and i % 2 == 0:
                # Set a low supply box beside selected carts on the same wall.
                for wall, facing in kit.wall_positions:
                    side = local_xy(wall, facing, 0, -.61)
                    if facing != yaw or abs(math.dist(side,pos)-2) > .06:
                        continue
                    if any(math.dist(side,p) < 2.25 for p in spine) or any(math.dist(side,d["centre"]) < 2.65 for d in kit.doorways):
                        continue
                    kit.mesh("MaterialsBox", side, 0, yaw, "HallCover")
                    used.append(side)
                    break


def rear_wall_services(kit):
    # In the north-up game camera an outward +X normal puts the visible face to the south.
    bases = {tuple(r["location_m"][:2]) for r in kit.meshes if r["group"] == "Shell" and
             r["key"] == "Wall2" and r["yaw"] == 270 and r["location_m"][2] == 0}
    runs = []
    for x,y in sorted(bases,reverse=True):
        if (x,y+2) in bases:
            continue
        run = []
        while (x,y) in bases:
            run.append((x,y))
            y -= 2
        if len(run) >= 2:
            runs.append(run)
    used = []
    for run in sorted(runs, key=lambda r:(min(len(r),3),r[0][0]),reverse=True):
        if any(math.dist(run[0],p)<8 for p in used):
            continue
        x,y=run[0]
        length=min(len(run),3)
        for xy in run[:length]:
            kit.mesh("WallRiser2",xy,3,270,"Exhaust")
        kit.mesh("ExhaustFan",(x-.01,y-1.15),3.54,270,"Exhaust")
        for index in range(1,length):
            kit.mesh("ExhaustDuct2",(x-.01,y-2*index),3.54,270,"Exhaust")
        used.append(run[0])
        if len(used)==2:
            break


def floor_services(kit, spine, drain_centres=()):
    cover = [r["location_m"][:2] for r in kit.meshes if r["group"]=="HallCover"]
    pipes, cables = [], []
    for i,(a,b) in enumerate(zip(spine,spine[1:])):
        t = direction(a,b)
        if i % 2 == 0 and len(cables)<3:
            xy=add(a,t,2.5)
            if all(math.dist(xy,p)>1.9 for p in cover):
                # Install from alternate sides; the leads approach the crossing at a shallow angle.
                for distance in range(2, int(math.dist(a,b)) - 1, 2):
                    crossing = add(a,t,distance + .5)
                    if any(math.dist(crossing,p)<2.7 for p in drain_centres) or any(math.dist(crossing,p)<=1.9 for p in cover):
                        continue
                    angle = 7 if len(cables) % 2 == 0 else 170
                    kit.mesh("FloorCableRun",crossing,0,orientation(turn(t)) + angle, "FloorService")
                    cables.append(crossing)
                    break
        if len(pipes)>=2 or i%2!=1:
            continue
        mid=add(a,t,math.dist(a,b)/2)
        options=[]
        for w,yaw in kit.wall_positions:
            pos=local_xy(w,yaw,0,-.58)
            if math.dist(mid,pos)>6 or any(math.dist(pos,p)<2.7 for p in cover+list(spine)+pipes+cables):
                continue
            if any(math.dist(pos,d["centre"])<2.9 for d in kit.doorways):
                continue
            options.append((math.dist(pos,mid),pos,yaw))
        if options:
            _,pos,yaw=min(options)
            kit.mesh("GasPipeBarrier",pos,0,yaw,"FloorService")
            pipes.append(pos)
    if not pipes:
        # New rooms may occupy both sides of a preferred corridor segment.
        avoid = cover + cables + list(spine) + [d["centre"] for d in kit.doorways]
        free = []
        for wall, yaw in kit.wall_positions:
            pos = local_xy(wall, yaw, 0, -.58)
            clearance = min(math.dist(pos, other) for other in avoid)
            if clearance >= 2.9:
                free.append((clearance, pos, yaw))
        if free:
            _, pos, yaw = max(free)
            kit.mesh("GasPipeBarrier", pos, 0, yaw, "FloorService")


def floor_hardware(kit, hall, spine, bay, drain_centres, tiled_rooms):
    for xy in drain_centres:
        kit.mesh("LinearDrain2", xy, 0, orientation(bay["tangent"]), "Overlook")

    excluded = [(p["location_m"][:2], 2.35) for p in kit.meshes
                if p["group"] in ("HallCover", "FloorService") or p["key"] == "LinearDrain2"]
    # Use slab centres to keep access covers clear of the expansion joints.
    centres = [(x + 1, y + 1) for x, y in hall]

    def hatch(near, axis):
        choices = [p for p in centres if math.dist(p, near) <= 2 and
                   all(math.dist(p, existing) >= clearance for existing, clearance in excluded)]
        if not choices:
            return
        pos = min(choices, key=lambda p: (math.dist(p, near), p))
        kit.mesh("FloorHatch", pos, 0, orientation(axis), "Hall")
        excluded.append((pos, 5))

    for door in kit.doorways:
        if door["room"] in tiled_rooms:
            hatch(add(door["centre"], door["into"], -1.2), turn(door["into"]))
    for i in range(1, len(spine) - 1, 4):
        hatch(spine[i], direction(spine[i], spine[i + 1]))


def wall_side_cable(kit, hall):
    occupied = [row["location_m"][:2] for row in kit.meshes
                if row["group"] in ("FloorService", "HallCover") or row["key"] in ("FloorHatch", "LinearDrain2")]
    occupied.extend(door["centre"] for door in kit.doorways)
    candidates = []
    for wall, yaw in kit.wall_positions:
        pos = local_xy(wall, yaw, 0, -.84)
        corners = [local_xy(pos, yaw, x, y) for x in (-1.5, 1.5) for y in (-.67, .67)]
        if not all((2*math.floor(x/2), 2*math.floor(y/2)) in hall for x, y in corners):
            continue
        clearance = min((math.dist(pos, other) for other in occupied), default=math.inf)
        if clearance >= 3.05:
            candidates.append((clearance, pos, yaw))
    if candidates:
        _, pos, yaw = max(candidates)
        kit.mesh("FloorCableSlack", pos, 0, yaw, "FloorService")


def extraction_hall(kit, stair, occupied):
    yaw = orientation(stair["outward"])
    # The foundation cap forms a walkable sill outside the foyer floor's last grid edge.
    center = local_xy(stair["low"], yaw, 16 + WALL_THICKNESS_M, 0)
    ground = stair["rise_m"]

    def place(x, y):
        return local_xy(center, yaw, x, y)

    corners = [place(x, y) for x in (-6, 6) for y in (-8, 8)]
    xs, ys = zip(*corners)
    footprint = cells((2 * math.floor(min(xs) / 2), 2 * math.floor(min(ys) / 2),
                       2 * math.ceil(max(xs) / 2), 2 * math.ceil(max(ys) / 2)))
    if footprint.intersection(occupied):
        raise ValueError("The exit excavation overlaps another part of the research facility")
    kit.mesh("ExcavationHall", center, ground, yaw, "ExtractionHall")
    # The timbers retain the cuts around the edges, leaving the entire center clear.
    for x, y, angle in ((2.5, -7.12, 180), (-1.3, -7.03, 180), (5.16, 3.35, -90),
                        (5.14, -.55, -90), (-2.15, 7.08, 0)):
        kit.mesh("ShoringBay", place(x, y), ground, yaw + angle, "ExtractionHall")
    kit.lights.append(dict(xyz=[*place(-1.8, -2.2), ground + 8.5], target=[*center, ground],
                           group="ExtractionHall", pool="daylight", warm=False, kelvin=5400,
                           lumens=11500, radius_m=18, inner_deg=10, outer_deg=43, source_radius_m=.82))
    for x, y in ((2.2, -4.4), (-2.25, 4.3)):
        kit.light(place(x, y), ground+3.65, "ExtractionHall", power=1400, radius=10)
        kit.lights[-1]["rgb"] = [.67, .82, 1.0]
    return dict(center_m=[*center, ground], entrance_m=[*place(-6, 0), ground], corners_m=corners,
                blueprint="/Game/Interaction/BP_ExtractionPoint", target_level="BunkerMap")


def compile_layout(spec):
    spine = [tuple(p) for p in spec["spine"]]
    if len(spine) < 2 or any(any(type(v) is not int or v % 2 for v in p) for p in spine):
        raise ValueError("The route requires at least two points on the 2 m grid")
    hall = set()
    for a, b in zip(spine, spine[1:]):
        t = direction(a, b)
        w = turn(t)
        corners = [add(p, w, k) for p in (a, b) for k in (-2, 2)]
        xs, ys = zip(*corners)
        hall.update(cells((min(xs), min(ys), max(xs), max(ys))))
    for x, y in spine[1:-1]:
        hall.update(cells((x - 2, y - 2, x + 2, y + 2)))
    tiles = dict.fromkeys(hall, "Hall")
    for room in spec["rooms"]:
        patch = cells(room["bounds"])
        if patch.intersection(tiles):
            raise ValueError(f"Overlapping floor in {room['name']}")
        tiles.update(dict.fromkeys(patch, room["name"]))
    outward = [direction(spine[1], spine[0]), direction(spine[-2], spine[-1])]
    mouths = list(zip((spine[0], spine[-1]), outward))
    for (p, n), group in zip(mouths, ("Entry", "Exit")):
        for low, high, label in ((0, 6, group + "Stairwell"), (6, 10, group + "Foundation")):
            corners = [add(add(p, n, d), turn(n), c) for d in (low, high) for c in (-2, 2)]
            xs, ys = zip(*corners)
            patch = cells((min(xs), min(ys), max(xs), max(ys)))
            if patch.intersection(tiles):
                raise ValueError(f"Stairwell overlaps an occupied tile at {p}")
            tiles.update(dict.fromkeys(patch, label))
    site = None
    if spec.get("service_bay"):
        site = flood_site(tiles, spec.get("overlook_near", spine[len(spine)//2]))
        tiles.update(dict.fromkeys(site[-1], "FloodBay"))
    kit = Facility()
    floor_modules = {room["name"]: room["floor_module"] for room in spec["rooms"] if "floor_module" in room}
    floor_modules["Hall"] = spec.get("hall_floor", "Floor2")
    if set(floor_modules.values()) - FLOOR_MODULES:
        raise ValueError(f"Unsupported walkable floor module in {floor_modules}")
    kit.shell(tiles, [], floor_modules=floor_modules)
    zones = unit_zones(tiles)
    room_names = {room["name"] for room in spec["rooms"]}
    for room in spec["rooms"]:
        kit.partition(room, zones, room_names)
        kit.dress(room, zones, room_names)
    bay = furnish_flood(kit, site) if site else None
    # The same reserved spans govern the three grates and the nearby cable crossings.
    drains = [add(add(bay["center"], bay["tangent"], d), bay["normal"], -.34)
              for d in (-2, 0, 2)] if bay and spec.get("floor_hardware") else []
    if spec.get("corridor_cover"):
        corridor_cover(kit, spine)
    if spec.get("mechanical_services"):
        rear_wall_services(kit)
        floor_services(kit, spine, drains)
    if spec.get("floor_hardware"):
        tiled_rooms = {name for name, key in floor_modules.items() if key == "LabTileFloor2"}
        floor_hardware(kit, hall, spine, bay, drains, tiled_rooms)
    if spec.get("mechanical_services"):
        wall_side_cable(kit, hall)
    kit.hall_lamps(spine)
    has_hall = bool(spec.get("extraction_hall"))
    stairs = [kit.stair(p, n, group, has_hall and group == "Exit")
              for (p, n), group in zip(mouths, ("Entry", "Exit"))]
    extraction = extraction_hall(kit, stairs[-1], tiles) if has_hall else None
    training = spec.get("training")
    if training and not extraction:
        raise ValueError("A training course requires the extraction hall")
    return dict(units="metres", axes="+X north, +Y east, +Z up", spine=spine, stairs=stairs, flood_bay=bay, extraction=extraction, training=training,
                rooms=spec["rooms"], doorways=kit.doorways, shells=kit.shells, meshes=kit.meshes,
                lights=kit.lights, spawn_m=[*stairs[0]["foyer"], 3.34], spawn_yaw=orientation(direction(spine[0], spine[1])))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("spec", type=Path, nargs="?", default=SOURCE / "tutorial.json")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = compile_layout(json.loads(args.spec.read_text(encoding="utf-8")))
    args.output.write_text(json.dumps(result, separators=(",", ":")), encoding="utf-8")
    print(f"{len(result['meshes'])} placements, {len(result['doorways'])} room doors, {len(result['stairs'])} stairs")
