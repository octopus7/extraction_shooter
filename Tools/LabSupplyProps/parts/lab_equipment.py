"""Lab fittings. Chambers and wells are continuous, closed shells."""
from _profiles import (
    FRAME, TEAL, STEEL, DOORS, METERS, DISPLAY, GRILLE, RUBBER, BASIN, ENAMEL,
    SCUFF, WARNING, HANDLE, VENT, rect, ring, rim, loft, prism, slab,
    sweep, pan, drum, hull, asset,
)


def controller():
    # Narrow gasket between the instrument door and the folded back box.
    profiles = [(0,278,18,782),(-18,298,2,798),(-149,298,2,798),
                (-155,286,12,787),(-162,300,0,800),(-186,300,0,800),(-200,284,16,784)]
    rings = [ring(rect(-w,z0,w,z1,14),y,'XZ') for y,w,z0,z1 in profiles]
    shell = loft(rings,[BASIN,ENAMEL,FRAME,RUBBER,SCUFF,STEEL],FRAME,METERS)
    # Two banks of louvres and the triangle are UV regions on a single flush top.
    top = shell[1][1+8+4]
    a,b,c,d = top
    shell[1].pop(13)
    shell[2].pop(13)
    def between(u,v,t):
        point=tuple((1-t)*p+t*q for p,q in zip(shell[0][u],shell[0][v]))
        shell[0].append(point)
        return len(shell[0])-1
    pairs=[(a,d)]+[(between(a,b,t),between(d,c,t)) for t in (.38,.62)]+[(b,c)]
    # Insert the same edge vertices into adjacent faces, avoiding T junctions.
    for i,f in enumerate(shell[1]):
        for first,last,mids in [(b,a,[pairs[2][0],pairs[1][0]]),(d,c,[pairs[1][1],pairs[2][1]])]:
            if first in f and last in f:
                j=f.index(first)+1
                assert f[j%len(f)]==last
                f=f[:j]+tuple(mids)+f[j:]
        shell[1][i]=f
    for ((p,q),(r,s)),paint in zip(zip(pairs,pairs[1:]),[VENT,WARNING,VENT]):
        shell[1].append((p,r,s,q))
        shell[2].append(paint)
    return asset('ControlBox','Meter enclosure',(600,200,800),[shell],
                 [hull(-300,-200,0,300,0,800)],
                 'Mount rear-bottom pivot flush to wall. Vents and warning also visible from above.')


def analyzer():
    # Pedestal with two service covers. The deck projects beyond the intake.
    parts = [slab(-565,-360,0,565,360,72,FRAME,clip=24),
             slab(-577,-370,72,577,377,609,BASIN,clip=18)]
    for x in (-279,279):
        parts.append(slab(x-276,-381,78,x+276,-370,602,ENAMEL,front=SCUFF))
        hx=x+(-185 if x<0 else 185)
        parts.append(slab(hx-56,-387,143,hx+56,-381,197,FRAME,front=HANDLE))
    parts.append(loft([rim(-588,-390,588,390,609,17),rim(-600,-400,600,400,626,24),
                       rim(-600,-400,600,400,716,24),rim(-583,-385,583,385,735,18)],
                      [BASIN,TEAL,STEEL],FRAME,TEAL))
    # Back, two jambs, ceiling and inner lining all emerge from the same rings.
    def port(w,z0,z1,y,cut):
        return ring(rect(-w,z0,w,z1,cut),y,'XZ')
    parts.append(loft([port(570,735,1110,379,16),port(570,735,1110,-311,16),
                       port(553,735,1099,-331,14),port(359,752,1076,-331,22),
                       port(340,765,1055,-309,17),port(340,765,1055,182,17)],
                      [{'*':ENAMEL,2:SCUFF,6:SCUFF},STEEL,ENAMEL,FRAME,BASIN],ENAMEL,RUBBER))
    parts.append(pan(-268,-365,268,135,765,780,817,12,22,FRAME))
    # Profile of the raked keypad fascia. UV6 belongs on the inclined face only.
    profile=[(-311,1110),(379,1110),(379,1482),(357,1500),
             (-76,1500),(-100,1489),(-333,1144)]
    parts.append(prism(profile,-570,570,ENAMEL,plane='YZ',start=GRILLE,end=GRILLE,
                       edges={2:STEEL,3:SCUFF,4:STEEL,5:DISPLAY,6:BASIN}))
    boxes = [hull(-591,-384,0,591,389,735),hull(-570,-331,735,-340,379,1110),
             hull(340,-331,735,570,379,1110),hull(-340,182,735,340,379,1110),
             hull(-340,-365,735,340,182,780),hull(-569,-318,1055,569,378,1260),
             hull(-569,-152,1260,569,378,1500)]
    return asset('Analyzer','Benchtop analyzer on plinth',(1200,800,1500),parts,boxes,
                 'Tapered sample chamber, sliding pan silhouette and raked optical console.')


