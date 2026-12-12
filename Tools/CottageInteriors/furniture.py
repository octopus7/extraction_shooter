"""Cottage furniture. All dimensions in cm, floor pivots, fronts toward -Y."""

from math import atan2, cos, exp, pi, sin, sqrt, tau
from mathutils import Euler, Vector

import craft as c


def around(n):
    return [tau * k / n for k in range(n)]


def bridge(n, rows, closed=False):
    faces = []
    for j in range(rows if closed else rows - 1):
        a, b = j*n, ((j+1) % rows)*n
        for i in range(n):
            k = (i+1) % n
            faces.append((a+i, a+k, b+k, b+i))
    return faces


def loft(name, contours, mat, closed=False, uv=None):
    """Sweep an ordered section or join closed hoops with two solid ends."""
    n = len(contours[0])
    faces = bridge(n, len(contours), closed)
    if not closed:
        faces.append(tuple(reversed(range(n))))
        faces.append(tuple(range((len(contours)-1)*n, len(contours)*n)))
    return c.surface(name, [p for row in contours for p in row], faces, mat,
                     smooth=True, uv=uv)


def turned(name, profile, x=0, y=0, mat='Oak', count=24, lean=(0, 0), scale=(1, 1)):
    """Solid spindle. The centre line can slope outward toward its toe."""
    contours = []
    for r, z in profile:
        t = (profile[-1][1]-z) / (profile[-1][1]-profile[0][1])
        contours.append([(x+lean[0]*t+scale[0]*r*cos(a), y+lean[1]*t+scale[1]*r*sin(a), z)
                         for a in around(count)])
    return loft(name, contours, mat)


def welt(name, points, width, mat, up=(0, 0, 1), sides=6, flat=1):
    """Circular piping, with a compressed section for embroidery and flat braid."""
    points = [Vector(p) for p in points]
    hoops = []
    for i, p in enumerate(points):
        tangent = (points[(i+1) % len(points)] - points[i-1]).normalized()
        out = tangent.cross(Vector(up)).normalized()
        normal = out.cross(tangent)
        hoops.append([p + width*(out*cos(a)+normal*(flat*sin(a))) for a in around(sides)])
    return loft(name, hoops, mat, closed=True)


def plane(origin, rot=(0, 0, 0)):
    base = Vector(origin)
    m = Euler(rot).to_matrix()
    return lambda x, y, z: base + m @ Vector((x, y, z))


def front(x, y, z):
    return lambda u, v, h: (x+u, y-h, z+v)


def shift(project, x, y, h=0, angle=0):
    a, b = cos(angle), sin(angle)
    return lambda u, v, d: project(x+a*u-b*v, y+a*v+b*u, h+d)


class Inlay:
    """Batch small convex petals, stitches and seeds into material meshes."""
    def __init__(self):
        self.groups = {}

    def drop(self, project, mat, rx, ry, height, taper=0, steps=10):
        verts, faces = self.groups.setdefault(mat, ([], []))
        start = len(verts)
        for a in around(steps):
            verts.append(project(rx*cos(a)*(1-taper*sin(a)), ry*sin(a), -height*.2))
        for a in around(steps):
            verts.append(project(rx*cos(a)*(1-taper*sin(a))*.76, ry*sin(a)*.76, height*.69))
        verts.append(project(0, 0, height))
        for i in range(steps):
            j, k = start+i, start+(i+1) % steps
            faces.append((j, k, k+steps, j+steps))
            faces.append((j+steps, k+steps, start+2*steps))
        faces.append(tuple(reversed(range(start, start+steps))))

    def flower(self, project, radius, petal='Ivory', heart='Brass', depth=.45,
               count=5, phase=0, steps=10):
        for a in around(count):
            a += phase
            p = shift(project, -.56*radius*sin(a), .56*radius*cos(a), 0, a)
            self.drop(p, petal, radius*1.63/count, radius*.47, depth, -.25, steps)
        self.drop(shift(project, 0, 0, depth*.22), heart, radius*.265, radius*.265, depth, steps=steps)

    def berry(self, project, size, depth):
        self.drop(project, 'Terracotta', size*.76, size, depth, -.42, 18)
        for j, row in enumerate(((-.39, 0, .39), (-.19, .19), (0,))):
            for u in row:
                self.drop(shift(project, u*size, (.32-j*.42)*size,
                                (.87-abs(u)*.25-.045*j)*depth),
                          'Ivory', size*.05, size*.085, depth*.18, steps=6)
        for a in (-1.03, 0, 1.03):
            self.drop(shift(project, -.34*size*sin(a), (.88-.23*cos(a))*size,
                            depth*.64, -a), 'Sage', size*.17, size*.42, depth*.54, -.42)

    def draw(self, name):
        for mat, (verts, faces) in self.groups.items():
            c.surface(name+'_'+mat, verts, faces, mat, smooth=True)


