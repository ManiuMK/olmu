#!/usr/bin/env python3
# Sklada logotypy marek z tools/marki/*.svg (simple-icons, CC0) w czcionke ikon src/fonts/Marki.ttf.
# pip install fonttools; python3 tools/make_marki.py
import os, re
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.recordingPen import RecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Kolejnosc = kod znaku od U+E001; ta sama lista jest w brandMark() w src/panels.h.
MARKS = ["ferrari", "porsche", "toyota", "bmw", "cadillac", "astonmartin", "peugeot", "lamborghini", "chevrolet", "mclaren", "ford", "mercedes"]
W, H, MID = 1500, 900, 300  # najwieksze pole znaku (em = 1000) i jego srodek w pionie

glyphs, cmap = {".notdef": TTGlyphPen(None).glyph()}, {}
for i, name in enumerate(MARKS):
    d = re.search(r'<path d="([^"]+)"', open(f"{ROOT}/tools/marki/{name}.svg").read())[1]
    if name == "mclaren": d = d[:d.lower().index("z") + 1]  # sam znaczek, bez napisu
    rec = RecordingPen(); parse_path(d, rec)
    box = BoundsPen(None); rec.replay(box); x0, y0, x1, y1 = box.bounds
    k = min(W / (x1 - x0), H / (y1 - y0))
    pen = TTGlyphPen(None)
    rec.replay(TransformPen(Cu2QuPen(pen, 1.0), (k, 0, 0, -k, W / 2 - k * (x0 + x1) / 2, MID + k * (y0 + y1) / 2)))
    glyphs[name] = pen.glyph(); cmap[0xE001 + i] = name
glyphs["space"] = TTGlyphPen(None).glyph(); cmap[0x20] = "space"
order = [".notdef", "space"] + MARKS
fb = FontBuilder(1000, isTTF=True)
fb.setupGlyphOrder(order); fb.setupCharacterMap(cmap); fb.setupGlyf(glyphs)
fb.setupHorizontalMetrics({g: (W, getattr(fb.font["glyf"][g], "xMin", 0) or 0) for g in order})
fb.setupHorizontalHeader(ascent=800, descent=-200)
# Komplet nazw 1-6: bez identyfikatora (3) i wersji (5) Windows w ogole nie wczytuje czcionki, choc Wine tak.
fb.setupNameTable({"familyName": "LMU Marki", "styleName": "Regular", "uniqueFontIdentifier": "LMU Marki 1.0", "fullName": "LMU Marki", "version": "Version 1.000", "psName": "LMUMarki"})
# Strony kodowe i zakresy jak w Barlow: bez nich Windows z polskim zestawem znakow po cichu bierze inna czcionke.
fb.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200, version=4, fsSelection=0x40,
            ulCodePageRange1=0x93, ulUnicodeRange1=0x7, ulUnicodeRange2=0x10000000)
fb.setupPost()
fb.save(f"{ROOT}/src/fonts/Marki.ttf")
print("Marki.ttf:", os.path.getsize(f"{ROOT}/src/fonts/Marki.ttf"), "bajtow")
