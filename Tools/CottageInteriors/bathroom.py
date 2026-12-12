"""Rosewater washroom. Author in centimetres looking along +Y at the front."""
from math import cos, pi, sin, tau

import craft as c


FRONT = (0, -1, 0)
ACROSS = (1, 0, 0)


def _mesh(name, rows, mat, closed=False):
    """Sweep closed sections. Close a hollow profile onto itself or cap both ends."""
    n, m = len(rows[0]), len(rows)
    assert all(len(row) == n for row in rows)
    faces = []
    for j in range(m if closed else m - 1):
        start, end = j * n, (j + 1) % m * n
        for i in range(n):
            k = (i + 1) % n
            faces.append((start + i, start + k, end + k, end + i))
    if not closed:
        faces.extend((tuple(reversed(range(n))), tuple(range(n * (m - 1), n * m))))
    return c.surface(name, [v for row in rows for v in row], faces, mat, smooth=True)


def _soft(v, p):
    if abs(v) < 1e-9:
        return 0.0
    return abs(v) ** p if v > 0 else -(abs(v) ** p)


def _profile(name, x, y, levels, mat='Ivory', p=1, n=40, closed=False):
    """Cross sections use height, half width, half depth and optional Y, X offsets."""
    unit = [(_soft(cos(i * tau / n), p), _soft(sin(i * tau / n), p)) for i in range(n)]
    rows = []
    for z, w, d, *shift in levels:
        dy, dx = (shift + [0, 0])[:2]
        rows.append([(x + dx + w * u, y + dy + d * v, z) for u, v in unit])
    return _mesh(name, rows, mat, closed)


