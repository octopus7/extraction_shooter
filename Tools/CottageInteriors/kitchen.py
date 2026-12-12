"""Country kitchen collection. Centimetres, front -Y, floor at Z=0."""
from math import atan2, cos, sin, pi, sqrt

import craft as c


# Profiles are drawn from the back of the piece towards the viewer. A common
# curve language keeps the face frames, door seals and enamel trim related.
def _at(origin, x, y, z, axis):
    dx, dy, dz = {'top': (x, y, z), 'front': (x, -z, y), 'back': (-x, z, y),
                  'right': (z, x, y), 'left': (-z, -x, y)}[axis]
    return origin[0] + dx, origin[1] + dy, origin[2] + dz


def _skin(name, rows, mat, loop=False):
    n = len(rows[0])
    points = [p for row in rows for p in row]
    faces = []
    for j in range(len(rows) if loop else len(rows) - 1):
        a, b = j * n, ((j + 1) % len(rows)) * n
        for k in range(n):
            k1 = (k + 1) % n
            faces.append((a + k, a + k1, b + k1, b + k))
    if not loop:
        last = len(points) - n
        faces.extend([tuple(reversed(range(n))), tuple(range(last, last + n))])
    return c.surface(name, points, faces, mat, smooth=True)


def _outline(w, h, r, steps=6):
    a, b = w * .5, h * .5
    r = min(r, a - .02, b - .02)
    return [(sx * (a - r) + r * cos(t), sy * (b - r) + r * sin(t))
            for corner, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1)))
            for i in range(steps + 1) for t in [(corner + i / steps) * pi / 2]]


def _loft(name, loc, profile, mat, axis='top', loop=False, steps=6):
    rows = []
    for w, h, r, z, *offset in profile:
        dx, dy = offset or (0, 0)
        rows.append([_at(loc, x + dx, y + dy, z, axis) for x, y in _outline(w, h, r, steps)])
    return _skin(name, rows, mat, loop)


def _panel(name, loc, size, mat, corners, edge, axis='top', steps=5):
    w, h, d = size
    edge = min(edge, d * .495, w * .45, h * .45)
    rounds = [(edge, 0), (.38 * edge, .11 * edge), (.095 * edge, .45 * edge), (0, edge)]
    profile = [(w - 2 * i, h - 2 * i, max(.15, corners - i), z - d / 2)
               for i, z in rounds]
    profile += [(a, b, r, -z) for a, b, r, z in reversed(profile)]
    return _loft(name, loc, profile, mat, axis, steps=steps)


def _moulding(name, loc, w, h, r, width, depth, mat, axis='front'):
    return _loft(name, loc,
                 [(w - 2 * width * i, h - 2 * width * i, max(.22, r - width * i), depth * z)
                  for i, z in ((0, -.12), (0, .35), (.14, .83), (.4, 1), (.7, .92),
                               (.94, .55), (1, .05), (1, -.14))], mat, axis, loop=True, steps=5)


def _turn(name, loc, profile, mat, axis='top', sides=36, stretch=1):
    rows = [[_at(loc, r * cos(t), r * stretch * sin(t), z, axis)
             for i in range(sides) for t in [2 * pi * i / sides]] for r, z in profile]
    obj = _skin(name, rows, mat)
    # Wrap the brushwork continuously around tall bodies. Keep flat caps
    # planar and put the cylindrical seam at the back of each vessel.
    height = profile[-1][1] - profile[0][1]
    if axis == 'top' and height > max(r for r, z in profile) and sides >= 32:
        mesh = obj.data
        uv = mesh.uv_layers.active.data
        for face in mesh.polygons:
            if abs(face.normal.z) > .8:
                continue
            coords = [mesh.vertices[i].co*100 for i in face.vertices]
            angles = [atan2(p.x-loc[0], (loc[1]-p.y)/stretch) for p in coords]
            u = [round((.5 + a/(2*pi))*sides) % sides / sides for a in angles]
            wraps = max(u) - min(u) > .5
            for index, p, x in zip(face.loop_indices, coords, u):
                if wraps and x < .5:
                    x += 1
                uv[index].uv = c.tile_uv(mat, x, (p.z-loc[2]-profile[0][1])/height)
    return obj


def _petal(name, loc, size, angle, mat, top=False):
    rotation = (0, 0, angle) if top else (0, -angle, 0)
    c.sphere(name, loc, size, mat, rot=rotation, segments=12, rings=7)


def _daisy(loc, r, mat, heart='Brass', top=False, spin=.27):
    # Soft, pressed ceramic petals with a domed button over their joins.
    x, y, z = loc
    for i in range(5):
        a = i * pi * .4 + spin
        u, v = r * .515 * cos(a), r * .515 * sin(a)
        center = (x + u, y + v, z) if top else (x + u, y, z + v)
        size = (r, r * .74, r * .45) if top else (r, r * .45, r * .74)
        _petal('Petal', center, size, a, mat, top)
    center = (x, y, z + r * .18) if top else (x, y - r * .18, z)
    size = (.66 * r, .66 * r, .32 * r) if top else (.66 * r, .32 * r, .66 * r)
    c.sphere('Pollen', center, size, heart, segments=14, rings=8)