def sink():
    # Cabinet shell terminates at the seat of the counter. Basin lips are
    # concentric profiles with a leftward offset and a narrower floor.
    parts = [slab(-753,-303,0,753,316,83,FRAME,clip=16)]
    outline = [rim(-782,-332,782,334,83,13),rim(-782,-332,782,334,841,13),
               rim(-800,-350,800,350,841,16),rim(-800,-350,800,350,887,16),
               rim(-790,-340,790,340,900,13),rim(-687,-247,-33,208,900,45),
               rim(-673,-233,-47,194,895,38),rim(-662,-222,-58,183,874,32),
               rim(-633,-193,-87,154,674,32),rim(-614,-174,-106,135,650,24)]
    parts.append(loft(outline,[{'*':ENAMEL,0:DOORS},FRAME,SCUFF,STEEL,STEEL,BASIN,
                               STEEL,BASIN,STEEL],BASIN,BASIN))
    parts.append(prism([(308,900),(350,900),(350,993),(333,993),(308,972)],
                       -789,789,STEEL,plane='YZ',edges={4:SCUFF}))
    parts.append(sweep([(-360,261,900),(-360,261,1138),(-360,244,1171),
                        (-360,211,1184),(-360,99,1184),(-360,68,1163),
                        (-360,68,1097)],16,sides=8))
    for x in (-472,-248):
        parts.append(loft([drum(x,264,33,900),drum(x,264,21,915),drum(x,264,21,946),
                           drum(x,264,31,951),drum(x,264,31,971)],[BASIN,STEEL,FRAME,TEAL]))
    boxes=[hull(-780,-332,0,780,332,650),hull(-800,-350,650,-651,350,900),
           hull(-69,-350,650,800,350,900),hull(-651,-350,650,-69,-214,900),
           hull(-651,180,650,-69,350,900),hull(-789,308,900,789,350,993),
           hull(-378,244,900,-342,278,1200),hull(-378,52,1168,-342,244,1200)]
    return asset('Sink','Deep wash sink',(1600,700,1200),parts,boxes,
                 'Continuous 250 mm deep tapered basin with rear splash guard. Deck at 900 mm.')


def samples():
    parts = [pan(-225,-150,225,150,0,11,56,9,24)]
    boxes = [hull(-225,-150,0,225,150,56)]
    for row, heights in enumerate(((142,112,132),(190,219,177))):
        y=(-67,61)[row]
        for col,height in enumerate(heights):
            x=(col-1)*128
            r=(37,46)[row] + (3 if col==1 else 0)
            # One continuous shell includes label belt, shoulders, neck and cap.
            shape=[(r,11),(r,height-49),(r*.62,height-33),
                   (r*.62,height-26),(r*.74,height-23),(r*.74,height)]
            sections=[drum(x,y,w,z) for w,z in shape]
            front={'*':ENAMEL,5:(13,0,.05,.5,.95),6:(13,.5,.05,1,.95)}
            parts.append(loft(sections,[front,ENAMEL,STEEL,FRAME,TEAL],BASIN,TEAL))
        boxes.append(hull(-174,y-44,56,174,y+44,max(heights)))
    return asset('SampleTray','Six-vial transport tray',(450,300,219),parts,boxes,
                 'Six opaque bottles with shaped shoulders, continuous labels and teal caps.')


def assets():
    return [controller(),analyzer(),sink(),samples()]
