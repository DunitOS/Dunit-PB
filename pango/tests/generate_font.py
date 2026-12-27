#!/usr/bin/env python3
"""Generate original geometric TTF, CC0-1.0; no downloaded font data."""
import argparse
from pathlib import Path
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString


def glyph(contours):
    p = TTGlyphPen(None)
    for contour in contours:
        p.moveTo(contour[0])
        for point in contour[1:]:
            p.lineTo(point)
        p.closePath()
    return p.glyph()


def rectangle(x, y, w, h):
    return [(x,y), (x+w,y), (x+w,y+h), (x,y+h)]


def make(path):
    contours = {
        ".notdef": [rectangle(20,0,350,500)],
        "A": [[(0,0),(240,700),(480,0)]],
        "V": [[(0,700),(240,0),(480,700)]],
        "space": [],
        "f": [rectangle(30,0,100,620), rectangle(0,475,280,80)],
        "i": [rectangle(50,0,90,480), rectangle(50,580,90,90)],
        "fi": [rectangle(30,0,100,620), rectangle(0,475,280,80), rectangle(300,0,90,480), rectangle(300,580,90,90)],
        "eacute": [rectangle(30,0,420,420), [(260,510),(330,680),(420,680),(340,510)]],
    }
    advance = {".notdef":500,"A":600,"V":600,"space":300,"f":320,"i":260,"fi":550,"eacute":500}
    order = list(contours)
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap({65:"A",86:"V",32:"space",102:"f",105:"i",0xe9:"eacute"})
    fb.setupGlyf({name:glyph(cs) for name,cs in contours.items()})
    fb.setupHorizontalMetrics({name:(advance[name], min((x for c in cs for x,y in c),default=0)) for name,cs in contours.items()})
    fb.setupHorizontalHeader(ascent=800,descent=-200)
    fb.setupNameTable({"familyName":"Dunit Geometry Fixture","styleName":"Regular","uniqueFontIdentifier":"DunitGeometryFixture-1.0","fullName":"Dunit Geometry Fixture Regular","psName":"DunitGeometryFixture-Regular","version":"Version 1.0","copyright":"CC0-1.0 original geometric test fixture"})
    fb.setupOS2(sTypoAscender=800,sTypoDescender=-200,usWinAscent=800,usWinDescent=200)
    fb.setupPost()
    addOpenTypeFeaturesFromString(fb.font,"""
        languagesystem DFLT dflt;
        languagesystem latn dflt;
        feature liga { sub f i by fi; } liga;
        feature kern { pos A V -90; } kern;
    """)
    fb.font.recalcTimestamp=False
    fb.font["head"].created=fb.font["head"].modified=2082844800
    fb.save(path)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("output",type=Path)
    p.add_argument("header",type=Path)
    args=p.parse_args()
    make(args.output)
    b=args.output.read_bytes()
    args.header.write_text("/* Generated CC0 geometric font data. */\nstatic const unsigned char font_bytes[] = {\n"+"\n".join("  "+",".join(str(x) for x in b[i:i+16])+"," for i in range(0,len(b),16))+"\n};\n")

if __name__=="__main__": main()