def _strawberry(loc, r, top=False):
    axis = 'top' if top else 'front'
    rows = []
    for scale, relief in ((.79, -.14), (1, .04), (.96, .21), (.71, .33), (.35, .38)):
        row = []
        for i in range(24):
            t = 2 * pi * i / 24
            u, v = cos(t) * (.84 + .28 * sin(t)), sin(t) * .97
            row.append(_at(loc, u * r * scale, v * r * scale, r * relief, axis))
        rows.append(row)
    _skin('Berry glaze', rows, 'Terracotta')
    for a in (.3, 1.14, 2.05, 2.9):
        v = _at(loc, .46 * r * cos(a), r * (.74 + .44 * sin(a)), .21 * r, axis)
        size = (r * .96, .45 * r, .24 * r) if top else (.96 * r, .24 * r, .45 * r)
        _petal('Calyx', v, size, a, 'Sage', top)
    for u, v in ((-.43, .32), (.04, .4), (.48, .21), (-.24, -.1), (.24, -.19), (-.05, -.58)):
        p = _at(loc, r * u, r * v, r * (.385 - .17 * (u*u + v*v)), axis)
        _petal('Pip', p, (.13 * r, .22 * r, .12 * r) if top else (.13 * r, .12 * r, .22 * r),
               .18 * u, 'Ivory', top)


def _sprig(x, y, z, direction=1, scale=1):
    d = direction * scale
    c.pipe('Stem', [(x, y, z), (x+5*d, y, z+scale), (x+10*d, y, z+scale*4)],
           .4*scale, 'Sage', steps=3, sides=6)
    for u, v, t in ((4, 2.9, 1.96), (7.4, -.28, -.52), (10.3, 4, .63)):
        _petal('Leaf', (x+u*d, y, z+v*scale), (6.4*scale, 1.7*scale, 3.3*scale),
               t*direction, 'Sage')


def _bun_feet(x, y, offset, r, h):
    for sx in (-x, x):
        for sy in (offset - y, offset + y):
            _turn('Turned foot', (sx, sy, 0),
                  [(.59*r, 0), (.83*r, .06*h), (r, .31*h), (.99*r, .53*h),
                   (.84*r, .76*h), (.67*r, .89*h), (.67*r, 1.06*h)], 'Walnut', sides=24)
            c.cylinder('Shoe', (sx, sy, .81*h), .84*r, .21*h, 'Brass', vertices=24, bevel=.2)


def _refrigerator():
    c.begin('Refrigerator')
    _bun_feet(39, 30, 7, 6.2, 6.5)
    # Long radii on the crown and a shallow belly on each enamel door.
    _loft('Enamel case', (0, 7.2, 0),
          [(88, 66, 6, 5.8), (95, 72, 8, 6.4), (99.5, 76, 10, 8.5),
           (101.6, 78, 11, 12), (102, 78.4, 11.5, 21), (102, 78.4, 11.5, 151),
           (101.6, 78, 12, 162), (100, 76, 12, 166), (96, 72, 11, 169.7),
           (90, 66, 9, 172.2), (80, 56, 8, 173.15)], 'Pink', steps=8)
    _panel('Kick plinth', (0, 6, 6.7), (92, 73, 4.1), 'Walnut', 10, 1.8)
    _panel('Kick piping', (0, 6, 8.2), (94, 74, 2.1), 'Brass', 10, .94)
    _panel('Door recess', (0, -30.9, 89.5), (97, 162.5, 4.6), 'Walnut', 11, 1.8, 'front')
    for z, h, grip in ((49.8, 86.8, 66), (133.7, 78, 120)):
        _panel('Seal', (0, -33.1, z), (97, h - 2.7, 2.1), 'Ivory', 10.8, 1, 'front')
        _loft('Porcelain door', (0, -33.5, z),
              [(94, h-5, 9, -.85), (98, h-1, 10.4, -.08), (99, h, 11, 1.4),
               (98.6, h-.3, 11.2, 4.5), (97, h-2.2, 11, 6.3), (93.2, h-6, 10.2, 7.6),
               (86, h-12, 10, 8.4), (72, h-23, 9, 8.9), (42, h-43, 7, 9.1)], 'Pink', 'front', steps=8)
        for dz in (-1, 1):
            pz = grip + 14 * dz
            _turn('Pull rosette', (-35, -41.7, pz),
                  [(3.9, -.93), (4.35, .24), (4, 1.73), (3.05, 2.38), (2.8, 5.2)],
                  'Brass', 'front', sides=24)
            c.sphere('Handle cap', (-35, -46.7, pz), (5.5, 5.5, 5.5), 'Brass', segments=16, rings=8)
            c.cylinder('Hinge', (49.1, -30, z + dz * (h * .5 - 18)), 1.84, 11, 'Brass', vertices=20, bevel=.75)
        c.pipe('Bowed ivory handle', [(-35, -46.4, grip-14), (-35, -48, grip-9),
                                      (-35, -48.55, grip), (-35, -48, grip+9),
                                      (-35, -46.4, grip+14)], 2.16, 'Ivory', sides=12)
    # A little folded shopping list, held by a berry magnet. No lettering.
    _panel('Card border', (-6, -42.95, 122), (21, 26, 1.15), 'Terracotta', 2.3, .48, 'front')
    _panel('Paper', (-6, -43.63, 121.5), (18, 21.4, .44), 'Linen', 1.15, .18, 'front')
    for i, length in enumerate((9, 6, 10, 7)):
        c.box('Grocery list', (-9 + length / 2, -43.9, 126 - 3.6*i), (length, .27, .89), 'Oak', .13)
        c.box('Check', (-11.75, -43.91, 126 - 3.6*i), (1.35, .3, 1.36), 'Sage', .13)
    _strawberry((-5, -43.6, 134), 5.8)
    for x, z, r, mat, inset in ((-23, 151, 8, 'Ivory', 42.9), (24, 141, 9.5, 'Terracotta', 43),
                                (32, 120, 6.2, 'Ivory', 42.5), (-9, 70, 7.2, 'Terracotta', 43.1),
                                (13, 61, 8.4, 'Ivory', 43.1)):
        _daisy((x, -inset-.23, z), r*1.22, mat, spin=x * .08)
    _sprig(18, -42.52, 49, 1, 1.35)
    _sprig(11, -42.6, 49, -1, 1.02)
    # Free-standing backs have inset maintenance panels and cooling slots.
    _panel('Service plate', (0, 46.1, 38), (77, 46, 1.6), 'Walnut', 5, .7, 'back')
    _panel('Painted cover', (0, 46.9, 38), (74, 43, 1.5), 'Pink', 4.8, .68, 'back')
    for z in (26, 31.5, 37, 42.5, 48):
        for x in (-16, 16):
            _panel('Louvre', (x, 47.65, z), (27, 2.2, 1), 'Iron', 1.07, .41, 'back', steps=3)
    for x in (-51, 51):
        for z in (17, 21, 25):
            _panel('Vent', (x, 24, z), (18, 1.7, .7), 'Walnut', .81, .32, 'right', steps=3)
    c.collision((0, 3, 86.5), (100.8, 88, 173))
    c.end()