def squircle(a, power):
    x, y = cos(a), sin(a)
    d = (abs(x)**power+abs(y)**power)**(1/power)
    return x/d, y/d


def plush(name, pos, size, mat='Gingham', rot=(0, 0, 0), power=5, tuft=(),
          draw=0, trim=None, trim_size=.55, pitch=10, n=64, puff=0, corner=0,
          seam=0):
    """An envelope with an eased bevel, sprung crown and optional pulled buttons.

    The fabric unwraps from the rim to the middle on each half of the cushion.
    A short perimeter of the pattern is reserved for the curved sidewall.
    """
    rx, ry, rz = [s*.5 for s in size]
    project = plane(pos, rot)
    contour = [squircle(a, power) for a in around(n)]
    roll = min(rz*.85, rx*.42, ry*.42)
    margin = 1.22*rz
    span = max(pitch*12, max(rx, ry)*2 + margin*2)

    def sink(x, y):
        result = 0
        for sx, sy in tuft:
            dx, dy = x-sx, y-sy
            r2 = dx*dx+dy*dy
            spoke = cos(5*atan2(dy, dx)+sx*.39)
            result += draw*(exp(-r2/30)+.17*spoke*exp(-r2/64)*min(1, r2/4))
        return result

    def plan(x, y):
        # Slightly raised dog ears and tucked sides for loosely filled cushions.
        return 1 + corner*(x*y)**4, puff*(x*y)**6

    layers, uv = [], []
    samples = 13 if tuft else 5
    for side in (-1, 1):
        half, coords = [], []
        for j in range(1, samples+1):
            s = j/samples
            ring = []
            for x, y in contour:
                f, lift = plan(x*s, y*s)
                u, v = (rx-roll)*x*s*f, (ry-roll)*y*s*f
                z = side*rz*(1-.22*s*s)+lift
                if side > 0 and tuft:
                    z -= sink(u, v)
                ring.append(project(u, v, z))
                coords.append((.5+u/span, .5+v/span))
            half.append(ring)
        for j in range(1, 6 if side < 0 else 5):
            a = j*pi/10
            ring = []
            for x, y in contour:
                f, lift = plan(x, y)
                u, v = (rx-roll+roll*sin(a))*x*f, (ry-roll+roll*sin(a))*y*f
                z = side*rz*(.38*cos(a)+.4*(1-j/5))+lift
                ring.append(project(u, v, z))
                coords.append((.5+(u+x*margin*(j/5)**2)/span,
                               .5+(v+y*margin*(j/5)**2)/span))
            half.append(ring)
        if side < 0:
            layers = half
            uv = coords
        else:
            layers.extend(reversed(half))
            for k in reversed(range(len(half))):
                uv.extend(coords[k*n:k*n+n])
    if trim:
        welt(name+'Piping', layers[len(layers)//2+seam], trim_size, trim, Euler(rot).to_matrix().col[2])
    verts = [p for row in layers for p in row]
    faces = bridge(n, len(layers))
    for first, side in ((0, -1), ((len(layers)-1)*n, 1)):
        index = len(verts)
        verts.append(project(0, 0, rz*side-(sink(0, 0) if side > 0 else 0)))
        uv.append((.5, .5))
        for i in range(n):
            j, k = first+i, first+(i+1) % n
            faces.append((j, k, index) if side > 0 else (k, j, index))
    c.surface(name, verts, faces, mat, smooth=True, uv=uv)
    for x, y in tuft:
        f = (abs(x/(rx-roll))**power + abs(y/(ry-roll))**power)**(1/power)
        z = rz*(1-.22*f*f)-sink(x, y)+.45
        c.sphere(name+'Button', project(x, y, z), (3.8, 3.8, 1.55), 'Ivory',
                 rot=rot, segments=12, rings=6)
    return project


def turned_legs(width, depth, profile, mat, lean=0, collar=None):
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx*width, sy*depth
            turned('LathedLeg', profile, x, y, mat, count=20, lean=(sx*lean, sy*lean))
            if collar:
                z, r, d = collar
                slip = lean*(profile[-1][1]-z)/(profile[-1][1]-profile[0][1])
                c.ring('Collar', (x+sx*slip, y+sy*slip, z), r, d, 'Brass', segments=20, sides=6)


def tablecloth():
    # Tangents along the four sides blend into bias folds at the rounded corners.
    edge = []
    for k in range(4):
        a = k*pi/2
        nx, ny = cos(a), sin(a)
        w, d, scallops = ((66, 57.4, 8) if k % 2 == 0 else (57.4, 66, 9))
        x0, y0, r = w-7, d-7, 7
        for i in range(6*scallops):
            t = i/(6*scallops)
            u = (2*t-1)*y0
            q = 1-abs(2*t-1)
            billow = sin(6*pi*t+.44*k)*.65+sin(10*pi*t)*.22
            fold = -.85*exp(-(q/.17)**2)+billow
            drop = 17.5 + 4.2*exp(-(q/.17)**2)+.7*billow
            edge.append((w*nx-u*ny, w*ny+u*nx, nx, ny, fold, drop, sin(pi*i/6)**2))
        for i in range(12):
            t = i/12
            nx2, ny2 = cos(a+t*pi/2), sin(a+t*pi/2)
            fold = -.9 + 5.2*sin(pi*t)**2-1.5*sin(3*pi*t)
            drop = 21.7 + 12.8*sin(pi*t)**2
            edge.append((x0*nx-y0*ny+nx2*r, x0*ny+y0*nx+ny2*r,
                         nx2, ny2, fold, drop, sin(pi*i/6)**2))

    # Top, rounded lip, free drape and a rolled scalloped edge.
    rows = [(-3.6, 63.18, 0), (-1.2, 63.18, 0), (.7, 62.95, 0),
            (2.1, 62.1, 0), (2.95, 60.75, 0), (3.16, 59.8, .025),
            (3.21, 59.8, .14), (3.4, 59.8, .31), (3.65, 59.8, .54),
            (3.92, 59.8, .76), (4.14, 59.8, .92), (4.23, 59.8, 1)]
    top, tex = [], []
    for width, height, s in rows:
        ring, uv = [], []
        for x, y, nx, ny, fold, drop, scallop in edge:
            d = width + fold*s**1.45
            z = height - (drop-3.4)*s - 1.55*scallop*s**4
            ring.append((x+nx*d, y+ny*d, z))
            # Unfold the cloth for the checks, including the turn over the lip.
            l = width + max(0, 62-height-.9) + s*14.5
            uv.append((.5+(x+nx*l)/185, .5+(y+ny*l)/185))
        top.append(ring)
        tex.append(uv)
    hem = top[-1]
    welt('IvoryHem', hem, .61, 'Linen', flat=.95)
    # The underside is a second continuous skin, including the folded corners.
    for ring, uv in zip(reversed(top[:]), reversed(tex[:])):
        bottom = []
        for (x, y, z), (_, _, nx, ny, *_tail) in zip(ring, edge):
            s = min(1, max(0, (63.18-z)/3.4))
            bottom.append((x-nx*.49*s, y-ny*.49*s, z-.49*(1-s)))
        top.append(bottom)
        # Reserve a narrow strip of the pattern for the true thickness at the hem.
        tex.append([(.5+.993*(u-.5), .5+.993*(v-.5)) for u, v in uv])
    n = len(edge)
    verts = [p for layer in top for p in layer]
    uvs = [uv for layer in tex for uv in layer]
    faces = bridge(n, len(top))
    for j, side in ((0, 1), (len(top)-1, -1)):
        index = len(verts)
        verts.append((0, 0, top[j][0][2]))
        uvs.append((.5, .5))
        for i in range(n):
            a, b = j*n+i, j*n+(i+1) % n
            faces.append((a, b, index) if side > 0 else (b, a, index))
    c.surface('BiasCutGingham', verts, faces, 'Gingham', smooth=True, uv=uvs)


def dining_table():
    c.begin('DiningTable')
    turned_legs(54.5, 46, [(4, 0), (4.6, .4), (5.5, 1.8), (6.1, 4.8),
                           (5.8, 7), (4.8, 8.8), (4.35, 9.6), (4.7, 10.6),
                           (5.4, 11.8), (5.8, 16), (6.4, 31), (6.45, 36),
                           (5.8, 38), (5.8, 39), (7, 40.3), (7.2, 42), (7.2, 56)],
                'Oak', lean=1.8, collar=(10.45, 4.7, .52))
    for sign in (-1, 1):
        c.box('Apron', (0, sign*46, 50.6), (109, 6.5, 14), 'Oak', 1.7)
        c.box('Return', (sign*54.5, 0, 50.6), (6.5, 92, 14), 'Oak', 1.7)
    c.box('JoiningBoard', (0, 0, 59.12), (131.5, 114, 7.32), 'Oak', 3.5)
    tablecloth()
    trim = Inlay()
    for s in (-1, 1):
        def apron(x, y, h):
            u = .5-s*x/118
            wave = .65*sin(6*pi*u+.88-.44*s)+.22*sin(10*pi*u)
            t = (7.7-y)/(14.1+.7*wave)
            return x, s*(60.47+1.12*t+wave*t**1.45+h), 52.1+y
        trim.flower(apron, 5.7, 'Ivory', 'Terracotta', depth=1.18)
        sprigs(trim, apron, 5.5)
    trim.draw('EmbroideredHem')
    c.collision((0, 0, 31.6), (135, 118, 63.2))
    c.end()


def stool():
    c.begin('Stool')
    turned_legs(15.3, 14, [(3.3, 0), (4.2, .4), (4.6, 1.6), (4.5, 4.7),
                           (4.1, 7.5), (3.76, 13), (3.98, 23.5), (4.6, 30),
                           (5.18, 34.2), (5, 36.5), (4.35, 38),
                           (4.4, 39.2), (5.2, 40.5), (5.25, 46)],
                'Oak', lean=4, collar=(39, 4.55, .5))
    c.ring('Footrest', (0, 0, 15.3), 24.55, 1.92, 'Walnut', scale=(1.05, .95, 1))
    c.ring('RestFacing', (0, 0, 15.6), 26.25, .47, 'Brass', scale=(1.05, .95, 1))
    turned('WoodenBowl', [(19, 42.8), (24.5, 43), (27.5, 43.9), (28.65, 45),
                          (29.25, 47), (29.5, 51.5), (28.75, 53), (25, 53.4)],
           scale=(1, .91), count=64)
    c.ring('SeatReveal', (0, 0, 52.4), 28.2, 1.1, 'Walnut', scale=(1, .91, 1), segments=56)
    plush('PaddedSeat', (0, 0, 58.4), (60.5, 54.9, 14.65), 'Pink', power=2,
          tuft=[(x, y) for x in (-9, 9) for y in (-8, 8)], draw=2.45,
          trim='Ivory', trim_size=.52, n=80)
    for a in around(12):
        c.sphere('UpholsteryTack', (29.2*cos(a), 26.57*sin(a), 48.8),
                 (1.24, 1.24, 1.24), 'Brass', segments=8, rings=5)
    c.collision((0, 0, 32.85), (52, 47, 65.7))
    c.end()


def sprigs(trim, project, r):
    for s in (-1, 1):
        for x, y, a in ((1.38, .43, .5), (1.52, -.28, 2), (2.16, .22, .94)):
            trim.drop(shift(project, s*x*r, y*r, 0, -s*a), 'Sage', .205*r, .465*r,
                      min(r*.16, .88), .27)


def catmull(controls, samples):
    result = []
    pts = [Vector(v) for v in controls]
    for i, p in enumerate(pts):
        q, r, s = pts[i-1], pts[(i+1) % len(pts)], pts[(i+2) % len(pts)]
        for j in range(samples):
            t = j/samples
            result.append(p+.5*t*((r-q)+t*((2*q-5*p+4*r-s)+t*(3*p-3*r+s-q))))
    return result


def scroll_arm(sign):
    # A continuous rolled arm, with a full front face inside the welt.
    path = catmull([(-16, 14), (-16.8, 26), (-16.4, 51), (-16.8, 74), (-15, 82),
                    (-10, 88.5), (-2, 91.5), (6, 91), (13, 86.8), (16.5, 79.5),
                    (16.8, 72.4), (14.3, 66.6), (10.1, 62.6), (7.8, 59),
                    (7.7, 49), (8.6, 23), (8.1, 14), (4.8, 10),
                    (-4.6, 9.3), (-12, 10.2)], 4)
    lengths = [0]
    for a, b in zip(path, path[1:]):
        lengths.append(lengths[-1]+(b-a).length)
    rows, uv = [], []
    for y, sx, sz in ((-54.5, .71, .903), (-54.3, .84, .946), (-53, .95, .978),
                      (-50, 1.015, .996), (-44.5, 1.025, 1), (-20, 1.01, 1),
                      (10, .99, 1), (30, 1, .999), (42, .998, .99),
                      (48, .94, .96), (50.5, .79, .897)):
        hoop = []
        for (x, z), d in zip(path, lengths):
            lift = (z-10)/81*max(0, (y+3)/53)**2*8
            hoop.append((sign*(109.8+(x+3)*sx), y, 50+(z-50)*sz+lift))
            uv.append((.5+y/137, .08+abs(d-111)/132))
        rows.append(hoop)
    obj = loft('ScrollArm', rows, 'Gingham', uv=uv)
    # The front cap is cut from a separate panel with upright checks.
    mesh = obj.data
    for face in mesh.polygons:
        if abs(face.normal.y) < .66:
            continue
        for li in face.loop_indices:
            x, _, z = mesh.vertices[mesh.loops[li].vertex_index].co
            mesh.uv_layers.active.data[li].uv = c.tile_uv('Gingham', .5+(100*x-sign*111)/139,
                                                         .5+(100*z-51)/139)
    welt('ScrollCording', rows[1], 1.05, 'Ivory', (0, -1, 0), 8)
    welt('RearCording', rows[-1], .72, 'Pink', (0, -1, 0))


def sofa():
    c.begin('Sofa')
    for x in (-109, 109):
        for y in (-40.5, 40.5):
            c.box('BunFoot', (x, y, 6.8), (17, 16, 13.6), 'Walnut', 3.7)
    c.box('LowerRail', (0, 0, 12.4), (230, 92, 6.9), 'Oak', 3.1)
    plush('UpholsteredApron', (0, 0, 23), (200, 103, 32.5), power=8, n=96, pitch=17)
    plush('BackShell', (0, 39.6, 63), (226, 107, 27), rot=(1.5, 0, 0), power=6,
          trim='Pink', trim_size=.8, n=96, pitch=19)
    for s in (-1, 1):
        scroll_arm(s)
        plush('Seat', (s*48.1, -12, 47.7), (97, 85.7, 32.2), power=6,
              trim='Ivory', trim_size=1.03, pitch=11.5, n=80, seam=2)
        plush('BackCushion', (s*48, 21.3, 90.3), (97.6, 74, 35), power=5.5,
              rot=(1.385, 0, -.026*s), trim='Ivory', trim_size=1.11, n=80, seam=3)
    # The pillow appliqué follows the convex linen face.
    pillow = plush('RosePillow', (62, -7.8, 84.9), (54, 52, 21.3), 'Linen',
                   (1.28, .17, -.2), power=4.4, trim='Ivory', trim_size=1.1, n=72,
                   corner=.153, puff=1.5)

    def embroidery(x, y, h):
        edge = (abs(x/18)**4.4+abs(y/17)**4.4)**(1/4.4)
        return pillow(x, y, 10.69*(1-.22*edge**2)+h)

    motif = Inlay()
    motif.flower(embroidery, 10.6, 'Terracotta', 'Brass', depth=1.62)
    for a in (.74, 2.39, 3.88, 5.52):
        for t in (-.16, .16):
            motif.drop(shift(embroidery, 14.3*cos(a+t), 14.3*sin(a+t), .18,
                             a-pi*.5+2.8*t), 'Sage', 1.88, 4.24, .92, .38)
    motif.draw('PillowApplique')
    c.collision((0, 0, 62.5), (242, 103, 125))
    c.end()


def carved(name, path, y, depth, mat, bevel):
    rings = [[(x, v, z) for x, z in path] for v in (y-depth/2, y+depth/2)]
    n = len(path)
    faces = bridge(n, 2)
    faces.extend((tuple(range(n)), tuple(reversed(range(n, 2*n)))))
    return c.surface(name, rings[0]+rings[1], faces, mat, bevel, True)


def coffee_table():
    c.begin('CoffeeTable')
    turned_legs(66, 37, [(3.5, 0), (4.5, .35), (4.8, 1.5), (5, 4.8), (5.1, 6.6),
                         (5.85, 7.55), (5.95, 8.5), (5.36, 9.65), (4.38, 10.32),
                         (4.5, 12.2), (5.7, 15.7), (6.8, 19.3), (7, 22.4),
                         (6.45, 24.6), (5.38, 26), (5.3, 27), (6.42, 27.9),
                         (6.72, 29.25), (6.56, 30.3), (6.2, 33.9)],
                'Oak', lean=.88, collar=(8.65, 5.75, .47))
    for s in (-1, 1):
        for q in (-1, 1):
            c.box('CornerBlock', (s*66, q*37, 32.95), (15.5, 15.5, 8.5), 'Oak', 2.15)
        c.box('FrontRail', (0, s*37, 32.2), (131, 5, 8.4), 'Oak', 1.4)
        c.box('RailBead', (0, s*37, 28.3), (126, 5.32, 1.3), 'Walnut', .6)
        c.box('EndRail', (s*66, 0, 32.2), (5, 73, 8.4), 'Oak', 1.4)
    c.box('UnderTrim', (0, 0, 35.4), (157, 96, 3.6), 'Oak', 1.71)
    c.box('IvoryFrame', (0, 0, 40), (164.9, 104.9, 9.25), 'Ivory', 3.6)
    # A thin honey-coloured reveal between the cream panels and their frame.
    c.box('Recess', (0, 0, 44.38), (135, 79.6, .78), 'Oak', .37)
    for j in (-1, 0, 1):
        c.box('IvoryPanel', (0, j*25.91, 44.5), (133, 25.78, 1.1), 'Ivory', .5)
    for x in (-71.7, 71.7):
        for y in (-42.7, 42.7):
            c.cylinder('RosetteSeat', (x, y, 44.55), 3.6, .58, 'Brass', bevel=.24)
            c.cylinder('PorcelainPeg', (x, y, 44.88), 2.23, .67, 'Ivory', bevel=.32)
    c.collision((0, 0, 22.4), (162, 102, 44.8))
    c.end()


def knob(x, y, z):
    c.cylinder('RosePlate', (x, y, z), 3.48, .9, 'Brass', (0, -1, 0), 24, .32)
    c.cylinder('HandleStem', (x, y-1.2, z), 1.34, 2.6, 'Brass', (0, -1, 0), 20, .24)
    c.sphere('RoundPull', (x, y-3.45, z), (6.15, 4.75, 6.15), 'Brass')


def side_panels(radius, back, bottom, top):
    h, z = top-bottom, (top+bottom)/2
    for side in (-1, 1):
        x = side*(radius-2.4)
        for y in (-back, back):
            c.box('CornerStile', (x, y, z), (5.35, 5.8, h), 'Oak', 1.22)
        c.box('SidePanel', (x-.97*side, 0, z), (3.1, 2*back, h), 'Oak', .73)
        for level in (bottom+4, top-4):
            c.box('CrossRail', (x, 0, level), (4.74, 2*back-5.6, 7.4), 'Oak', .9)
        c.box('RaisedField', (x, 0, z), (3.4, 2*back-9.1, h-19), 'Oak', 1.6)
    # Matched backboards finish the return when a cabinet faces away from camera.
    for i in range(4):
        spacing = (radius*2-7.7)/4
        c.box('Backboard', ((i-1.5)*spacing, back, z), (spacing+.02, 3.87, h),
              'Oak', .64)


def nightstand():
    c.begin('Nightstand')
    side_panels(25, 23.3, 0, 64.5)
    c.box('TopCove', (0, 0, 63.75), (51.4, 54.1, 4), 'Oak', 1.6)
    c.box('BreadboardTop', (0, 0, 67.75), (55.1, 58.8, 6.5), 'Oak', 2.35)
    c.box('LowerShelf', (0, -.7, 10.48), (43, 49.45, 4.8), 'Oak', 1.25)
    scallop = [(-20.9, 11.5), (20.9, 11.5), (20.9, 3.3)]
    scallop += [(x, 5+2.3*cos((abs(x)-12.7)*pi/11)-.17*cos(pi*x/3)) for x in range(20, -21, -1)]
    scallop.append((-20.9, 3.3))
    carved('BridleSkirt', scallop, -22.4, 5.4, 'Oak', .66)
    c.box('DrawerSupport', (0, 0, 39), (42, 49.9, 4.45), 'Oak', 1.3)
    c.box('Drawer', (0, 1, 51.2), (40.1, 44.8, 22.9), 'Walnut', .75)
    c.box('DrawerFront', (0, -23.43, 51.63), (39.18, 6.6, 21.9), 'Pink', 2.08)
    c.box('RaisedFace', (0, -26.46, 51.63), (35.4, 1.55, 17.8), 'Pink', .76)
    knob(0, -27.3, 51.7)
    motif = Inlay()
    sprigs(motif, front(0, -27.28, 51.7), 5.8)
    motif.draw('LeafMarquetry')
    c.collision((0, 0, 35.5), (54, 55, 71))
    c.end()


def arch(x, w, lo, hi, rise):
    points = [(x-w, lo), (x+w, lo)]
    for k in range(17):
        u = 1-k/8
        points.append((x+u*w, hi+rise*(.5+.5*cos(u*pi))))
    return points


def bedroom_cabinet():
    c.begin('BedroomCabinet')
    turned_legs(26, 20.7, [(2.8, 0), (3.75, .3), (4.69, 1.67), (5.1, 3.5), (4.68, 5.6),
                           (3.88, 6.5), (3.8, 8.75)], 'Oak', collar=(6.35, 3.88, .34))
    c.box('Plinth', (0, 0, 9.85), (66.9, 56.7, 5.2), 'Oak', 1.65)
    side_panels(31.3, 22.5, 10.4, 78)
    c.box('DoorReveal', (0, -19, 43.8), (55, 3, 64.85), 'Walnut', 1.2)
    c.box('CorniceBase', (0, 0, 77.7), (64.2, 54.3, 4.25), 'Oak', 1.21)
    c.box('Cornice', (0, 0, 80.66), (66.9, 56.7, 4.52), 'Oak', 1.74)
    # Curved pediment, with a separate eased cap and a small cornice underneath.
    carved('Pediment', arch(0, 31.1, 78.75, 81, 6.9), -23.5, 6.15, 'Oak', .81)
    top = [(31.6*u/16, 84+6.1*(.5+.5*cos(pi*u/16))) for u in range(-16, 17)]
    carved('Crown', top+[(x, z-3.14) for x, z in reversed(top)], -25.14, 5.75, 'Oak', .85)
    c.pipe('CrownFillet', [(x, -27.23, z-3.3) for x, z in top[::3]], .53, 'Brass', steps=2)
    motif = Inlay()
    for s in (-1, 1):
        x = s*12.86
        c.box('Door', (x, -23.49, 44.1), (25.3, 5.7, 62.95), 'Oak', 1.15)
        carved('ArchedPanel', arch(x, 10.5, 16.1, 67.9, 4.65), -26.25, 2.29, 'Pink', .89)
        carved('PanelCentre', arch(x, 8.59, 18.08, 66.2, 4.35), -27.24, 1.98, 'Pink', .78)
        knob(s*5.8, -28.22, 45.9)
        for z in (22, 66):
            turned('Hinge', [(.51, z-3.42), (.71, z-3.35), (.76, z-3.22),
                             (.76, z+3.22), (.71, z+3.35), (.51, z+3.42)],
                   s*26.05, -25.9, 'Brass', count=12)
        flower = front(x, -28.24, 59.65)
        motif.flower(flower, 3.21, 'Ivory', 'Brass', .5)
        for side in (-1, 1):
            motif.drop(shift(flower, side*2.24, -4.1, 0, -.85*side), 'Sage', .82, 2.08, .42, .2)
    motif.draw('DoorMedallion')
    c.collision((0, 0, 43), (65, 56, 86))
    c.end()


def bedside_lamp():
    c.begin('BedsideLamp')
    turned('Plinth', [(8.14, 0), (8.95, .29), (9.32, 1), (9.32, 2.67),
                      (8.92, 3.1), (8.12, 3.4), (7.49, 3.45)], mat='Brass', count=40)
    turned('Pottery', [(5.9, 3.32), (6.83, 3.7), (6.91, 4.45), (6.4, 5),
                       (7.78, 6.05), (9.13, 8.12), (9.94, 10.7), (10.21, 13.9),
                       (10.02, 16.33), (9.48, 18.21), (8.18, 20.58), (6.05, 22.77),
                       (4.01, 23.68), (3.82, 24.55), (4.35, 25.18), (4.27, 25.97),
                       (3.74, 26.44)], mat='Ivory', count=48)
    c.ring('GiltShoulder', (0, 0, 25.8), 4.09, .44, 'Brass')
    turned('Socket', [(3.35, 25.68), (3.35, 28.45), (2.9, 29.27),
                      (2.06, 30.32), (2.06, 33.72), (2.4, 34.11)], mat='Brass')
    c.sphere('FrostedBulb', (0, 0, 38.3), (9.3, 9.3, 12.98), 'Ivory')
    decal = Inlay()
    for a in (0, pi):
        def thrown(x, y, h):
            r = 10.22 - (y*y)*(.059 if y > 0 else .044) + h
            return r*sin(a+x/10), -r*cos(a+x/10), 13.92+y
        decal.flower(thrown, 4.13, 'Pink', 'Brass', .73)
        for angle in (.67, 2.47, 3.8, 5.62):
            for delta in (-.25, .25):
                p = shift(thrown, cos(angle+delta)*5.47, sin(angle+delta)*5.47, .05,
                          angle-pi*.5+delta)
                decal.drop(p, 'Sage', .79, 1.88, .47, .18)
    decal.draw('ChinaRose')

    def shade(a, t, offset=0):
        # Twelve bell-shaped gores stretch between the top and the scalloped frame.
        flap = .5-.5*cos(a*12)
        r = 8.27 + t*2.54 + t*t*5.97 + flap*(.44+.52*t) + offset
        return r*cos(a), r*sin(a), 55.87 - t*22.88 - 1.42*t**3*flap

    angles = around(96)
    rings = [[shade(a, i/9) for a in angles] for i in range(10)]
    rings.extend([[shade(a, i/9, -.57) for a in angles] for i in reversed(range(10))])
    loft('BellShade', rings, 'Linen', closed=True)
    welt('UpperBinding', rings[0], .93, 'Ivory', sides=8)
    welt('LowerBinding', rings[9], .85, 'Terracotta', sides=8)
    welt('Tailoring', [shade(a, .94, .08) for a in angles], .4, 'Ivory')
    for a in around(12):
        c.pipe('ShadeRib', [shade(a, j/4) for j in range(5)], .23, 'Ivory', steps=3, sides=6)
    # The bridge and finial are visible inside the shade from overhead.
    for a in around(3):
        c.pipe('Bridge', [(0, 0, 49.7), (4*cos(a), 4*sin(a), 50.3),
                          (8.61*cos(a), 8.61*sin(a), 53.86)], .29, 'Brass', sides=6)
    c.cylinder('Ferrule', (0, 0, 50), 1.82, 2.26, 'Brass')
    c.sphere('Finial', (0, 0, 51.6), (3.1, 3.1, 3.35), 'Pink')
    c.pipe('Harp', [(-1.5, 0, 30), (-5.7, 0, 33.4), (-5.8, 0, 43.6), (0, 0, 49.7),
                    (5.8, 0, 43.6), (5.7, 0, 33.4), (1.5, 0, 30)], .29, 'Brass', sides=6)
    c.pipe('Switch', [(1, 0, 35.2), (11.74, 0, 34.5), (12.81, 0, 31), (12.81, 0, 23.2)],
           .15, 'Brass', steps=5, sides=6)
    for i in range(8):
        c.sphere('ChainBall', (12.81, 0, 23.7+i*.93), (.48, .48, .48),
                 'Brass', segments=8, rings=4)
    c.sphere('Pull', (12.81, 0, 22.24), (2.35, 2.35, 3.76), 'Pink')
    c.ring('PullBand', (12.81, 0, 23.63), .75, .28, 'Brass', segments=16, sides=6)
    c.collision((0, 0, 28), (26, 26, 56))
    c.end()


def ellipse_angles(rx, ry, samples):
    # A constant length of trim per scallop, even at the ends of an oval.
    angles = []
    distances = [0]
    for j in range(samples*8):
        a = tau*(j+.5)/(samples*8)
        distances.append(distances[-1]+sqrt((rx*sin(a))**2+(ry*cos(a))**2))
    i = 0
    for j in range(samples):
        goal = distances[-1]*j/samples
        while distances[i+1] < goal:
            i += 1
        t = (goal-distances[i])/(distances[i+1]-distances[i])
        angles.append((i+t)*tau/(samples*8))
    return angles


def rug(name, rx, ry, lobes):
    c.begin(name)
    n = lobes*8
    angles = ellipse_angles(rx, ry, n)

    def point(a, inset, z):
        nx, ny = cos(a)/rx, sin(a)/ry
        d = sqrt(nx*nx+ny*ny)
        return rx*cos(a)-inset*nx/d, ry*sin(a)-inset*ny/d, z

    def rim(inset, z, height=0):
        return [point(a, inset+height*.5*(1-cos(tau*i/8)), z) for i, a in enumerate(angles)]

    # Sculpted lace base, raised coral pile and rows of couched thread.
    loft('ScallopedLace', [rim(4.94, 0, 2), rim(.88, .04, 3.24), rim(0, .42, 3.24),
                           rim(.16, .91, 3.24), rim(.88, 1.08, 3.24),
                           rim(5.5, 1.1, 1.51), rim(11, 1.1)], 'Lace')
    loft('Carpet', [rim(10.08, .77), rim(9.04, 1.05), rim(9.74, 1.24), rim(11.2, 1.31)], 'Rug')
    welt('BlanketStitch', rim(1.12, 1.095, 3.16), .77, 'Ivory', flat=.36)
    welt('Ribbon', rim(7.95, 1.15), 1.32, 'Terracotta', flat=.15)
    welt('InnerCord', rim(10.14, 1.27), .82, 'Ivory', flat=.23)
    welt('ChainStitch', rim(15.06, 1.3), .64, 'Ivory', flat=.22)
    trim = Inlay()
    for i in range(lobes):
        a = angles[8*i]
        angle = atan2(ry*cos(a), -rx*sin(a))
        motif = plane(point(a, 4.76, 1.11), (0, 0, angle))
        for s in (-1, 1):
            trim.drop(shift(motif, 1.91*s, 0, 0, -.78*s), 'Terracotta', .81, 2.14, .22, -.35, 7)
        trim.drop(shift(motif, 0, -.96), 'Pink', .84, 1.06, .24, steps=7)
        for k in (0, 4):
            alpha = angles[8*i+k]
            p = plane(point(alpha, 12.64, 1.3), (0, 0, atan2(ry*cos(alpha), -rx*sin(alpha))))
            trim.drop(p, 'Ivory', 1.44, .73, .18, steps=6)
    trim.draw('LaceKnots')
    c.collision((0, 0, .7), (1.61*rx, 1.61*ry, 1.4))
    c.end()


def floor_cushion():
    c.begin('FloorCushion')
    plush('BoxCushion', (0, 0, 10.6), (54.2, 58.4, 21.2), power=5,
          tuft=[(x, y) for x in (-9, 9) for y in (-10.2, 10.2)],
          draw=3.72, trim='Linen', trim_size=.79, pitch=6.7, n=96, corner=.102, puff=.56)
    patch = Inlay()
    patch.berry(lambda u, v, h: (u, v, 21.15-.006*(u*u+v*v)+h), 4.5, .74)
    patch.draw('BerryEmbroidery')
    for s in (-1, 1):
        c.pipe('TieLoop', [(s*18.4, 26.6, 10.7), (s*19, 30.7, 10.2),
                           (s*21.6, 30.4, 9.95), (s*22.5, 24.5, 10.7)],
               .77, 'Linen', sides=7)
    c.collision((0, 0, 10.4), (53, 55, 20.8))
    c.end()


def build():
    dining_table()
    stool()
    sofa()
    coffee_table()
    nightstand()
    bedside_lamp()
    bedroom_cabinet()
    rug('RoundRug', 92.5, 92.5, 36)
    rug('OvalRug', 117.5, 75, 40)
    floor_cushion()
