"""Profile-based, flat-shaded solids. Draw sections in millimeters, return meters.

Each face receives a swatch or a subrectangle on the original shared atlas.
Closed paths through a section form rolled edges, open wells and seat shells.
"""
from math import sin, cos, pi, sqrt

# Atlas UV rectangles are local to the tile, with (0, 0) at bottom left.
PAINT, FRAME, TEAL, STEEL, DOORS, METERS, DISPLAY, GRILLE = range(8)
OAK, TAPE, SHIPPING, LATCH, LID, LABEL, RUBBER, BASIN = range(8, 16)
# Narrow sampling windows in the existing worn painted panels.
ENAMEL = (5, .64, .17, .925, .425)
EDGE = (11, .085, .064, .91, .104)
SCUFF = (12, .29, .222, .707, .78)
WARNING = (5, .34, .17, .65, .46)
INDEX = (11, .31, .303, .70, .606)
VENT = (7, .10, .28, .464, .735)
KRAFT = (9, .039, .056, .954, .457)
PLAIN_CARD = (9, .06, .69, .955, .945)
HANDLE = (4, .131, .811, .368, .928)


def rect(x0, y0, x1, y1, clip=0):
    """Counter-clockwise clipped corners. Use only one segment on each bend."""
    assert x0 < x1 and y0 < y1
    if not clip:
        return [(x0,y0), (x1,y0), (x1,y1), (x0,y1)]
    assert 0 < 2*clip < min(x1-x0, y1-y0)
    return [(x0+clip,y0), (x1-clip,y0), (x1,y0+clip), (x1,y1-clip),
            (x1-clip,y1), (x0+clip,y1), (x0,y1-clip), (x0,y0+clip)]


def circle(cx, cy, radius, sides=8, phase=0):
    return [(cx+radius*cos(phase+i*2*pi/sides), cy+radius*sin(phase+i*2*pi/sides))
            for i in range(sides)]


def ring(outline, level, plane='XY'):
    if plane == 'XY':
        return [(a,b,level) for a,b in outline]
    if plane == 'XZ':
        return [(a,level,b) for a,b in outline]
    if plane == 'YZ':
        return [(level,a,b) for a,b in outline]
    raise ValueError(plane)


def drum(x, y, r, z, sides=8):
    return ring(circle(x,y,r,sides),z)


def rim(x0, y0, x1, y1, z, clip=0):
    return ring(rect(x0,y0,x1,y1,clip),z)


def loft(rings, bands, start=None, end=None):
    """Join equal-size rings. An edge dictionary with default '*' splits a band."""
    sides = len(rings[0])
    assert len(rings)-1 == len(bands) and all(len(r)==sides for r in rings)
    verts = [tuple(a / 1000 for a in p) for r in rings for p in r]
    faces = [tuple(reversed(range(sides)))]
    paint = [start if start is not None else bands[0]]
    for row, band in enumerate(bands):
        for j in range(sides):
            a = row*sides+j
            b = row*sides+(j+1)%sides
            faces.append((a,b,b+sides,a+sides))
            paint.append(band.get(j,band['*']) if isinstance(band,dict) else band)
    faces.append(tuple(range(len(verts)-sides,len(verts))))
    paint.append(end if end is not None else bands[-1])
    assert not any(isinstance(p,dict) for p in paint)
    return verts, faces, paint


def prism(poly, a, b, tile, *, plane='XY', start=None, end=None, edges=None):
    assert b>a
    return loft([ring(poly,a,plane), ring(poly,b,plane)], [{'*':tile} | (edges or {})],
                tile if start is None else start, tile if end is None else end)


def slab(x0,y0,z0,x1,y1,z1,tile, *, clip=0, top=None, bottom=None,
         front=None, back=None, right=None, left=None):
    step = 2 if clip else 1
    edges = {i*step:t for i,t in enumerate((front,right,back,left)) if t is not None}
    return prism(rect(x0,y0,x1,y1,clip),z0,z1,tile,start=bottom,end=top,edges=edges)


def sweep(path, radius, axis='X', sides=6, tile=STEEL):
    """Planar tube swept through mitred bends, with flat caps at both ends."""
    def unit(p):
        length = sqrt(sum(v*v for v in p))
        return tuple(v/length for v in p)

    dirs = [unit(tuple(y-x for x,y in zip(a,b))) for a,b in zip(path,path[1:])]
    axis_index = 'XYZ'.index(axis)
    u,v = [i for i in range(3) if i != axis_index]
    assert all(abs(d[axis_index]) < 1e-6 for d in dirs)
    rings = []
    for i,p in enumerate(path):
        before,after = dirs[max(i-1,0)],dirs[min(i,len(dirs)-1)]
        bisector = unit(tuple(a+b for a,b in zip(before,after)))
        miter = sum(a*b for a,b in zip(before,bisector))
        section = []
        for j in range(sides):
            angle = 2*pi*j/sides
            q = list(p)
            q[axis_index] += radius*cos(angle)
            q[u] -= radius*sin(angle)*bisector[v]/miter
            q[v] += radius*sin(angle)*bisector[u]/miter
            section.append(tuple(q))
        rings.append(section)
    return loft(rings,[tile]*(len(path)-1))


def pan(x0,y0,x1,y1,base,deck,lip,thickness,clip,finish=STEEL):
    """Single watertight flat-bottom tray with a hollow, folded upstand."""
    t=thickness
    rings = [rim(x0,y0,x1,y1,base,clip), rim(x0,y0,x1,y1,lip,clip),
             rim(x0+t,y0+t,x1-t,y1-t,lip,max(clip-t,2)),
             rim(x0+t,y0+t,x1-t,y1-t,deck,max(clip-t,2))]
    return loft(rings,[finish,STEEL,BASIN],FRAME,STEEL)


def hull(x0,y0,z0,x1,y1,z1):
    assert x0<x1 and y0<y1 and z0<z1
    return [[v/1000 for v in (x0,y0,z0)],[v/1000 for v in (x1,y1,z1)]]


def asset(key, label, dims, parts, boxes, notes):
    return dict(key=key,label=label,dimensions=[a/1000 for a in dims],
                parts=parts,collision=boxes,notes=notes)