def _sink():
    c.begin('SinkCabinet')
    # The solid cabinet ends under the bowls. Walls, rails and drawer bank
    # carry a through-cut oak slab. There is no solid box across the wells.
    _panel('Plinth', (0, 1, 4.1), (191, 87, 8.2), 'Walnut', 6.8, 1.75)
    _panel('Skirting', (0, 1, 8.6), (199, 92, 9.6), 'Oak', 6.2, 2.65)
    _panel('Cabinet floor', (0, 1, 32.7), (187, 82, 43), 'Walnut', 3.5, 1.4)
    c.box('Back', (0, 43.8, 46.5), (191, 5.5, 75), 'Oak', 2)
    c.box('Front rail', (0, -41.9, 80.1), (189, 5, 9), 'Oak', 1.42)
    for s in (-1, 1):
        side = 'right' if s == 1 else 'left'
        c.box('Cabinet gable', (s * 94, 1, 47), (7, 90, 75), 'Oak', 2.55)
        _moulding('Panel edge', (s*97.35, 1, 48), 74, 58, 5.4, 2.5, 1.03, 'Oak', side)
        for x in (s*90, s*29):
            c.box('Back batten', (x, 46.6, 47), (5, 3.7, 74), 'Oak', 1.45)
    for x in (-93.6, -28, 37.6, 93.6):
        c.box('Face stile', (x, -42.1, 47), (6, 9, 73.3), 'Oak', 2)
    for x in (-60.3, 4.3):
        _panel('Door back', (x, -42.9, 46.8), (63, 66, 6.4), 'Pink', 4.5, 2, 'front')
        _moulding('Rolled stile', (x, -46, 46.8), 62.9, 65.9, 4.6, 8.8, 3.55, 'Pink')
        _panel('Raised field', (x, -46.2, 46.8), (41.9, 45.2, 2.9), 'Pink', 5, 1.32, 'front')
        hx = -28 + (7.45 if x > -28 else -7.45)
        _turn('Drop pull', (hx, -48.8, 51),
              [(3, -.6), (3.35, .48), (3.13, 1.31), (1.92, 1.83), (1.54, 3.26),
               (3.14, 3.79), (3.44, 5.36), (2.8, 6.73), (1.3, 7.45)], 'Brass', 'front', 24, 1.18)
        for z in (27, 66):
            c.cylinder('Butt hinge', (x + (31.7 if x > -28 else -31.7), -46, z),
                       1.1, 8.8, 'Brass', vertices=16, bevel=.52)
    c.box('Drawer carcass', (64.8, 1, 47), (50.6, 85, 69), 'Walnut', 1)
    for i in range(3):
        z = 24.55 + 22.2 * i
        _panel('Drawer', (65, -44.6, z), (49.7, 20.95, 7.6), 'Oak', 3.8, 2.15, 'front')
        _panel('Rose inset', (65, -48.55, z), (41.7, 14.5, 1.9), 'Pink', 3.2, .85, 'front')
        for s in (-1, 1):
            _sprig(65+s*6.2, -49.75, z-1.5, s, .92)
        _turn('Pull', (65, -49, z), [(2.35, 0), (2.94, .77), (1.6, 1.58),
              (1.6, 2.7), (3.45, 4), (3.51, 5.1), (2.82, 6.37), (1.33, 7.1)], 'Brass', 'front', 22)
    dx, dy = -27.5, -3.8
    _loft('Cut oak worktop', (0, 0, 0),
          [(198, 94, 5, 82.5), (202, 98, 6.5, 83.25), (204, 100, 7.5, 85.15),
           (204, 100, 7.5, 89.7), (203.1, 99.1, 7, 91.2), (201, 97, 6, 92.45),
           (198, 94, 5, 93), (119, 65, 7, 93, dx, dy), (119, 65, 7, 82.5, dx, dy)],
          'Oak', loop=True, steps=8)
    _moulding('Double rim', (dx, dy, 93.05), 129.4, 74, 7, 5.5, 1.24, 'Steel', 'top')
    for s in (-1, 1):
        x = dx + 31.12*s
        # Each rolled lip returns into a continuous wall and a sloped floor.
        _loft('Pressed steel basin', (x, dy, 0),
              [(39, 45, 7, 64.1), (46, 51, 8, 64.7), (51, 56, 8, 68),
               (55, 60, 7, 76), (56, 62, 7, 92.1), (62.15, 69, 5, 92.45),
               (62.15, 69, 5, 94), (61.5, 68.4, 5.1, 94.39), (58.25, 65.4, 5.2, 94.5),
               (55.4, 62.4, 5.5, 94.25), (53.5, 60.5, 6.2, 93.45), (52, 59, 6.6, 91.7),
               (49, 55, 7.8, 72.5), (47, 53, 8.2, 69.4), (43, 49, 8.2, 67.55),
               (38.5, 46, 7.9, 66.9), (21, 29, 7, 66.55)], 'Steel', steps=7)
        _turn('Strainer', (x, dy, 66.55), [(5.6, -.25), (5.35, .18), (4.65, .46), (4.1, .48)], 'Steel', sides=28)
        c.cylinder('Drain', (x, dy, 67), 4.1, .21, 'Iron', vertices=24, bevel=.07)
        for a in (.52, 2.09):
            c.box('Drain grille', (x, dy, 67.14), (8.2, .87, .4), 'Steel', .17, rot=(0, 0, a))
        _turn('Tap seat', (dx + s*18, 36, 93),
              [(5.25, -.2), (5.4, .56), (4.82, 1.92), (3.95, 2.51),
               (3.72, 7.9), (3.31, 8.8), (2.17, 9)], 'Steel', sides=24)
        c.cylinder('Tap stem', (dx + s*18, 36, 103.3), 2.02, 5.6, 'Brass', vertices=20)
        c.sphere('Tap head', (dx + s*18, 36, 106), (6.25, 6.25, 6.25), 'Steel', segments=16, rings=8)
        c.cylinder('Lever', (dx + s*22.5, 36, 106), 1.41, 8.6, 'Brass', (1, 0, 0), vertices=16)
        c.sphere('Porcelain tap', (dx + s*26.5, 36, 106), (8.6, 4.3, 4.3),
                 'Ivory', segments=16, rings=8)
        c.cylinder('Hot cold', (dx + s*18, 36, 108.93), 1.43, .68,
                   'Terracotta' if s < 0 else 'Turquoise', vertices=16)
    _turn('Mixer base', (dx, 36, 93), [(6.5, -.23), (6.55, .72), (5.87, 1.94), (4.84, 2.61),
          (4.41, 3.27), (4.3, 10.2), (4.65, 11.41), (4.45, 12.5), (3, 13.2)], 'Steel')
    c.cylinder('Faucet ferrule', (dx, 36, 105.6), 4.29, 1.43, 'Brass', vertices=28, bevel=.48)
    arch = [(dx, 36, 105), (dx, 36, 112)]
    arch += [(dx, 20 + 16 * cos(a), 118.7 + 16 * sin(a)) for a in [i*pi/6 for i in range(7)]]
    arch += [(dx, 4, 114)]
    c.pipe('Swan neck', arch, 2.91, 'Steel', steps=5, sides=16)
    _turn('Aerator', (dx, 4, 110), [(3.4, 0), (3.78, .62), (3.78, 4.9), (3.52, 5.84),
          (2.87, 6.35)], 'Steel', sides=24)
    c.cylinder('Aerator collar', (dx, 4, 111.6), 3.88, 1, 'Brass', vertices=24, bevel=.24)
    c.cylinder('Spout screen', (dx, 4, 110), 2.69, .43, 'Iron', vertices=24, bevel=.16)
    c.collision((0, 0, 46.5), (201, 97, 93))
    c.end()


