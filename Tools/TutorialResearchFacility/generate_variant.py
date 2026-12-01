"""Generate a seeded 2 m-grid layout using the tutorial's furnished room templates.

Run with --seed 42 --output variant.json, then pass that spec to assemble_layout.py.
The entrance and exit use the same stair, landing and raised foyer as the tutorial.
"""
import argparse
from copy import deepcopy
import json
from pathlib import Path
import random
from tempfile import NamedTemporaryFile

from assemble_layout import CARDINALS, SOURCE, add, cells, compile_layout, direction, turn


def rectangle(corner, along, length, across, depth):
    end = add(corner, along, length)
    points = (corner, end, add(corner, across, depth), add(end, across, depth))
    xs, ys = zip(*points)
    return [min(xs), min(ys), max(xs), max(ys)]


def place_room(template, original_normal, normal, bounds):
    """Rotate the authored entrance, wall fixtures and furniture together."""
    turns = (CARDINALS.index(normal) - CARDINALS.index(original_normal)) % 4
    x0, y0, x1, y1 = template["bounds"]
    width, depth = x1 - x0, y1 - y0

    def rotate_point(x, y):
        return ((x, y), (depth - y, x), (width - x, depth - y), (y, width - x))[turns]

    def pose(x, y, z, yaw):
        px, py = rotate_point(x, y)
        return [round(px, 6), round(py, 6), z, (yaw + turns * 90) % 360]

    room = deepcopy(template)
    room["bounds"] = bounds
    room["props"] = [[key, *pose(*transform)] for key, *transform in template["props"]]
    room["fixtures"] = [pose(*fixture) for fixture in template["fixtures"]]
    if "walk_checks" in room:
        room["walk_checks"] = [[label, *rotate_point(x, y)] for label, x, y in template["walk_checks"]]
    # Desktop items already use the desk's local coordinates. The partition's
    # tangent rotates with its inward normal, preserving the authored door offset.
    return room


def candidate(template, normals, rng, parallel_rooms=False):
    rooms = template["rooms"]
    run_count = 2 * len(rooms) - 1
    if parallel_rooms:
        # Distinct forward runs occupy disjoint longitudinal bands. This always
        # leaves room around both stair approaches and every transverse connector.
        hosts = list(range(0, run_count, 2))
    else:
        run_count += rng.choice((0, 2))
        hosts = rng.sample(range(run_count), len(rooms))
    rng.shuffle(hosts)
    hosts = dict(zip(hosts, rooms))
    forward = rng.choice(CARDINALS)
    side = turn(forward)
    spine = [[0, 0]]
    placed = {}
    for index in range(run_count):
        travel = forward if index % 2 == 0 else rng.choice((side, (-side[0], -side[1])))
        start = spine[-1]
        if index not in hosts:
            length = rng.randrange(6, 16, 2)
        else:
            room = hosts[index]
            original = normals[room["name"]]
            x0, y0, x1, y1 = room["bounds"]
            frontage, depth = (y1 - y0, x1 - x0) if original[0] else (x1 - x0, y1 - y0)
            before, after = rng.randrange(4, 12, 2), rng.randrange(4, 12, 2)
            length = before + frontage + after
            left = turn(travel)
            normal = rng.choice((left, (-left[0], -left[1])))
            near = add(add(start, travel, before), normal, 2)
            bounds = rectangle(near, travel, frontage, normal, depth)
            placed[room["name"]] = place_room(room, original, normal, bounds)
        spine.append(list(add(start, travel, length)))
    variant = deepcopy(template)
    # Training encounters use world-space positions authored for the canonical floor plan.
    variant.pop("training", None)
    variant["spine"] = spine
    variant["rooms"] = [placed[r["name"]] for r in rooms]
    return variant


def rooms_clear_of_stairs(spec):
    # The compiler partitions rooms from Hall. A room beside a stairwell or
    # its raised foyer would otherwise have a shared edge without a partition.
    spine = spec["spine"]
    protected = set()
    for tip, adjacent in ((spine[0], spine[1]), (spine[-1], spine[-2])):
        outward = direction(adjacent, tip)
        across = turn(outward)
        corner = add(tip, across, -2)
        for tile in cells(rectangle(corner, outward, 10, across, 4)):
            protected.add(tile)
            protected.update(add(tile, step, 2) for step in CARDINALS)
    return all(cells(room["bounds"]).isdisjoint(protected) for room in spec["rooms"])


def generate_variant(template, seed):
    original = compile_layout(template)
    normals = {door["room"]: tuple(door["into"]) for door in original["doorways"]}
    rng = random.Random(str(seed))
    for _ in range(12):
        spec = candidate(template, normals, rng)
        if rooms_clear_of_stairs(spec):
            try:
                compile_layout(spec)
            except ValueError:
                # Two nearby bends can send a candidate room into another bay.
                continue
            return spec
    spec = candidate(template, normals, rng, parallel_rooms=True)
    compile_layout(spec)
    return spec


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seed", type=int, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    source = SOURCE / "tutorial.json"
    output = args.output.resolve()
    if output == source.resolve() or (output.exists() and output.samefile(source)):
        parser.error("Choose a variant output path distinct from the tutorial template.")
    spec = generate_variant(json.loads(source.read_text(encoding="utf-8-sig")), args.seed)
    output.parent.mkdir(parents=True, exist_ok=True)
    temp = NamedTemporaryFile(mode="w", encoding="utf-8", dir=output.parent, delete=False)
    pending = Path(temp.name)
    try:
        with temp:
            json.dump(spec, temp, indent=2, ensure_ascii=False)
            temp.write("\n")
        pending.replace(output)
    finally:
        pending.unlink(missing_ok=True)
    print(f"Seed {args.seed}: {len(spec['rooms'])} rooms, {len(spec['spine'])-1} corridor runs -> {output}")


if __name__ == "__main__":
    main()
