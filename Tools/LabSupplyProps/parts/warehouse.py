"""Reusable freight supports and sealed cargo in millimeters."""
from _profiles import (
    FRAME, STEEL, BASIN, OAK, TAPE, LATCH, SHIPPING, LID, ENAMEL, HANDLE,
    PLAIN_CARD, KRAFT, prism, rim, loft, slab, hull, asset,
)


def pallet():
    parts, boxes = [], []
    # Longitudinal base battens, nine bearing blocks and three cross boards.
    for i,x in enumerate((-519,0,519)):
        grain = (OAK,.06,i*.17,.94,i*.17+.26,1)
        parts.append(slab(x-81,-500,0,x+81,500,24,grain))
        boxes.append(hull(x-81,-500,0,x+81,500,24))
        for y in (-423,0,423):
            parts.append(slab(x-77,y-71,24,x+77,y+71,100,(OAK,.17,.24,.56,.50)))
            boxes.append(hull(x-77,y-71,24,x+77,y+71,100))
    for y in (-423,0,423):
        parts.append(slab(-600,y-77,100,600,y+77,122,(OAK,.04,.16,.96,.32)))
    # Alternating wide and narrow slats, with grain following each board.
    x=-600
    for i,width in enumerate((184,130,142,174,142,130,184)):
        t=(.03,.36,.65,.18,.48,.78,.23)[i]
        top=(OAK,.02,t,.98,t+.175,1 if i%2 else 3)
        parts.append(slab(x,-500,122,x+width,500,150,(OAK,.15,t,.39,t+.14),
                          clip=7 if i in (0,6) else 0,top=top,left=top,right=top))
        x+=width+19
    assert x-19 == 600
    boxes.append(hull(-600,-500,100,600,500,150))
    return asset('Pallet','Seven-board pallet',(1200,1000,150),parts,boxes,
                 'Four-way entry with 76 mm clear height. Continuous deck collision for stacking.')


def supply_case():
    # The seam on the latch graphic follows the physical lid joint at 302 mm.
    sizes=[(11,278,178),(32,291,191),(291,291,191),(298,286,186),
           (309,294,194),(378,294,194),(390,282,182)]
    rings=[rim(-x,-y,x,y,z,17) for z,x,y in sizes]
    bands=[BASIN]
    for i in range(1,5):
        lo=(sizes[i][0]-32)/346
        hi=(sizes[i+1][0]-32)/346
        skin=(LATCH,0,lo,1,hi)
        bands.append({'*':(FRAME if i==3 else ENAMEL),0:skin,4:skin})
    bands.append(STEEL)
    parts=[loft(rings,bands,FRAME,LID)]
    for sign in (-1,1):
        # A recessed grip plate inset below the rim on each short side.
        x0,x1=sorted([sign*291,sign*295])
        parts.append(slab(x0,-103,139,x1,103,225,FRAME,right=HANDLE,left=HANDLE))
        for sy in (-1,1):
            outline=[(sign*x,sy*y) for x,y in
                     ((227,139),(300,139),(300,186),(286,200),(227,200))]
            for lo,hi in ((0,57),(313,400)):
                parts.append(prism(outline,lo,hi,FRAME,end=BASIN))
    return asset('SupplyCrate','Sealed transit case',(600,400,400),parts,
                 [hull(-300,-200,0,300,200,400)],
                 'Corner shoes and upper guards define the 400 mm stack pitch.')


def cartons():
    parts, boxes = [], []
    # Three folded cartons. Folded edges surround the atlas-mapped tape.
    for i,(x0,y0,x1,y1,h) in enumerate([(-500,-350,-38,142,508),
                                        (-24,-21,500,350,700),(4,-344,361,-38,312)]):
        face = SHIPPING if i!=1 else PLAIN_CARD
        side = SHIPPING if i==1 else KRAFT
        cover = (TAPE,.0,.0,1.,1.,1) if i!=1 else (TAPE,.0,.0,1.,1.,0)
        parts.append(loft([rim(x0,y0,x1,y1,0,9),rim(x0,y0,x1,y1,h-11,9),
                           rim(x0+6,y0+6,x1-6,y1-6,h,5)],
                          [{'*':KRAFT,0:face,2:side,4:PLAIN_CARD,6:side},
                           PLAIN_CARD],KRAFT,cover))
        boxes.append(hull(x0,y0,0,x1,y1,h))
    return asset('BoxBundle','Three freight cartons',(1000,700,700),parts,boxes,
                 'Single 1000 by 700 mm pallet load with individually colliding cartons.')


def assets():
    return [pallet(),supply_case(),cartons()]