def _stove():
    c.begin('StoveOven')
    _bun_feet(37.2, 26, 4.85, 5.75, 6.45)
    _panel('Plinth', (0, 4.45, 8.1), (93.8, 65, 6), 'Ivory', 7.6, 2.36)
    _panel('Shell', (0, 5.3, 56.7), (96, 66.2, 95.9), 'Ivory', 6.45, 4.5)
    _panel('Bottom rail', (0, -27.9, 11), (93.3, 9, 5.2), 'Ivory', 4.2, 2.2, 'front')
    _panel('Oven seal', (0, -27, 51.7), (91.9, 74.2, 3.97), 'Walnut', 5.42, 1.57, 'front')
    _panel('Door', (0, -30, 51.4), (94.8, 74, 6.6), 'Ivory', 7.48, 2.93, 'front')
    _moulding('Rolled glass surround', (0, -33.07, 47), 72.6, 51, 7, 4.36, 1.75, 'Ivory')
    _panel('Glazing cord', (0, -33.42, 47), (65, 43.9, 1.75), 'Iron', 3.75, .8, 'front')
    _panel('Smoked oven glass', (0, -34.14, 47), (61, 39.65, 1.28), 'Glass', 3.25, .62, 'front')
    for z in (38, 51):
        c.pipe('Rack through glass', [(-25, -34.73, z+1.9), (-23, -34.75, z),
                                       (0, -34.82, z-.45), (23, -34.75, z), (25, -34.73, z+1.9)],
               .54, 'Iron', steps=4)
    for x in (-36.9, 36.9):
        _turn('Pull boss', (x, -33.2, 78),
              [(4.7, -.45), (4.72, .74), (4.14, 1.74), (3.2, 2.2), (3.2, 6.8)], 'Steel', 'front', 24)
        c.sphere('Oven fittings', (x, -39.6, 78), (8, 8, 8), 'Steel', segments=20, rings=10)
        c.cylinder('Handle band', (.891*x, -39.65, 78), 3.24, 2.04, 'Brass', (1, 0, 0), 24)
    c.cylinder('Oven pull', (0, -39.6, 78), 2.87, 73.9, 'Steel', (1, 0, 0), 24)
    _panel('Control seam', (0, 1, 90), (93.7, 68, 3), 'Walnut', 7, 1.2)
    _panel('Enamel console', (0, .9, 101.25), (97, 74.3, 21.63), 'Ivory', 6.4, 4.02)
    for i, x in enumerate((-31.3, -11.5, 11.5, 31.3)):
        _turn('Dial mount', (x, -36.08, 101.2),
              [(7, -.54), (7.05, .58), (6.68, 1.56), (5.71, 1.94), (5.37, 2.84)], 'Steel', 'front', 28)
        _turn('Bakelite dial', (x, -38.25, 101.2),
              [(5.24, -.3), (5.31, 1.11), (5.11, 2.15), (4.62, 2.9), (3.41, 3.25)], 'Ivory', 'front', 28)
        a = (-.45, 0, .4, -.04)[i]
        c.box('Pointer', (x, -41.91, 101.2), (2.63, 2.67, 10.15), 'Brass', 1.14, rot=(0, a, 0))
        for j in (-1, 0, 1):
            t = .91*j
            c.sphere('Dial marks', (x + 8.35*sin(t), -36.17 + .6*cos(t)**2, 101.2 + 8*cos(t)),
                     (1.56, 1.44, 1.56), 'Walnut', segments=10, rings=6)
    c.sphere('Ready lamp', (0, -36.23, 101.2), (3.74, 2.81, 3.74), 'Terracotta', segments=16, rings=8)
    _panel('Hob', (0, 1.4, 112.94), (97.65, 73.8, 6), 'Ivory', 7.89, 2.65)
    _moulding('Spill lip', (0, 1.4, 115.82), 95.6, 71.7, 6.65, 3, 1.32, 'Ivory', 'top')
    for i, x in enumerate((-21.6, 21.6)):
        for j, y in enumerate((-14.4, 17.2)):
            r = 14.69 if i == j else 12.91
            _turn('Burner saucer', (x, y, 115.7),
                  [(.87*r, 0), (.97*r, .46), (r, 1.22), (.98*r, 1.89),
                   (.88*r, 2.15), (.74*r, 1.62)], 'Steel', sides=36)
            c.cylinder('Reflector', (x, y, 117.44), .887*r, 1.12, 'Glass', vertices=36, bevel=.46)
            # A continuous spiral leaves readable negative space between turns.
            path = []
            for k in range(37):
                a = k * pi/6 + (i+2*j)*pi
                d = r * (.123 + .687*k/36)
                path.append((x + d*cos(a), y + d*sin(a), 118.95))
            path.append((x + 1.02*r*cos(a), y + .17*r, 117.18))
            c.pipe('Heating coil', path, .088*r, 'Iron', steps=2, sides=8)
    for x, axis in ((48.05, 'right'), (-48.05, 'left')):
        _moulding('Gable', (x, 6, 48.4), 52.2, 66.3, 4, 1.36, .65, 'Ivory', axis)
        for z in (84, 87.8, 91.6):
            _panel('Heat vent', (x, 18.7, z), (19, 1.6, .85), 'Walnut', .77, .39, axis, steps=3)
    _panel('Service panel', (0, 38.55, 57), (82.2, 77.2, 1.43), 'Steel', 5.5, .62, 'back')
    for z in (71, 76, 81, 86):
        for x in (-20, 20):
            _panel('Back louvre', (x, 39.21, z), (34, 2.44, 1.1), 'Iron', 1.14, .54, 'back', steps=3)
    c.collision((0, 1, 58.6), (96.14, 74.2, 117.2))
    c.end()