def _button(name, loc, dims, mat, tilt=0, n=12):
    c.sphere(name, loc, dims, mat, rot=(0, tilt, 0), segments=n, rings=n // 2 + 1)


def _daisy(x, y, z, r, color='Ivory', eye='Brass', plane='front'):
    """Scalloped porcelain or stitched appliqué, domed towards the viewer."""
    def place(u, v, depth):
        if plane == 'top':
            return x + u, y + v, z + depth
        if plane == 'right':
            return x + depth, y + u, z + v
        if plane == 'left':
            return x - depth, y + u, z + v
        return x + u, y - depth, z + v

    steps = [tau * i / 30 for i in range(30)]
    rows = []
    for scale, h in [(.82, -.08), (1, .05), (.92, .16), (.46, .23)]:
        edge = [scale * r * (.82 + .18 * cos(a * 5 - pi / 2)) for a in steps]
        rows.append([place(rad * cos(a), rad * sin(a), h * r) for a, rad in zip(steps, edge)])
    _mesh('Five petal blossom', rows, color)
    dims = [.59 * r] * 3
    dims[{'front': 1, 'right': 0, 'left': 0, 'top': 2}[plane]] = .28 * r
    _button('Pollen', place(0, 0, .24 * r), dims, eye)


def _sprig(x, y, z, r, color='Ivory'):
    for side in (-1, 1):
        _button('Glazed leaf', (x + side * r * .91, y, z - .4 * r),
                (r * .9, r * .19, r * .38), 'Sage', -.51 * side)
    _daisy(x, y - .05 * r, z, r, color)


def _dial_ring(name, x, z, profile, mat, closed=True, n=56):
    rows = [[(x + rad * cos(tau * i / n), y, z + rad * sin(tau * i / n))
             for i in range(n)] for rad, y in profile]
    return _mesh(name, rows, mat, closed)


def _washer():
    c.begin('WashingMachine')
    # Four isolators, inset lower kickboard, and rolled enamel case.
    for x in (-35, 35):
        for y in (-22, 29):
            c.cylinder('Buffer', (x, y, 2.1), 4.7, 4.2, 'Iron', vertices=20, bevel=.85)
            c.cylinder('Levelling foot', (x, y, 3.7), 5.2, 1.8, 'Brass', vertices=20)
    c.box('Base casting', (0, 4, 7.6), (88, 70, 9), 'Ivory', 3.3)
    c.box('Base joint', (0, 4, 11.65), (87.8, 69.8, 1.7), 'Pink', .74)
    c.box('Powder coated cabinet', (0, 4, 58.1), (89, 71, 92.8), 'Ivory', 4.6)
    c.box('Fascia seam', (0, -28.85, 93.7), (87.7, 6, 20.5), 'Walnut', 2.95)
    c.box('Control fascia', (0, -29.95, 93.8), (88.2, 5.4, 19.8), 'Ivory', 2.64)
    c.box('Bullnose top', (0, 3, 106.8), (90.727, 73.5, 7.44), 'Ivory', 3.5)
    _profile('Inset top seam', 0, 3, [
        (110.44, 40.2, 31.1), (110.54, 40.3, 31.2),
        (110.57, 39.75, 30.65), (110.43, 39.5, 30.4)
    ], 'Pink', .19, closed=True)

    # Formed ribs on the side returns and a small rear service panel.
    for side in (-1, 1):
        for y, height in [(-12, 53), (3, 64), (18, 53)]:
            c.box('Pressed rib', (side * 43.05, y, 56), (4.35, 6.6, height), 'Ivory', 2.15)
    c.box('Service cover', (0, 38.8, 52), (68, 2.4, 66), 'Steel', 1.16)
    c.box('Cover inset', (0, 39.1, 52), (64, 2.2, 62), 'Ivory', 1)
    for x in (-26, -16):
        c.cylinder('Water connection', (x, 39.35, 92), 3.3, 2.2, 'Steel', FRONT, 18)
        c.cylinder('Inlet', (x, 40.25, 92), 1.94, 1.4, 'Iron', FRONT, 18)
    for z in (46, 50, 54, 58):
        c.box('Vent', (0, 40.12, z), (33, .7, 1.45), 'Steel', .34)

    # Entire front porthole is modelled in section, from rolled surround to domed lens.
    _dial_ring('Porthole shadow', 0, 48, [(30.8, -30.7), (30.7, -32.4),
                (29.8, -33.2), (26, -32.8), (25.8, -30.5)], 'Walnut')
    _dial_ring('Enamel surround', 0, 48, [(30.3, -31.45), (30.25, -33.5),
                (29.65, -35.3), (28.7, -36.85), (27.4, -37.7), (24.4, -38.15),
                (23.45, -37.95), (22.7, -36.8), (22.2, -31.2)], 'Pink')
    c.ring('Brass bezel', (0, -37.95, 48), 24.18, .43, 'Brass', FRONT, segments=64)
    _dial_ring('Bellows', 0, 48, [(23.4, -35.2), (22.9, -37.05), (22.24, -37.5),
                (21.4, -37.45), (20.5, -36.65), (19.6, -35.2), (19.6, -31.1),
                (22.8, -31.1)], 'Iron')
    c.ring('Gasket wire', (0, -36.59, 48), 20.52, .35, 'Steel', FRONT, segments=56)
    _dial_ring('Smoked sight glass', 0, 48, [(20.3, -31), (20.26, -34.7),
                (19.65, -35.63), (17, -36.95), (12.8, -38.35), (7, -39.32),
                (2.7, -39.62)], 'Glass', False)
    # Two curved catches on the lens follow the convex glass rather than a flat decal.
    for rad, y, a0, span, thick in [(16.9, -36.93, 1.8, .75, .72),
                                   (14.7, -37.68, 2.23, .29, .39), (18.01, -36.39, 4, 1.48, .37)]:
        c.pipe('Glint', [(rad * cos(a0 + span * i / 5), y, 48 + rad * sin(a0 + span * i / 5))
                         for i in range(6)], thick, 'Steel', steps=2, sides=6)
    rows = []
    for i in range(17):
        a = (i - 8) * .061
        s = .56 + .44 * sin(pi * i / 16) ** .42
        rows.append([((26.6 + dr * s) * cos(a), -36.7 - dy * s, 48 + (26.6 + dr * s) * sin(a))
                     for dr, dy in [(3.35, -2), (3.8, -.3), (3.26, 1.4), (2.2, 2.48),
                                    (-1.82, 2.9), (-2.76, 2.39), (-2.72, -.4), (-1.8, -1.4)]])
    _mesh('Crescent grip', rows, 'Ivory')
    for z in (35, 61):
        _button('Door fastener', (23.85, -37.65, z), (1.9, 1.55, 1.9), 'Brass')

    # Drawer, analog wash-cycle selector and three push keys.
    c.box('Drawer recess', (-26.3, -32.51, 93.6), (28.7, 1.5, 13.7), 'Walnut', .72)
    c.box('Soap drawer', (-26.3, -33.1, 93.9), (27.6, 3, 12.8), 'Pink', 1.48)
    c.box('Finger well', (-26.3, -34.51, 92.6), (21.2, 1.4, 4.6), 'Terracotta', .69)
    c.box('Drawer lip', (-26.3, -35, 94.7), (22.4, 3, 2.9), 'Pink', 1.4)
    c.box('Lip edge', (-26.3, -36.15, 94.3), (19.3, 1.15, 1), 'Brass', .46)
    c.cylinder('Selector escutcheon', (27.6, -32.83, 93.6), 6.4, 2.1, 'Brass', FRONT, 36, .7)
    c.cylinder('Blush dial', (27.6, -35.04, 93.6), 5.55, 5.4, 'Pink', FRONT, 36, 1.5)
    c.box('Indicator', (27.6, -37.65, 96.8), (1, .65, 3.45), 'Ivory', .32)
    for i in range(-4, 5):
        a = i * .57
        _button('Cycle mark', (27.6 + 7.92 * sin(a), -32.77, 93.6 + 7.87 * cos(a)),
                (.94, .6, 1.6 if i == 0 else 1.04), 'Brass', a, 8)
    for i, mat in enumerate(('Sage', 'Ivory', 'Pink')):
        x = -.4 + i * 5.55
        c.cylinder('Switch socket', (x, -32.72, 91.8), 2.23, 1.12, 'Brass', FRONT, 20)
        c.cylinder('Push button', (x, -33.65, 91.8), 1.79, 2, mat, FRONT, 20, .72)
        _button('Lamp', (x, -32.78, 96.4), (1.5, .7, 1.5), 'Turquoise' if i == 0 else 'Pink')
    c.box('Cleanout recess', (28.4, -31.49, 18.05), (20, 1.08, 11.2), 'Walnut', .53)
    c.box('Cleanout flap', (28.4, -31.7, 18.05), (19.1, 2.45, 10.7), 'Pink', 1.22)
    c.box('Latch', (28.4, -32.9, 21.55), (4.8, .9, 1.95), 'Ivory', .44)
    c.collision((0, 3.3, 55.25), (89, 72, 110.5))
    c.end()


def _toilet():
    c.begin('Toilet')
    # Low oval foot with an elongated rear neck under the cistern.
    _profile('Pedestal foot', 0, 2, [
        (0, 14.4, 26.1), (.28, 15.6, 27), (1.2, 16, 27.5),
        (3.2, 15.91, 27.47), (4, 15.25, 26.9), (4.4, 14, 26), (4.5, 12, 23)
    ], p=.71)
    _profile('Bell pedestal', 0, -7, [
        (3.8, 14.45, 17.7), (5, 14, 17), (8.3, 12.7, 15.45),
        (15, 11.1, 13.8), (20, 10.87, 13.2), (23, 12.5, 14)
    ], p=.86)
    _profile('Swan neck', 0, 14, [
        (4.1, 9, 12), (7.3, 8, 11), (14, 7.6, 12, -2),
        (21, 8.3, 12.6, -4), (27, 10.7, 12.8, -3), (32, 12, 12.4, 0),
        (37.3, 12.6, 10.3, 6), (42.1, 15.8, 10.3, 9)
    ], p=.82)
    for side in (-1, 1):
        c.cylinder('Bolt collar', (side * 10.55, 12.9, 4.48), 2.1, .65, 'Brass', vertices=20)
        _button('Bolt cap', (side * 10.55, 12.9, 4.92), (3.68, 3.68, 2.65), 'Ivory')

    # One continuous glazed surface descends from the lip to the bottom of the well.
    _profile('Porcelain pan', 0, -9.65, [
        (16.4, 6, 8), (17.88, 11.73, 13.8), (20, 14.5, 17.3),
        (23.6, 18, 20.9), (28, 20.64, 23.4), (32.5, 21.9, 24.95),
        (36, 22.22, 25.32), (36.4, 22.55, 25.59), (37, 22.64, 25.73),
        (38.6, 22.5, 25.5), (39.5, 21.82, 24.81), (39.8, 20.81, 23.9),
        (39.83, 17.45, 20.8), (39.46, 16.58, 19.9), (38.2, 16.04, 19.3),
        (36.47, 16.15, 19.44), (33, 15.8, 18.9), (30, 14.1, 16.4, .75),
        (27, 10.4, 12.7, 1.6), (24.8, 7.4, 9.3, 2.3), (21, 6, 7.6, 2.8),
        (20.65, 4.65, 6, 2.8)
    ], p=.967, n=56)
    _profile('Still water', 0, -7.9, [
        (26.4, 9.8, 12), (27.26, 11, 13.24), (27.34, 8.18, 10)
    ], 'Turquoise', n=44)
    _profile('Seat bumper', 0, -9.65, [
        (39.8, 20.7, 23.6), (40.61, 20.98, 24), (41.18, 20.68, 23.42),
        (41, 17.3, 20.2), (39.6, 17.56, 20.6)
    ], 'Pink', .965, 52, True)
    _profile('Open seat', 0, -9.65, [
        (40.57, 20.34, 23.5), (40.9, 21.42, 24.8), (41.64, 21.7, 25.12),
        (42.91, 21.49, 24.8), (43.72, 20.12, 23.57), (44, 18.36, 21.9),
        (43.85, 16.5, 20.34), (43.19, 15.34, 19.18), (42.25, 15, 18.8),
        (41.4, 15.43, 19.1), (40.75, 16.43, 19.88)
    ], 'Ivory', .965, 56, True)
    for x in (-7.5, 7.5):
        c.box('Hinge tab', (x, 12.04, 41.84), (5.4, 6.2, 2.6), 'Ivory', 1.25)
        c.cylinder('Seat hinge', (x, 13.43, 42.5), 1.67, 6, 'Brass', ACROSS, 20, .43)

    tank_y = 25
    _profile('Cistern', 0, tank_y, [
        (39.1, 15, 6.94), (39.7, 18.4, 8.08), (41.22, 20.45, 8.64),
        (45, 21.95, 9.03), (53, 23.53, 9.56), (64.8, 24.47, 9.86),
        (69, 24.48, 9.78), (70.5, 23.76, 9.48), (70.7, 22.25, 8.9)
    ], p=.44, n=48)
    _profile('Lid welt', 0, tank_y, [
        (69.4, 24, 9.52), (69.93, 25.07, 10.12), (70.96, 25.21, 10.18),
        (71.6, 24.57, 9.96)
    ], 'Pink', .41, 48)
    _profile('Cistern lid', 0, tank_y, [
        (70.67, 24.77, 9.98), (71.22, 25.87, 10.52), (72.62, 26.31, 10.75),
        (74.63, 26.12, 10.64), (76.05, 25.07, 10.12), (76.9, 22.71, 8.9),
        (77.2, 16.74, 6.1), (77.25, 9, 3)
    ], p=.42, n=48)
    c.cylinder('Handle mount', (-13.3, 15.2, 62.47), 3.21, 2.9, 'Brass', FRONT, 28, .75)
    c.cylinder('Handle pivot', (-13.3, 13.72, 62.47), 2.2, 2.41, 'Brass', FRONT, 24, .64)
    c.pipe('Flush lever', [(-13.3, 12.9, 62.47), (-17.4, 12.5, 62),
                            (-21.17, 12.52, 60.78)], .96, 'Brass')
    _button('Lever grip', (-20.31, 12.52, 61.06), (4.67, 2.65, 2.67), 'Brass', -.29)
    _sprig(0, 15.43, 56.7, 4.38, 'Pink')
    c.collision((0, -8.43, 21.65), (41.87, 49.95, 43.3))
    c.collision((0, 24.7, 58.45), (48.9, 19.96, 37.1))
    c.end()


def _faucet(y, z, s):
    """Matched gooseneck mixer and pair of clover-shaped tap heads."""
    def turned(label, x, offset, outline, color='Brass'):
        _profile(label, x * s, y + s * offset,
                 [(z + h * s, r * s, r * s) for h, r in outline], color, n=24)

    turned('Mixer stem', 0, 0, [(-.43, 3.45), (.44, 3.67), (1, 3.46), (1.2, 2.92),
                                (1.62, 2.65), (5, 2.61), (5.38, 2.94), (5.96, 2.88),
                                (6.21, 2.47), (6.3, 1.87)])
    path = [(0, y + s * offset, z + s * h)
            for offset, h in [(0, 5.92), (0, 10.77), (-.8, 13.84), (-3.58, 16.68),
                              (-7.41, 17.68), (-11.3, 16.68), (-14.01, 13.98), (-14.6, 11.22)]]
    c.pipe('Gooseneck', path, 2 * s, 'Brass', steps=4, sides=14)
    turned('Spout ferrule', 0, -14.6, [(9.8, 2.16), (9.96, 2.49), (10.55, 2.61),
                                        (11.69, 2.37), (11.9, 1.86)])
    c.cylinder('Aerator', (0, y - 14.6 * s, z + 9.8 * s), 1.54 * s, .28 * s,
               'Iron', vertices=18, bevel=.07 * s)
    for side in (-1, 1):
        x = 10.3 * side
        turned('Valve foot', x, 0, [(-.24, 3.31), (.61, 3.41), (1.06, 3.2), (1.3, 2.61),
                                     (2.5, 2.31), (3.46, 2.17), (3.65, 1.56), (6.23, 1.31)])
        center = (x * s, y, z + 6.2 * s)
        _button('Tap boss', center, tuple(3.86 * s for _ in range(3)), 'Brass')
        for a in (.41, .41 + pi / 2):
            axis = (cos(a), sin(a), 0)
            c.cylinder('Tap stem', center, .85 * s, 6.42 * s, 'Brass', axis, 12, .2 * s)
            for sign in (-1, 1):
                tip = tuple(center[i] + axis[i] * sign * 3.26 * s for i in range(3))
                _button('Tap grip', tip, (2.61 * s,) * 3, 'Brass', n=10)
        turned('Ceramic insert', x, 0, [(7.64, 1.02), (7.94, 1.13), (8.14, .93)],
               'Pink' if side < 0 else 'Turquoise')


def _basin():
    c.begin('Washbasin')
    # Wall-hung sink. The wide offset rear deck and bowl form a single casting.
    _profile('Drain pipe', 0, -3.5, [
        (.03, 1.8, 1.8), (.32, 2.45, 2.45), (1, 2.69, 2.69), (3, 2.62, 2.62),
        (3.17, 3.23, 3.23), (4.16, 3.23, 3.23), (4.47, 2.86, 2.86),
        (5.88, 2.86, 2.86), (6.67, 4.59, 4.59), (7.71, 4.72, 4.72)
    ], 'Brass', n=24)
    c.cylinder('Trap return', (0, 10.9, 2.29), 2.29, 28.8, 'Brass', FRONT, 24, .49)
    c.cylinder('Wall flange', (0, 26.21, 3.19), 3.19, 3.04, 'Brass', FRONT, 24, .65)
    _profile('Vanity bowl', 0, 0, [
        (6.16, 7, 6.2, -4.55), (6.67, 13.76, 11.43, -4.55),
        (7.3, 18.4, 15.7, -4.55), (8.54, 22, 21.61, -2.36), (8.9, 24.33, 25.1),
        (9.6, 25.8, 27.3), (10.68, 26.2, 27.9), (15.29, 26.35, 28.06),
        (16.31, 26.14, 27.87), (16.84, 25.55, 27.3), (17, 24.31, 26.08),
        (17, 21.96, 18.62, -5.03), (16.7, 21.11, 17.68, -5.29),
        (16.17, 20.53, 17.17, -5.37), (13.27, 19.54, 16.29, -5.24),
        (11.3, 17.86, 14.93, -4.85), (10.06, 14.22, 11.98, -4.33),
        (9.12, 7, 6.2, -3.73), (9, 3.7, 3.71, -3.5)
    ], p=.398, n=56)
    c.box('Rounded splashback', (0, 26.1, 18.42), (49.83, 3.66, 9), 'Ivory', 1.81)
    c.box('Mount', (0, 25, 11.1), (45.75, 5.68, 10.14), 'Ivory', 2.44)
    c.cylinder('Strainer', (0, -3.5, 9.13), 3.37, .41, 'Steel', vertices=32, bevel=.2)
    c.ring('Drain lip', (0, -3.5, 9.33), 3.05, .31, 'Brass', segments=28)
    for i in range(7):
        a = i * tau / 6
        r = 1.52 if i else 0
        c.cylinder('Drain hole', (r * cos(a), -3.5 + r * sin(a), 9.35), .38, .11,
                   'Iron', vertices=10, bevel=0)
    c.box('Overflow', (0, 11.42, 15.05), (6.09, .96, .94), 'Brass', .45)
    _faucet(18.4, 16.9, .545)
    _sprig(0, -28.05, 13.28, 3.06, 'Pink')
    for side in (-1, 1):
        for x, z, angle in [(5.14, 14, .55), (6.6, 12.05, -.27), (8.75, 13.83, -.7)]:
            _button('Leaf transfer', (x * side, -28, z), (3.46, .41, 1.46), 'Sage', angle * side)
    _profile('Scallop soap dish', -17.3, 17.58, [
        (16.93, 4.36, 2.27), (17.38, 5.78, 3.38), (18.32, 6.06, 3.61),
        (18.47, 5.54, 3.28), (17.82, 4.62, 2.63)
    ], 'Sage', .66, 24)
    c.box('Rose soap', (-17.11, 17.76, 18.75), (8.09, 4.49, 2.28), 'Pink', 1.13,
          rot=(0, 0, -.14))
    _daisy(-17.11, 17.74, 19.89, 1.49, 'Ivory', 'Pink', 'top')
    c.collision((0, 0, 13.48), (51.16, 54.4, 11.05))
    c.end()


def _bath():
    c.begin('Bathtub')

    def shell(name, profile, mat, closed=False):
        rows = []
        for w, d, z, curl in profile:
            row = []
            for i in range(72):
                a = tau * i / 72
                u, v = _soft(cos(a), .85), _soft(sin(a), .85)
                # Slipper end lifts toward the bather's shoulders, opposite the taps.
                row.append((w * u * (1 - .032 * v), d * v, z + curl * v * v * (1 - .29 * v)))
            rows.append(row)
        _mesh(name, rows, mat, closed)

    shell('Rose slipper bath', [
        (24, 43, 14.7, 0), (40, 65, 15.3, 0), (47, 75, 17.67, .17),
        (54, 83, 22.35, .74), (60, 90, 30.48, 1.68), (65, 96, 39.73, 3.1),
        (69.71, 101, 51.38, 4.32), (73.58, 107.1, 66.42, 5.96),
        (74.8, 108.73, 70.49, 6.6), (72, 106, 73, 6.8), (69.2, 104, 72, 6.8),
        (64.91, 98.36, 51, 3.76), (54, 85, 33, 1.12), (37, 63, 20.46, 0),
        (24, 43, 19.31, 0)
    ], 'Pink')
    shell('Ivory enamel lining', [
        (19, 37, 18, 0), (39, 67, 19.53, 0), (54, 85, 30.45, .88),
        (64, 97, 48.3, 3.57), (68.2, 102, 69.6, 6.7), (72.6, 106, 70.1, 6.7),
        (76.42, 111.75, 70.8, 6.9), (77.69, 113, 73.51, 6.9),
        (77.65, 112.97, 76.31, 6.9), (76, 111.42, 78.68, 6.9),
        (73.85, 109.19, 79.6, 6.9), (70.51, 105.96, 79.76, 6.9),
        (68.4, 103.8, 79.05, 6.9), (66.5, 101.92, 76.86, 6.9),
        (65.78, 101.04, 73.71, 6.9), (64.91, 99.49, 68.17, 6.3),
        (61.31, 94.7, 54, 4.1), (57.19, 89.48, 43.8, 2.36),
        (50.68, 80.74, 33.49, 1.06), (45, 73, 28.82, .27), (34, 64, 24.97, 0),
        (23, 45, 24.43, 0)
    ], 'Ivory')
    shell('Gilded rim fillet', [
        (74.09, 107.88, 68.64, 6.88), (74.92, 109.26, 69.04, 6.88),
        (75.38, 109.73, 70, 6.88), (75.23, 109.57, 70.91, 6.88),
        (73.57, 107.24, 71.27, 6.88)
    ], 'Brass', True)

    # Level water against the rising tub, with a raised meniscus and interrupted ripples.
    shell('Mint bathwater', [(62.78, 96.19, 55.7, 0), (63.87, 97.2, 57.68, 0),
          (60.3, 92, 57.24, 0), (53, 79, 57.18, 0), (31, 51, 57.14, 0)], 'Turquoise')
    for rx, ry, a0, arc, strength in [(11.7, 10.4, -.8, 4.52, .6), (19.3, 16.6, 1.24, 3.64, .5),
                                       (26.5, 24.1, 4.49, 2.19, .45), (36.6, 31.8, 3.17, 1.31, .43)]:
        dots = [(rx * cos(a), 52 + ry * sin(a), 57.3)
                for a in [a0 + arc * i / 11 for i in range(12)]]
        c.pipe('Ripple', dots, strength, 'Ivory', steps=2, sides=6)
    for side, phase, span in [(-1, 3.34, .83), (1, -.57, .65), (1, -1.31, .32)]:
        c.pipe('Water glint', [(56 * _soft(cos(a), .85), 86 * _soft(sin(a), .85), 57.31)
                               for a in [phase + span * i / 8 for i in range(9)]],
               .58 if side < 0 else .41, 'Ivory', steps=2, sides=6)
    for x, y, r in [(-28, 55, 5.9), (-36, 57, 4.27), (-34.4, 47, 3.21),
                    (-25.7, 62.3, 2.71), (-43, 58.9, 1.98), (37.3, -39, 3.11),
                    (31.5, -40, 5.33), (28.1, -45.7, 3.81), (39, -46.18, 1.97)]:
        _button('Soap sud', (x, y, 56.46), (2 * r, 2 * r, 1.82 * r), 'Ivory')

    # Cast brass feet tuck around the outside of the tub, on short splayed ankles.
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = 45.7 * sx, 68.8 * sy
            _profile('Ball and claw foot', x, y, [
                (0, 4.4, 4.4), (.72, 6.64, 6.59), (3.4, 8.3, 8.18),
                (6.92, 8.74, 8.53), (9.65, 7.93, 7.84), (11.66, 5.6, 5.6),
                (13.9, 5.25, 5.15, -1 * sy, -.55 * sx), (18.84, 7.8, 7.8, -3 * sy, -1.61 * sx),
                (22.7, 9.99, 10, -4.08 * sy, -3 * sx), (27.23, 11.13, 10.47, -5.16 * sy, -4 * sx),
                (31.27, 9.24, 9.9, -7.26 * sy, -6.71 * sx), (34, 5, 6, -9 * sy, -7 * sx)
            ], 'Brass', n=24)
            c.ring('Foot cuff', (x, y - sy, 13.6), 5.66, 1.19, 'Brass', segments=22)
            _button('Scroll', (x + 2.56 * sx, y + 1.64 * sy, 24.3), (9.72, 9.62, 9.7), 'Brass')
    _profile('Bridge ledge', 0, 90.16, [
        (70, 27, 10), (74.86, 33.67, 13.58), (80.68, 34.44, 14.33),
        (82.39, 32, 13.26), (82.75, 26, 10.83)
    ], 'Ivory', .75, 40)
    _faucet(89.41, 82.61, 1.74)
    # Relief follows the slope of the casting. The large petals sit proud of the glaze.
    for side in (-1, 1):
        for i in range(5):
            a = tau * i / 5 + .31
            x, z = 8.21 * cos(a), 49.1 + 8.21 * sin(a)
            y = side * (100.17 + (z - 49.1) * .41 - .005 * x * x)
            _button('Porcelain petal', (x, y, z), (13.11, 6.32, 9.04), 'Ivory', -a, 16)
        _button('Flower heart', (0, 102.04 * side, 49.1), (10.43, 7.11, 10.43), 'Brass', n=16)
        for sx in (-1, 1):
            for x, z, a in [(17.34, 45, .2), (21.2, 54.1, -.8), (28.68, 44.48, .46), (33.44, 53.1, -.76)]:
                w, d = 68.7 + .32 * (z - 49), 100.3 + .44 * (z - 49)
                y = side * d * (1 - (x / w) ** (2 / .85)) ** (.85 / 2)
                _button('Vine', (x * sx, y, z), (12.28, 5.11, 5.92), 'Sage', sx * a)
    c.collision((0, 0, 40), (137.3, 205.7, 80))
    c.end()


def _folded(x, y, base, w, d, h, mat, turn, trim='Ivory', embroidered=False):
    """Puffy folded terrycloth with a tucked-in flap and a meandering bound edge."""
    def point(u, v, t):
        q = u * w / 2
        b = v * d / 2 + h * .033 * sin(u * 5.3 + base * .22) * abs(v)
        sag = (.037 * cos(4.4 * v + 2.17 * u + base) + .019 * sin(u * 10.6 - v * 3.87))
        z = base + h * (.5 + t / 2 + sag * (.54 + t * .46))
        return x + q * cos(turn) - b * sin(turn), y + b * cos(turn) + q * sin(turn), z

    rows = []
    for edge, z in [(.81, -.98), (.91, -.97), (.964, -.83), (.994, -.56), (1, -.21),
                    (.994, .014), (1, .23), (.998, .5), (.975, .78), (.93, .94),
                    (.84, .99), (.68, 1), (.5, 1.02), (.3, 1.011)]:
        rows.append([point(edge * _soft(cos(a), .34), edge * _soft(sin(a), .34), z)
                     for a in (tau * i / 40 for i in range(40))])
    _mesh('Folded towel', rows, mat)
    for sign in (-1, 1):
        seam = [point(u, sign * v, z) for u, v, z in [
            (-.904, .86, .45), (-.78, .958, .2), (-.55, .991, .05), (-.3, 1, 0),
            (.03, 1, -.034), (.38, 1, -.02), (.68, .976, .02), (.814, .94, .15),
            (.87, .875, .38)]]
        c.pipe('Fold piping', seam, h * .033, trim, steps=2, sides=6)
    if not embroidered:
        return
    # Woven border set into the towel, scalloped along its loose edge.
    rows = []
    for i in range(49):
        u = (i / 24 - 1) * .91
        soft = (.9 - abs(u)) / .19
        slope = .22 * max(0, 1 - soft) ** 2
        edge = -.542 + .046 * cos(tau * i / 6)
        rows.append([point(u, v, t - slope) for v, t in
                     [(edge + .005, .95), (edge, 1.021), (edge + .026, 1.063),
                      (-.35, 1.069), (-.318, 1.02), (-.329, .96)]])
    _mesh('Picot trim', rows, 'Lace')
    for i in range(-3, 4):
        _daisy(*point(.226 * i, -.429, 1.071), h * .146, 'Ivory', 'Pink', 'top')


def _towels():
    c.begin('TowelStack')
    _folded(0, 0, 0, 43.5, 33, 8.41, 'Gingham', -.02, 'Ivory')
    _folded(-.75, -.33, 7.91, 40.75, 31.87, 8.28, 'Linen', .063, 'Pink')
    _folded(.32, .21, 15.86, 39.68, 31.21, 8.67, 'Gingham', -.051, 'Ivory', True)
    c.collision((0, 0, 12.3), (42.82, 32, 24.6))
    c.end()


def _rolled(x, y, z, r, length, mat, lean, sideways=False):
    """Spiral towel wound around a small central hollow, with a rounded exposed end."""
    def pos(q, b, h):
        if sideways:
            return x + q, y - h, z + b + lean * h
        return x + q + lean * h, y + b, z + h

    rows = []
    for i in range(81):
        a = (i / 80) * tau * 2.62 - .45
        rad = r * (.142 + .83 * i / 80)
        center = r * (.047 * cos(1.45 * a) - .022 * cos(3 * a) + .11 * (1 - i / 80))
        rows.append([pos((rad + w * r) * cos(a), (rad + w * r) * sin(a), h + center) for w, h in [
            (-.137, -length), (.137, -length), (.151, -.25 * r), (.143, -.105 * r),
            (.118, -.028 * r), (.056, .018 * r), (-.049, .02 * r),
            (-.109, -.024 * r), (-.145, -.136 * r)]])
    _mesh('Spiral towel', rows, mat)


def _soap_bottle(x, y, z, s, body, lid, handle=False, badge=True):
    """An offset screw top gives the large bottle its pouring shoulder."""
    def point(u, v, h):
        return x + u * s, y + v * s, z + h * s

    def section(name, levels, color, p=1, n=28):
        _profile(name, x, y, [(z + h * s, w * s, d * s, 0, dx * s)
                              for h, w, d, dx in levels], color, p, n)

    neck = -1.86 if handle else 0
    section('Soft moulded jug', [
        (0, 5.94, 5.16, 0), (.53, 7.19, 6.05, 0), (1.79, 7.92, 6.64, 0),
        (5, 8.1, 6.68, 0), (14, 7.97, 6.57, 0), (18, 7.42, 6.39, neck * .25),
        (22.84, 6.81, 6.11, neck * .71), (25.76, 6.33, 5.74, neck * .92),
        (27.51, 5.54, 5.16, neck), (28.56, 4.06, 4.02, neck),
        (29.48, 3.62, 3.64, neck), (31.05, 3.56, 3.59, neck)
    ], body, .71)
    section('Collar', [(29.72, 3.86, 3.87, neck), (30.4, 4.36, 4.36, neck),
                       (31, 4.25, 4.25, neck)], 'Brass', n=20)
    section('Cap', [(30.74, 4.37, 4.37, neck), (31.32, 4.69, 4.69, neck),
                    (35.06, 4.66, 4.66, neck), (35.68, 4.19, 4.19, neck),
                    (35.84, 3.43, 3.43, neck)], lid, n=24)
    if handle:
        grip = [point(*v) for v in [(3, .61, 25.3), (7.15, .6, 25.04), (11.34, .49, 22.67),
                                    (12.51, .17, 18.83), (12.83, -.02, 12.2),
                                    (11.46, -.14, 8.34), (7.11, -.02, 7.66)]]
        c.pipe('Open handgrip', grip, s * 1.77, body, steps=4, sides=12)
        for i in range(16):
            a = tau * i / 16
            _button('Cap fluting', point(neck + 4.57 * cos(a), 4.57 * sin(a), 33.19),
                    (.48 * s, .48 * s, 3.48 * s), lid, n=8)
    if badge:
        _button('Cameo', point(0, -6.06, 12.93), (12.83 * s, 2.38 * s, 15.89 * s),
                'Ivory', n=20)
        _daisy(*point(0, -7.05, 13.19), 4.67 * s, 'Pink' if body != 'Pink' else 'Sage')
    else:
        _daisy(*point(0, -6.51, 13.19), 4.67 * s, 'Ivory')


def _powder(x, y, z, s):
    levels = [
        [(0, 6.2), (.5, 7.1), (1.7, 7.7), (12.84, 7.7), (13.57, 7.61), (14.57, 7.15)],
        [(13.75, 7.16), (14.3, 7.82), (15.76, 7.91), (16.6, 7.42), (17.51, 5.45),
         (18.11, 2.71)],
        [(17.6, 1.31), (18.85, 1.52), (19.66, 2.32), (20.41, 2.31), (21, 1.65)]
    ]
    for item, color in zip(levels, ('Floral', 'Pink', 'Brass')):
        _profile('Powder jar', x, y, [(z + h * s, r * s, r * s) for h, r in item], color, n=28)
    c.ring('Jar rim', (x, y, z + s * 13.79), 7.56 * s, .41 * s, 'Brass', segments=28)


def _detergent():
    c.begin('DetergentSet')
    _profile('Bentwood tray', 0, 0, [
        (0, 23.3, 12.84), (.64, 25.33, 14.98), (1.51, 26.05, 15.18), (4.38, 26.5, 15.5),
        (5.46, 26.42, 15.4), (5.94, 25.88, 14.88), (5.84, 25.17, 14.14),
        (5.17, 24.85, 13.83), (3.53, 24.39, 13.44), (3.11, 23.95, 13.07),
        (3.03, 22.43, 11.82)
    ], 'Oak', .38)
    _profile('Liner', 0, 0, [(2.98, 23.8, 12.93), (3.26, 23.9, 12.92),
                              (3.41, 23.65, 12.73)], 'Lace', .37)
    for sign in (-1, 1):
        c.pipe('Tray handle', [(25.2 * sign, y, z) for y, z in [(-7.45, 5), (-6.98, 8.7),
                (-4.57, 9.83), (4.57, 9.83), (6.98, 8.7), (7.45, 5)]], .91, 'Walnut')
    _soap_bottle(-13.82, 2.89, 3.39, 1, 'Pink', 'Ivory', True)
    _soap_bottle(5.39, -5.15, 3.39, .711, 'Sage', 'Pink')
    _powder(15.76, 5.13, 3.39, .96)
    # Small bristle brush tucked into the front of the cleaning caddy.
    _profile('Scrub brush', 16.8, -6.51, [(3.32, 4.74, 2.41), (5.87, 4.38, 2.27)], 'Linen', .61, 24)
    _profile('Beech grip', 16.8, -6.51, [(5.66, 4.58, 2.51), (6.11, 4.88, 2.72),
            (7.12, 4.71, 2.61), (7.79, 3.61, 1.91)], 'Oak', .61, 24)
    c.pipe('Palm strap', [(x, -6.51, z) for x, z in [(13.32, 7.19), (14.81, 9.35),
            (18.72, 9.58), (20.24, 7.48)]], .76, 'Pink')
    c.collision((0, 0, 14), (49, 26.5, 28))
    c.end()


def _hamper():
    c.begin('LaundryHamper')
    # The flat horizontal weavers alternately pass in front of and behind each stake.
    count, courses, pitch = 28, 12, 3.33

    def basket(a, z, offset=0):
        r = 17.58 + z * .085 + offset
        return r * cos(a), r * 1.012 * sin(a), z

    _profile('Basket liner', 0, 0, [
        (0, 15.46, 15.5), (.82, 17.46, 17.5), (2.54, 17.65, 17.72),
        (43, 20.84, 21.22), (45, 20.98, 21.29), (45, 19.7, 20.1),
        (4.93, 16.52, 16.78), (3.14, 15, 15.4)
    ], 'Terracotta', n=56)
    for i in range(count):
        a = tau * i / count
        rows = []
        for j in range(courses + 2):
            z = 1.09 + j * pitch
            r = .61 * (-1) ** (i + j)
            rows.append([basket(a + angle, z, r + shift) for angle, shift in [
                (-.061, -.35), (.061, -.35), (.071, -.11), (.067, .24),
                (.047, .34), (-.047, .34), (-.067, .24), (-.071, -.11)]])
        _mesh('Upright wicker', rows, 'Pink')
    for j in range(courses):
        rows = []
        z = 1.09 + (j + 1) * pitch
        for i in range(4 * count):
            r = .57 * (-1) ** j * cos(i * pi / 4)
            a = i * tau / (4 * count)
            rows.append([basket(a, z + dz, r + shift) for shift, dz in [
                (-.43, -1.48), (.04, -1.56), (.33, -1.35), (.47, -.88),
                (.47, .93), (.36, 1.3), (.04, 1.55), (-.43, 1.42)]])
        _mesh('Interlaced weaver', rows, 'Pink', True)
    for z in (1.75, 43.34):
        c.ring('Bound rim', (0, 0, z), 17.58 + z * .085, 1.73, 'Pink',
               scale=(1, 1.012, 1), segments=56, sides=10)
    for side in (-1, 1):
        points = [(side * x, y, z) for x, y, z in [(18.47, -10, 37.18),
                  (20.81, -9.61, 43), (23.39, -6.7, 50.53), (24.32, 0, 53.86),
                  (23.39, 6.7, 50.53), (20.81, 9.61, 43), (18.47, 10, 37.18)]]
        c.pipe('Looped handle', points, 1.63, 'Pink', steps=5, sides=10)
        for sy in (-1, 1):
            _button('Woven lug', (side * 18.75, sy * 10, 38.47), (4.18, 4.19, 6.19), 'Pink')

    # Cloth cuff with a scalloped lace edge and a double-loop bow at the front.
    rows = []
    for i in range(144):
        a = tau * i / 144
        edge = 38.74 + .82 * cos(a * 18) + .56 * sin(a * 3)
        rows.append([basket(a, z, r) for z, r in [
            (39.64, .56), (edge, 1.05), (edge - .18, 1.63), (edge + .44, 1.98),
            (43.43, 1.89), (44.92, 1.17), (45.44, -.08), (45.07, -1.36),
            (43.27, -1.95), (39.82, -1.58)]])
    _mesh('Scalloped cuff', rows, 'Lace', True)
    for side in (-1, 1):
        c.pipe('Ribbon loop', [(x * side, y, z) for x, y, z in [
            (.04, -24, 41.26), (3.47, -24.37, 44.12), (6.37, -23.73, 44.68),
            (7.11, -23.19, 42.28), (5.31, -23.41, 40.9), (.12, -24, 41.17)
        ]], .86, 'Ivory', steps=4, sides=8)
        rows = []
        for x, y, z in [(.31, -24, 41.05), (1.91, -24.12, 38.21), (3.26, -23.54, 35.74),
                        (4.12, -22.11, 33.28), (5.36, -22.65, 31.51)]:
            rows.append([(x * side + u, y + v, z + u * .45 * side) for u, v in [
                (-.94, -.03), (-.82, -.33), (.79, -.38), (1, -.03), (.8, .36), (-.8, .36)]])
        _mesh('Ribbon tail', rows, 'Ivory')
    _button('Ribbon knot', (0, -24.45, 41.39), (3.38, 3.17, 3.82), 'Ivory')
    _daisy(0, -20.19, 23.5, 6.46, 'Ivory', 'Brass')
    for side in (-1, 1):
        for x, y, z, a in [(7.3, -18.69, 20, .28), (8.62, -18.56, 25.31, -.73)]:
            _button('Leaf', (side * x, y, z), (5.88, 2.42, 2.97), 'Sage', a * side)
    _profile('Linen under the rolls', 0, 0, [
        (3.01, 14, 14), (7.83, 16.62, 16.72), (24.8, 18.44, 18.69),
        (27.81, 17.41, 17.53), (29.74, 11.6, 11.82), (30.21, 6.54, 6.32)
    ], 'Linen', n=32)
    _rolled(-8.48, -5.87, 58.43, 8.79, 30.31, 'Linen', -.053)
    _rolled(8.6, -5.84, 53.75, 8.87, 26.31, 'Gingham', .046)
    _rolled(-.61, 8.42, 62.39, 9.17, 36.8, 'Gingham', -.057)
    c.collision((0, 0, 26.4), (40.9, 41.1, 52.8))
    c.end()


def _ivy(x, y, z):
    _profile('Planter', x, y, [
        (z, 7.87, 7.87), (z + .75, 8.93, 8.93), (z + 3.64, 10.42, 10.42),
        (z + 10.45, 11.63, 11.63), (z + 11.08, 12.17, 12.17),
        (z + 12.54, 12.11, 12.11), (z + 13.07, 11.59, 11.59),
        (z + 12.98, 10.37, 10.37), (z + 11.33, 10, 10)
    ], 'Ivory', n=32)
    c.cylinder('Soil', (x, y, z + 11.7), 10.23, 1.12, 'Walnut', vertices=28)
    _sprig(x, y - 10.99, z + 6.54, 3.91, 'Pink')
    for i in range(13):
        a = tau * i / 13
        r = 9.4 + 2.86 * sin(3.22 * i)
        h = 15.89 + 1.37 * sin(4.72 * i)
        c.sphere('Ivy canopy', (x + r * cos(a), y + r * sin(a), z + h),
                 (15.46, 8.72, 4.69), 'Sage', rot=(.36 * cos(i), .5, a), segments=12, rings=7)
    for i in range(5):
        a = tau * i / 5
        c.sphere('New leaf', (x + 5.61 * cos(a), y + 5.61 * sin(a), z + 19.22),
                 (13.18, 7.89, 4.94), 'Sage', rot=(.28, -.64, a), segments=12, rings=7)
    for side in (-1, 1):
        trail = [(x, y - 4, z + 16.7)]
        for i in range(7 if side < 0 else 5):
            trail.append((x + side * (13.16 + 2.58 * sin(2.24 * i)), y - 11.1 - min(i, 2) * 5,
                          z + 15.41 - 5.64 * i))
        c.pipe('Ivy stem', trail, .57, 'Sage', steps=3)
        for i, (u, v, h) in enumerate(trail[1:]):
            spread = side * (-1) ** i
            c.sphere('Trailing leaf', (u + spread * 2.18, v - .34, h - 2.01),
                     (9, 3.58, 5.49), 'Sage', rot=(.54, .78 * spread, .29), segments=12, rings=7)


def _shelf():
    c.begin('LaundryShelf')
    # Before fitting the full bounds, allow 96.4 cm between the inner gables
    # and 115.2 cm below the first shelf.
    # A 90.727 x 79.51 x 110.522 cm washer can slide straight in at floor level.
    for side in (-1, 1):
        for x, w, h in [(66.82, 4.55, 153.7), (50.11, 3.82, 117.8)]:
            c.box('Side stile', (side * x, 0, h / 2), (w, 87.8, h), 'Oak', 1.8)
            c.box('Rounded nosing', (side * x, -41.82, h / 2), (w + .48, 6.55, h), 'Oak', 2.02)
        c.box('Rear stile panel', (58.3 * side, -14.45, 59.2), (13.36, 3.2, 115.63), 'Walnut', 1.2)
        for z in (5.96, 35.49, 62.71, 90.61):
            c.box('Cubbies', (58.27 * side, 0, z), (14.17, 89.22, 4), 'Oak', 1.83)
        for z in (7, 149.5):
            c.box('Side rail', (68.57 * side, 0, z), (2.65, 81.9, 8.3), 'Oak', 1.26)
        c.box('Side insert', (68.54 * side, 0, 78.63), (1.95, 68.65, 122.6), 'Oak', .91)
        _daisy(69.42 * side, 0, 119.8, 7.9, 'Ivory', 'Brass', 'right' if side > 0 else 'left')
        c.box('Pullout', (58.26 * side, -30.67, 20.65), (12.08, 25.98, 24.1), 'Pink', 1.26)
        c.box('Drawer panel', (58.26 * side, -43.35, 20.65), (8.93, 1.62, 20.65), 'Pink', .77)
        _button('Brass knob', (58.26 * side, -45.1, 23.35), (4.31, 4.31, 4.31), 'Brass')
        z = (37.49 if side > 0 else 64.71) + 4.45
        mat = 'Gingham' if side > 0 else 'Linen'
        _rolled(58.26 * side, -43.6, z, 5.26, 20, mat, .002, True)
        _rolled(58.26 * side, -43.6, z + 9.73, 5.26, 20, 'Gingham', -.02, True)
        _powder(58.27 * side, -36.1, 37.43 if side < 0 else 64.65, .741)
        _soap_bottle(58.27 * side, -37, 92.55, .584, 'Sage' if side > 0 else 'Pink', 'Ivory', badge=False)
        c.collision((58.85 * side, 0, 76.98), (21.3, 89.16, 153.96))

    c.box('Lower shelf', (0, -.63, 118.29), (133.88, 89.46, 6.18), 'Oak', 2.46)
    c.box('Shelf bullnose', (0, -43, 118.05), (134.61, 6.18, 5.3), 'Oak', 2.55)
    c.box('Alcove rear', (0, 42.27, 76.76), (128.8, 3.26, 153.52), 'Oak', 1.54)
    for i in range(8):
        c.box('Backboard', (-56 + i * 16, 43.27, 80.66), (15.88, 2.47, 144.2), 'Oak', 1.19)
    c.box('Cornice support', (0, .39, 153.41), (136.9, 89.68, 4.42), 'Walnut', 2.09)
    c.box('Cornice', (0, -.12, 156.92), (140, 92, 8.19), 'Oak', 4)

    # A shallow arch emphasises the separate linen compartment above the appliance.
    trim = []
    for i in range(25):
        t = (i - 12) / 12
        h = 151.86 - 6.74 * t ** 4
        trim.append([(t * 65.5, y, z) for y, z in [
            (-38.9, 154), (-44.77, 154), (-44.77, h + 1.42), (-44.27, h + .43),
            (-43.13, h), (-40.1, h), (-39.13, h + .41), (-38.9, h + 1.6)]])
    _mesh('Arched valance', trim, 'Oak')
    for i, fabric in enumerate(('Gingham', 'Linen', 'Gingham')):
        _folded(-25 + cos(i * 3), -19.93, 121.24 + i * 8.09,
                39.82, 38.26, 8.51, fabric, .036 * (-1) ** i)
    _soap_bottle(12.15, -31.01, 121.32, .79, 'Pink', 'Ivory', True)
    _soap_bottle(32.1, -29.47, 121.32, .697, 'Ivory', 'Pink')
    _powder(49.56, -31.38, 121.32, .86)
    _ivy(-44.9, -29.63, 161)
    c.collision((0, 0, 118.29), (96.4, 89.52, 6.18))
    c.collision((0, 0, 156.31), (139.52, 91.7, 9.31))
    c.end()


def build():
    _washer()
    _shelf()
    _hamper()
    _toilet()
    _bath()
    _basin()
    _towels()
    _detergent()
