"""Utility furniture. All section and frame dimensions are in mm."""
from _profiles import (
    FRAME, TEAL, STEEL, DOORS, RUBBER, BASIN, ENAMEL, SCUFF,
    rect, ring, rim, loft, prism, slab, sweep, pan, circle, hull, asset,
)


def bench():
    # Slipped steel cover with a dark return and a polished upper fold.
    parts = [loft([rim(-794,-344,794,344,838,13), rim(-800,-350,800,350,844,16),
                   rim(-800,-350,800,350,892,16), rim(-793,-343,793,343,900,12)],
                  [FRAME,SCUFF,STEEL],BASIN,STEEL)]
    boxes = [hull(-800,-350,838,800,350,900)]
    for x in (-728,728):
        for y in (-283,283):
            # The boot, tube and top socket share one continuous extrusion.
            rings = [rim(x-w,y-w,x+w,y+w,z) for z,w in
                     [(0,32),(53,32),(742,26),(755,31),(838,31)]]
            parts.append(loft(rings,[RUBBER,ENAMEL,BASIN,STEEL]))
            boxes.append(hull(x-29,y-29,0,x+29,y+29,838))
        parts.append(slab(x-16,-257,174,x+16,257,219,FRAME,top=BASIN))
        boxes.append(hull(x-16,-257,174,x+16,257,219))
    for y in (-283,283):
        parts.append(slab(-697,y-16,762,697,y+16,838,BASIN,front=FRAME))
        parts.append(slab(-702,y-17,174,702,y+17,219,FRAME,front=TEAL,top=BASIN))
        boxes.append(hull(-702,y-17,174,702,y+17,219))
    return asset('Workbench','Steel bench',(1600,700,900),parts,boxes,
                 'Clear 900 mm worktop. Lower rails leave an open footwell.')


def rack():
    parts, boxes = [], []
    for x in (-672,672):
        for y in (-272,272):
            parts.append(slab(x-28,y-28,0,x+28,y+28,24,FRAME,top=STEEL))
            section = [(-23,-23),(23,-23),(23,-14),(-14,-14),(-14,23),(-23,23)]
            parts.append(prism([(x-a*(1 if x>0 else -1), y-b*(1 if y>0 else -1))
                                for a,b in section],24,2000,BASIN,
                               edges={0:STEEL,5:FRAME,2:ENAMEL,3:STEEL},end=STEEL))
            boxes.append(hull(x-24,y-24,0,x+24,y+24,2000))
    for z in (120,720,1320,1920):
        # Thin folded leading edges around a single rectangular load surface.
        parts.append(loft([rim(-649,-295,649,295,z-55),rim(-649,-295,649,295,z-13),
                           rim(-649,-290,649,290,z-6),rim(-649,-290,649,290,z)],
                          [{'*':FRAME,0:TEAL,2:TEAL},BASIN,STEEL],FRAME,SCUFF))
        for x in (-672,672):
            parts.append(slab(x-22,-249,z-55,x+22,249,z,FRAME,top=STEEL))
        boxes.append(hull(-694,-295,z-55,694,295,z))
    return asset('Shelf','Four-tier angle rack',(1400,600,2000),parts,boxes,
                 'Open on both sides. 1298 mm between posts. Levels at 120, 720, 1320 and 1920 mm.')


def cabinet():
    sections = [rim(-w,-d,w,d,z,cut) for z,w,d,cut in (
        (0,571,277,10), (79,571,277,10), (96,590,293,15),
        (827,590,293,15), (839,600,300,19), (889,600,300,19), (900,591,291,13))]
    body = loft(sections,[FRAME,BASIN,{'*':ENAMEL,0:DOORS},FRAME,SCUFF,STEEL],RUBBER,STEEL)
    return asset('Cabinet','Drawer and door cabinet',(1200,600,900),[body],
                 [hull(-590,-293,0,590,293,900)],
                 'Recessed kick plate, folded lid. All drawer and door lines are in the enamel atlas.')


def cart():
    parts = [pan(-400,-242,385,242,145,175,229,13,24),
             pan(-400,-242,385,242,704,735,788,13,24)]
    boxes = [hull(-400,-242,z0,385,242,z1) for z0,z1 in ((145,175),(704,735))]
    for x in (-338,338):
        for y in (-214,214):
            parts.append(slab(x-16,y-16,175,x+16,y+16,704,BASIN,front=STEEL))
            # The exposed metal yoke sits outboard of the black wheel.
            axle_y = y*.92
            parts.append(prism(circle(x,57,57,8),axle_y-19,axle_y+19,RUBBER,
                               plane='XZ',start=FRAME,end=FRAME))
            yoke = axle_y+(18 if y>0 else -31)
            parts.append(prism([(x-21,55),(x,37),(x+21,55),(x+13,145),(x-25,145)],
                               yoke,yoke+13,BASIN,plane='XZ',start=STEEL,end=STEEL))
            boxes.append(hull(x-38,y-32,0,x+38,y+32,145))
            boxes.append(hull(x-16,y-16,175,x+16,y+16,704))
    for y in (-224,224):
        parts.append(prism([(317,773),(395,773),(395,844),(369,850),(320,795)],
                           y-26,y+26,ENAMEL,plane='XZ',start=SCUFF,end=SCUFF))
    parts.append(prism(circle(377,827,23,8),-198,198,TEAL,plane='XZ'))
    boxes.append(hull(355,-244,773,400,244,850))
    return asset('Cart','Twin-pan trolley',(800,500,850),parts,boxes,
                 'Trays at 175 and 735 mm. Caster yokes face outward. Raised push bar.')


def chair():
    # Each side is a continuous bent runner. The rails flare outward at the floor.
    parts, boxes = [], []
    for x in (-197,197):
        parts.append(sweep([(x,-244,29),(x,-181,355),(x,-151,386),(x,145,386),
                            (x,178,356),(x,244,29)],15,sides=5,tile=BASIN))
        for y in (-244,244):
            parts.append(prism(circle(x,y,16),0,40,RUBBER))
            boxes.append(hull(x-16,min(y,y*.72)-14,0,x+16,max(y,y*.72)+14,390))
        parts.append(sweep([(x*.81,134,387),(x*.81,189,410),(x*.81,218,455),
                            (x*.81,232,614)],13,sides=5,tile=STEEL))
    parts.append(loft([rim(-220,-210,220,180,388,38),rim(-240,-228,240,198,405,42),
                       rim(-240,-228,240,198,433,42),rim(-225,-213,225,183,450,38)],
                      [FRAME,TEAL,TEAL],FRAME,TEAL))
    pads = [ring(rect(-w,z,w,800-t,36),y,'XZ') for w,z,t,y in
            [(195,553,14,180),(211,540,0,196),(211,540,0,244),(194,554,14,258)]]
    parts.append(loft(pads,[TEAL,TEAL,FRAME],TEAL,TEAL))
    boxes.extend([hull(-226,-217,388,226,188,450),hull(-200,180,540,200,258,800)])
    return asset('Chair','Bent tube side chair',(480,520,800),parts,boxes,
                 'Formed teal seat at 450 mm. Padded back with two exposed supports.')


def assets():
    return [bench(), rack(), cabinet(), cart(), chair()]