def _jar(x, y, z, r, h, glaze, petal):
    # High shoulder, recessed lid seat and a separately turned acorn finial.
    def pottery(part, profile, mat):
        _turn(part, (x, y, z), [(r*u, h*v) for u, v in profile], mat, sides=32)

    pottery('Salt glaze', [(.66, 0), (.81, .009), (.918, .038), (.974, .09),
            (1, .21), (1, .48), (.985, .538), (.943, .588), (.82, .65),
            (.81, .68), (.87, .71), (.84, .74), (.64, .76)], glaze)
    pottery('Jar collar', [(.832, .684), (.88, .694), (.88, .709), (.851, .715)], 'Brass')
    pottery('Turned walnut lid', [(.8, .71), (.959, .723), (1, .754), (.99, .79),
            (.91, .82), (.84, .83), (.794, .82), (.75, .809), (.49, .824), (.26, .85)], 'Walnut')
    pottery('Finial', [(.19, .806), (.27, .84), (.237, .879), (.35, .922),
            (.364, .956), (.316, .98), (.22, .997), (.073, 1)], 'Oak')
    c.ring('Gilt line', (x, y, z + h*.87), .247*r, r*.035, 'Brass', segments=22, sides=6)
    _daisy((x, y-r*.994, z+.34*h), .462*r, petal, spin=1.4+x*.061)


def _pantry():
    c.begin('PantryShelf')
    for x in (-55.45, 55.45):
        for y in (-34, 34):
            _panel('Standards', (x, y, 32.7), (10.42, 11.83, 65.4), 'Oak', 4.52, 3.8)
            c.collision((x, y, 32.7), (10, 11.6, 65.4))
        for z in (18.2, 55.5):
            _panel('Side rail', (x, 0, z), (6.14, 67, 10.42), 'Oak', 3, 2)
            for y in (-34, 34):
                c.cylinder('Dowel', (x*1.093, y, z), 1.93, .82, 'Walnut', (1, 0, 0), 16, .25)
    for z in (11, 45.7):
        _panel('Shelf', (0, 0, z), (108, 76.7, 8.5), 'Oak', 4.7, 2.54)
        _panel('Rear gallery', (0, 35.25, z+8.1), (106, 5.7, 11), 'Oak', 2.66, 1.54)
        c.collision((0, 0, z), (110, 76, 8.5))
    for x, y, h, glaze, petal in ((-34.6, -4, 35.2, 'Ivory', 'Pink'),
                                  (0, -1.5, 39.6, 'Sage', 'Ivory'),
                                  (34.6, -5, 36.8, 'Pink', 'Terracotta')):
        _jar(x, y, 49.95, 15.62, h, glaze, petal)
    for i, mat in enumerate(('Linen', 'Gingham', 'Ivory')):
        _panel('Folded towel', (23-i, -13, 17.67+4.71*i), (39.4-1.5*i, 37, 4.84),
               mat, 4.1, 2.36)
    for i in range(3):
        z = 15.25 + i*3.07
        _turn('Breakfast bowl', (-23, -10, z),
              [(7.34, 0), (8.35, .47), (8.6, 1.36), (11.4, 2.43),
               (14.36, 5.17), (16.9, 9.45), (17.51, 12.25), (17.18, 13),
               (16.17, 13.1), (15.6, 12.7), (14.8, 10.3), (13.74, 7.8),
               (11.74, 5.33), (9, 3.51), (6, 2.74)], 'Sage' if i == 1 else 'Ivory', sides=32)
    c.end()


