#!/usr/bin/env python3
"""Generate an original geometric TrueType test font, no external font input.

The deliberately simple outline O has exact pixel coverage at 16/32 ppem;
A has a diagonal edge and counter, exercising true grayscale rasterization.
The fixture source and resulting original geometry may be freely reused.
"""
from pathlib import Path
import sys
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

def glyph(contours):
    p=TTGlyphPen(None)
    for points in contours:
        p.moveTo(points[0])
        for point in points[1:]: p.lineTo(point)
        p.closePath()
    return p.glyph()

outer=[(128,128),(128,896),(896,896),(896,128)] # clockwise
hole=[(384,384),(640,384),(640,640),(384,640)] # counter-clockwise
triangle=[(128,128),(512,896),(896,128)]
tri_hole=[(384,384),(640,384),(512,640)]
glyphs={'.notdef':glyph([outer]),'space':glyph([]),'O':glyph([outer,hole]),'A':glyph([triangle,tri_hole])}
fb=FontBuilder(1024,isTTF=True)
fb.setupGlyphOrder(list(glyphs))
fb.setupCharacterMap({0x20:'space',0x41:'A',0x4f:'O'})
fb.setupGlyf(glyphs)
fb.setupHorizontalMetrics({'.notdef':(1024,128),'space':(512,0),'O':(1024,128),'A':(1024,128)})
fb.setupHorizontalHeader(ascent=896,descent=-128)
fb.setupNameTable({'familyName':'Dunit Grid Witness','styleName':'Regular','uniqueFontIdentifier':'DunitGridWitness-1','fullName':'Dunit Grid Witness Regular','psName':'DunitGridWitness-Regular','version':'Version 1.0','copyright':'Original generated geometric test fixture, CC0-1.0.'})
fb.setupOS2(sTypoAscender=896,sTypoDescender=-128,usWinAscent=896,usWinDescent=128)
fb.setupPost()
fb.setupMaxp()
fb.font.recalcTimestamp=False
# Fixed valid OpenType epoch seconds, no current time/path in bytes.
fb.font['head'].created=3786912000
fb.font['head'].modified=3786912000
fb.save(Path(sys.argv[1]))