def _canisters():
    c.begin('CanisterSet')
    _jar(-19.35, -1.45, 0, 9.36, 26.62, 'Ivory', 'Pink')
    _jar(0, 1.36, 0, 9.69, 29, 'Sage', 'Ivory')
    _jar(19.64, -1.06, 0, 9.11, 23.81, 'Pink', 'Terracotta')
    c.collision((0, 0, 13.2), (56.1, 19.93, 26.4))
    c.end()


def _kettle():
    c.begin('ElectricKettle')
    # Slightly oval on plan to leave space for the loop and the pouring lip.
    base = (-.65, 0, 0)
    def shell(name, profile, mat):
        _turn(name, base, profile, mat, stretch=1.295, sides=44)

    shell('Rubber foot', [(7.64, 0), (8.22, .19), (8.33, .82), (7.91, 1.23)], 'Iron')
    shell('Cradle', [(7.98, .47), (8.8, .74), (9.21, 1.47), (9.23, 2.5),
          (9.1, 3.21), (8.43, 3.45)], 'Ivory')
    shell('Gilt seam', [(8.53, 3.1), (8.96, 3.27), (8.96, 3.85), (8.59, 4.1)], 'Brass')
    shell('Enamel jug', [(7.27, 3.53), (8.48, 3.73), (9.01, 4.48), (9.26, 6.26),
          (9.23, 8.34), (8.99, 11.77), (8.53, 15.63), (7.47, 20.81),
          (6.16, 25.81), (5.91, 28.7), (6.2, 29.32), (6.25, 30.2),
          (5.93, 30.58), (4.41, 30.6)], 'Ivory')
    shell('Lid gasket', [(5.2, 30), (5.79, 30.53), (5.81, 30.86), (5.39, 31)], 'Brass')
    shell('Domed lid', [(4.9, 30.73), (5.67, 30.93), (5.57, 31.57),
          (4.8, 32.4), (3.55, 33), (1.6, 33.46)], 'Ivory')
    _turn('Pink finial', (-.65, 0, 33.13),
          [(1.31, 0), (1.46, .34), (1.15, 1.27), (2.11, 1.76), (2.42, 2.55),
           (2.21, 3.24), (1.55, 3.78), (.61, 3.87)], 'Pink', sides=28)
    c.ring('Button trim', (-.65, 0, 33.66), 1.38, .22, 'Brass', segments=24)
    # The lip has an open throat and an inset, dark interior.
    spout = []
    for x, a, b, z, tilt in ((-6, 1.45, 2.45, 21.7, .18), (-7.69, 1.8, 3.32, 24, .26),
                             (-8.54, 2.54, 3.86, 28.02, .34), (-9.64, 3.45, 3.77, 30.22, .79),
                             (-9.6, 3.42, 3.7, 30.65, .73), (-9.44, 2.96, 3.16, 30.77, .67),
                             (-9.43, 2.78, 2.94, 30.32, .55), (-8.66, 1.72, 2.43, 27.7, .3)):
        spout.append([(x+a*cos(t), b*sin(t)*(1+.33*cos(t)), z-tilt*cos(t))
                      for k in range(24) for t in [k*pi/12]])
    _skin('Pouring lip', spout, 'Ivory')
    c.sphere('Spout shadow', (-9.24, 0, 29.95), (5.28, 5.83, .51), 'Glass',
             rot=(0, .23, 0), segments=24, rings=8)
    c.pipe('Ceramic loop', [(4.35, 0, 27.5), (8.7, 0, 27.48), (12.52, 0, 25.43),
                            (13.76, 0, 19.78), (13.15, 0, 14.5), (10.28, 0, 10.22),
                            (7.43, 0, 9.32)], 1.95, 'Ivory', steps=5, sides=14)
    c.cylinder('Switch bush', (8.46, 0, 6.25), 1.59, 1.78, 'Brass', (1, 0, 0), 22, .39)
    c.cylinder('Switch', (9.91, 0, 6.25), 1.16, 1.9, 'Pink', (1, 0, 0), 20, .43)
    # Lay the water gauge against the tapered wall instead of floating a
    # straight box in front of a convex surface.
    def gauge(u, v, d):
        x = u - 3
        r = 8.54 - .153*v - .0084*v*v
        return (x-.65, -1.295 * sqrt(r*r-x*x) - d, v + 15.55)
    for w, h, d, mat in ((3.28, 13.02, .16, 'Brass'), (2.76, 12.41, .39, 'Glass')):
        rows = []
        radius = w/2
        for q in (-.99, -.95, -.81, -.72, -.54, -.36, -.18, 0, .18, .36, .54, .72, .81, .95, .99):
            v = q*h/2
            e = max(0, abs(v)-h/2 + radius)
            width = sqrt(radius*radius - e*e)
            rows.append([gauge(u*width, v, d+offset)
                         for u, offset in ((-1, -.45), (-1, -.03), (-.8, .08), (-.42, .1), (0, .11),
                                           (.42, .1), (.8, .08), (1, -.03), (1, -.45), (0, -.64))])
        _skin('Water window', rows, mat)
    for i, v in enumerate((-3.9, -2.15, 1.8, 3.6)):
        c.pipe('Level mark', [gauge(u, v, .51) for u in (-.74, .74 if i % 2 == 0 else .12)],
               .118, 'Ivory', steps=2, sides=6)
    _daisy((2.43, -11.3, 10.69), 2.68, 'Pink', spin=.41)
    for x, y, z, t in ((.31, -11.87, 7.75, -.75), (-2.55, -11.7, 6.93, .51),
                        (2.95, -10.38, 14.16, 1.13), (1.18, -10.86, 14.78, 2.05),
                        (4.53, -9.94, 12.97, .63)):
        _petal('Painted leaf', (x, y, z), (2.43, .91, 1.14), t, 'Sage')
    c.collision((0, 0, 17.6), (20.45, 22.75, 35.2))
    c.end()


def _pot():
    c.begin('CookingPot')
    _turn('Cast pot', (0, 0, 0),
          [(10.4, 0), (11.46, .1), (12.58, .53), (13.46, 1.51), (13.84, 3.1),
           (14.34, 11.4), (14.32, 15.37), (14.6, 16.45), (14.95, 16.81),
           (15, 17.65), (14.53, 18.08), (13.4, 18.11)], 'Iron', sides=48)
    c.ring('Rolled edge', (0, 0, 17.94), 14.53, .41, 'Steel', segments=48)
    for s in (-1, 1):
        c.pipe('Lug', [(s*12.58, -5.39, 13.53), (s*15.38, -5.39, 14.4),
                       (s*18.13, -4.3, 14.8), (s*18.26, 0, 14.8), (s*18.13, 4.3, 14.8),
                       (s*15.38, 5.39, 14.4), (s*12.58, 5.39, 13.53)], 1.37, 'Iron', steps=5, sides=12)
        for y in (-5.34, 5.34):
            c.sphere('Cast join', (s*13.21, y, 13.57), (4.35, 3.88, 4.36), 'Iron', segments=14, rings=8)
    _turn('Fitted cover', (0, 0, 17.95),
          [(12.67, -.41), (13.96, .08), (14.51, .48), (14.45, 1.13), (13.65, 1.43),
           (12.38, 2.63), (10.15, 3.71), (7.84, 4.49), (5.23, 4.91), (2.1, 5.09)], 'Iron', sides=48)
    c.ring('Lid bead', (0, 0, 19.36), 13.62, .28, 'Steel', segments=48)
    _turn('Button mount', (0, 0, 22.76), [(3.25, -.24), (3.41, .08), (3.07, .4), (1.74, .48)], 'Steel')
    _turn('Pot knob', (0, 0, 23.11), [(1.87, -.11), (2.03, .17), (1.81, 1.64),
          (2.86, 2), (3.14, 2.67), (2.92, 3.47), (2.28, 3.85), (.96, 3.89)], 'Iron')
    for i in (-1, 0, 1):
        x, y = i*1.85, 9.31
        z = 21.93 - abs(i)*.09
        c.cylinder('Steam eyelet', (x, y, z), .61, .45, 'Steel', axis=(0, .375, 1), vertices=18, bevel=.15)
        c.cylinder('Steam vent', (x, y+.08, z+.21), .37, .13, 'Glass', axis=(0, .375, 1), vertices=16, bevel=.04)
    c.collision((0, 0, 11.78), (30, 29, 23.56))
    c.end()


def _cloth(name, fn, nx, ny, mat):
    # Two skins joined all round, including the scallops, returns and hems.
    points, faces = [], []
    stride = nx+1
    n = stride * (ny+1)
    for sign in (-1, 1):
        for y in range(ny+1):
            for x in range(nx+1):
                points.append(fn(x/nx, y/ny, sign))
    for offset in (0, n):
        for y in range(ny):
            for x in range(nx):
                a = offset + y*stride + x
                faces.append((a, a+1, a+1+stride, a+stride))
    for start, count, step in ((0, nx, 1), (ny*stride, nx, 1), (0, ny, stride), (nx, ny, stride)):
        for i in range(count):
            a = start+i*step
            faces.append((a, a+step, n+a+step, n+a))
    c.surface(name, points, faces, mat, smooth=True)


def _napkin():
    c.begin('FoldedNapkin')

    def fold(u, v, sign):
        a = min(1, max(0, (u-.44)/.12))*pi
        r = .75 + sign*.48
        x = -14.61 - r*sin(a) + max(0, .44-u)*69.35 + max(0, u-.56)*(66.1-v*2.3)
        y = (v-.5)*24.8 + .38*sin(x*.23+.7*v) + 1.27*u - .54
        z = 1.25-r*cos(a) + .071*sin(.64*y+.17*x) + .085*cos(.43*x-.22*y)
        z += max(0, u-.81)**2 * (4.8+3.62*cos(.32*y))
        return x, y, z

    _cloth('Folded gingham', fold, 50, 16, 'Gingham')
    for v in (.035, .968):
        c.pipe('Hemming', [fold(i/50, v, 1) for i in range(51)], .104, 'Ivory', steps=2, sides=6)
    for u in (.011, .984):
        c.pipe('End piping', [fold(u, j/15, 1) for j in range(16)], .15, 'Pink', steps=2, sides=8)
    _strawberry((8.08, -6.41, 2.61), 2.51, True)
    _daisy((3.61, -7.94, 2.73), 1.8, 'Ivory', top=True)
    c.collision((0, 0, 1.44), (31, 24.81, 2.88))
    c.end()


def _window():
    c.begin('WindowCurtains')
    _panel('Window lights', (0, 7, 45.58), (119.6, 83.5, 2.41), 'Turquoise', 3.6, 1.08, 'front')
    _moulding('Oak sash', (0, 10.09, 46.4), 128, 91.1, 5.5, 7.39, 8.75, 'Oak')
    _moulding('Rear sash', (0, 9.65, 46.4), 127, 90.4, 5.31, 7, 2.2, 'Oak', 'back')
    _panel('Sill', (0, 4.3, 2.47), (133.6, 15.8, 4.94), 'Oak', 3.1, 1.84)
    c.box('Mullion', (0, 6.66, 46.45), (5.5, 8.96, 82.01), 'Oak', 1.6)
    c.box('Transom', (0, 6.64, 45.89), (118.1, 8.84, 5.2), 'Oak', 1.62)
    for x in (-61, 61):
        c.cylinder('Bracket', (x, -.93, 93.07), 1.78, 12.7, 'Brass', (0, 1, 0), 18, .42)
    c.cylinder('Curtain pole', (0, -4.1, 93), 1.84, 132, 'Oak', (1, 0, 0), 24, .6)
    for s in (-1, 1):
        c.sphere('Finial', (s*64.98, -4.1, 93), (8.26, 7.8, 7.8), 'Brass', segments=16, rings=8)
        # The draw concentrates the actual pleats at the tie. Both sides
        # flare again below it, with a scalloped lower edge cut into the cloth.
        def drape(u, v, sign):
            a = 2*pi*(3.63*u + .065*sin(pi*v))
            gather = abs(v-.378)/(.622 if v >= .378 else .378)
            width = 18.4 + 28.5*gather**1.61
            x = s*(53.9 + 10.1*gather - width*(1-u))
            z = 1.65 + 88.9*v + (1-v)**6*(1.61*cos(a)+2.72*(1-u)**2)
            y = -5.44 + (1.23 + 2.04*gather)*cos(a) - 1.78*sin(pi*v) + .49*sign
            return x, y, z

        _cloth('Sweep', drape, 40, 24, 'Pink')
        for v, r, col in ((.009, .66, 'Ivory'), (.039, .29, 'Ivory')):
            c.pipe('Hem', [drape(i/36, v, -1) for i in range(37)], r, col, steps=2, sides=6)
        c.pipe('Facing', [drape(.006, i/19, -1) for i in range(20)], .64, 'Ivory', steps=2, sides=8)
        for i in range(5):
            x = s*(19.9 + i*10.3)
            c.ring('Tab', (x, -4.2, 92), 3.11, .9, 'Brass', axis=(1, 0, 0), segments=20, sides=6)
        _panel('Tieback', (s*45.4, -6.2, 35.07), (23.97, 8.75, 7.63), 'Ivory', 4.34, 2.34)
        for d in (-1, 1):
            c.pipe('Ribbon tail', [(s*45.4, -10.16, 35), (s*45.4+d*2.68, -10.7, 30.34),
                                   (s*45.4+d*4.8, -9.21, 23.1+d*1.9)], 1.18, 'Ivory', steps=5)
        _daisy((s*45.4, -10.72, 35.24), 5.13, 'Terracotta', spin=.5)
    def pelmet(u, v, sign):
        q = cos(2*pi*9*u)
        y = -9.52 + .84*q + .49*sign
        z = 77.3 + 2.4*q + v*(13.4 - 2.4*q)
        return (u-.5)*121.86, y, z

    _cloth('Scalloped valance', pelmet, 90, 4, 'Gingham')
    c.pipe('Valance piping', [pelmet(i/90, .018, -1) for i in range(91)], .67, 'Ivory', steps=2, sides=6)
    c.collision((0, 4.77, 46.4), (127, 13.8, 91.5))
    c.end()


def _milk():
    c.begin('MilkCan')
    _turn('Churn', (0, 0, 0),
          [(11.12, 0), (12.67, .22), (13.59, 1.26), (13.82, 2.26),
           (13.69, 4.9), (13.62, 30.21), (13.75, 33.44), (13.57, 35.63),
           (13.07, 37.49), (11.33, 40.12), (8.29, 43.5), (7.17, 45.79),
           (6.99, 48.13), (7.25, 50.4), (7.98, 51.49), (8.14, 52.5), (6.78, 53)], 'Steel', sides=44)
    for r, z, thick in ((13.39, 2.12, .69), (13.57, 5.02, .39), (13.48, 32.93, .42),
                        (13.17, 36.68, .73), (7.08, 46.63, .48), (7.77, 51.92, .77)):
        c.ring('Rolled steel', (0, 0, z), r, thick, 'Steel', segments=40)
    _turn('Lid', (0, 0, 52.36),
          [(7.26, 0), (7.73, .66), (7.62, 1.61), (6.88, 2.21), (4.04, 2.55)],
          'Steel', sides=36)
    c.ring('Seal', (0, 0, 52.87), 7.65, .24, 'Iron', segments=32)
    c.pipe('Top loop', [(-4.08, 0, 54.3), (-4.08, 0, 57.07), (-2.62, 0, 58.34),
                        (2.62, 0, 58.34), (4.08, 0, 57.07), (4.08, 0, 54.3)],
           .91, 'Steel', steps=4, sides=10)
    for s in (-1, 1):
        for z in (30.4, 38.26):
            c.cylinder('Handle stud', (s*13.48, 0, z), 2.1, 2.91, 'Steel', (1, 0, 0), 18, .5)
        c.pipe('Handle', [(s*12.57, 0, 38.1), (s*15.74, 0, 39.6), (s*17.14, 0, 38.49),
                          (s*17.21, 0, 30.52), (s*16.08, 0, 29.13), (s*13.23, 0, 30.4)],
               1.11, 'Steel', steps=5, sides=10)
    _turn('Dairy stamp', (0, -13.46, 23.3), [(4.9, -.84), (5.2, -.08), (4.9, .32),
          (4.54, .55)], 'Steel', 'front', 32)
    _daisy((0, -14.02, 23.3), 3.72, 'Ivory', spin=.19)
    c.collision((0, 0, 27), (27.43, 27.43, 54))
    c.end()


def build():
    _refrigerator()
    _sink()
    _stove()
    _pantry()
    _canisters()
    _kettle()
    _pot()
    _napkin()
    _window()
    _milk()
