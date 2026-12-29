#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
# SPDX-License-Identifier: GPL-3.0-or-later
"""Genera la tipografía de la interfaz («Jocker Sans») a partir de resources/fonts/Montserrat.ttf (OFL).

Por qué no se usa la variable directamente: Qt en FreeType abre las fuentes variables en su instancia por omisión
(Thin), y los pesos no se aplican. Aquí se crean cuatro archivos fijos, con cifras tabulares (los números no bailan) y
con los iconos de la interfaz dibujados en los códigos que ya usan los textos (🎵, 🎧, 💾…): así salen del color del
texto e iguales en todos los sistemas, en vez de los emojis de cada uno.

Uso:  pip install fonttools skia-pathops && python3 tools/build_ui_font.py
"""
import os

import pathops
from fontTools import subset
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "resources/fonts/Montserrat.ttf")
OUT = os.path.join(ROOT, "resources/fonts")
FAMILY = "Jocker Sans"
WEIGHTS = {500: "Medium", 600: "SemiBold", 700: "Bold", 900: "Black"}


def circle(x, y, r):
    return f"M{x - r} {y}A{r} {r} 0 0 1 {x + r} {y}A{r} {r} 0 0 1 {x - r} {y}Z"


def rect(x, y, w, h, r=0):
    if not r:
        return f"M{x} {y}H{x + w}V{y + h}H{x}Z"
    return (f"M{x + r} {y}H{x + w - r}A{r} {r} 0 0 1 {x + w} {y + r}V{y + h - r}A{r} {r} 0 0 1 {x + w - r} {y + h}"
            f"H{x + r}A{r} {r} 0 0 1 {x} {y + h - r}V{y + r}A{r} {r} 0 0 1 {x + r} {y}Z")


MIC = (rect(9, 3, 6, 11, 3) + "M5.5 11.5A6.5 6.5 0 0 0 18.5 11.5M12 18V21M8.5 21H15.5", "")
PAGE = "M6 3H14L18.5 7.5V21H6Z M9 11H15.5 M9 14.5H15.5"
LENS = (circle(10.5, 10.5, 6) + "M15 15L20.5 20.5", "")
GEAR = (circle(12, 12, 3) + circle(12, 12, 6.6) + "M12 2.6V5.4M12 18.6V21.4M2.6 12H5.4M18.6 12H21.4"
        "M5.35 5.35L7.3 7.3M16.7 16.7L18.65 18.65M5.35 18.65L7.3 16.7M16.7 7.3L18.65 5.35", "")
PENCIL = ("M4 20L5 15.5L16 4.5L19.5 8L8.5 19Z M13.7 6.8L17.2 10.3", "")
PLUS = ("M12 5V19M5 12H19", "")
HAND = ("M8 12V6.2A1.4 1.4 0 0 1 10.8 6.2V11M10.8 10.5V4.6A1.4 1.4 0 0 1 13.6 4.6V11M13.6 10.5V6A1.4 1.4 0 0 1 16.4 6V12"
        "M16.4 11.5V8.6A1.3 1.3 0 0 1 19 8.6V14.5A6.5 6.5 0 0 1 12.5 21C9.5 21 8 19.5 6.7 17.2L4.4 13.4"
        "A1.4 1.4 0 0 1 6.8 11.9L8 13.5", "")
CYCLE_R = ("M19 12A7 7 0 1 1 16.6 6.7M17.2 3V7.2H13", "")
CYCLE_L = ("M5 12A7 7 0 1 0 7.4 6.7M6.8 3V7.2H11", "")
NOTE = ("M9 17V5.5L19 3.5V15", circle(6.7, 17.3, 2.6) + circle(16.7, 15.3, 2.6))
CAM = (rect(3, 6.5, 12.5, 11, 2) + "M15.5 10.8L21 7.5V16.5L15.5 13.2", "")

# (trazos, rellenos) en una cuadrícula de 24 × 24, con y hacia abajo
ICONS = {
    "🎤": MIC, "🎵": NOTE, "♪": ("M10 17V4.5C11 7.5 16.5 7.5 15.5 12.5", circle(7.6, 17.3, 2.7)),
    "📱": (rect(7, 3, 10, 18, 2) + "M10.8 17.8H13.2", ""),
    "●": ("", circle(12, 12, 5)), "⬤": ("", circle(12, 12, 8)), "○": (circle(12, 12, 4.6), ""),
    "➕": PLUS, "＋": PLUS,
    "📻": (rect(3, 9, 18, 11, 2) + "M6.5 9L17 3.5" + circle(8.3, 14.5, 2.4) + "M14 13H18M14 16.3H18", ""),
    "📺": (rect(3, 5, 18, 12, 1.8) + "M8.5 20.5H15.5M12 17V20.5", ""), "🖥": (rect(3, 4, 18, 12.5, 1.5) + "M8 20.5H16M12 16.5V20.5", ""),
    "📃": (PAGE, ""), "📄": (PAGE, ""), "📋": (rect(5.5, 5, 13, 16, 1.5) + rect(9, 3, 6, 4, 1) + "M9 12H15M9 16H15", ""),
    "💡": ("M9 17C9 14.5 6 13.5 6 9.5A6 6 0 0 1 18 9.5C18 13.5 15 14.5 15 17ZM9.5 20.5H14.5", ""),
    "📁": ("M3 18.5V5.5H9.5L11.5 8H21V18.5Z", ""),
    "🙋": (circle(10.5, 8, 3.3) + "M4 20.5C4 16.5 7 14.5 10.5 14.5S17 16.5 17 20.5M17 12.5C18.8 11 19.3 8 19.3 4", ""),
    "📹": CAM, "🎬": (rect(3, 9, 18, 11, 1.2) + "M3 9L4 5L20.6 3.6L21 7.4L3 9M8.6 4.7L10.2 8.2M14 4.2L15.6 7.8", ""),
    "⬆": ("M12 20V4.5M5.5 11L12 4.5L18.5 11", ""), "⬇": ("M12 4V19.5M5.5 13L12 19.5L18.5 13", ""),
    "➡": ("M4 12H19.5M13 5.5L19.5 12L13 18.5", ""),
    "♭": ("M9 3.5V19C13 17 15.5 14.5 15.5 12.3C15.5 10 11.5 10 9 12.8", ""),
    "♯": ("M9.5 4.5V20.5M14.5 3.5V19.5M6.5 10L17.5 7.6M6.5 16.4L17.5 14", ""),
    "✕": ("M6 6L18 18M18 6L6 18", ""),
    "📡": (circle(12, 12, 1.2) + "M8.5 15.5A5 5 0 0 1 8.5 8.5M15.5 8.5A5 5 0 0 1 15.5 15.5"
           "M5.6 18.4A9 9 0 0 1 5.6 5.6M18.4 5.6A9 9 0 0 1 18.4 18.4", circle(12, 12, 1.6)),
    "⏺": (circle(12, 12, 8), circle(12, 12, 4.4)), "💿": (circle(12, 12, 9) + circle(12, 12, 2.6) + "M12 6A6 6 0 0 1 18 12", ""),
    "🗑": ("M4 6.5H20M9 6.5V3.8H15V6.5M6 6.5L7 20.5H17L18 6.5M10 10.5V16.5M14 10.5V16.5", ""),
    "🔗": ("M10 14A4 4 0 0 1 10 8.4L13 5.4A4 4 0 0 1 18.6 11L17 12.6M14 10A4 4 0 0 1 14 15.6L11 18.6A4 4 0 0 1 5.4 13L7 11.4", ""),
    "🔁": ("M4 11V9.5A3 3 0 0 1 7 6.5H19.5M16.5 3.5L19.5 6.5L16.5 9.5M20 13V14.5A3 3 0 0 1 17 17.5H4.5M7.5 14.5L4.5 17.5L7.5 20.5", ""),
    "🔀": ("M3.5 7H7L16 17H20M17 14L20 17L17 20M3.5 17H7L9.3 14.4M13.6 9.6L16 7H20M17 4L20 7L17 10", ""),
    "🔄": CYCLE_R, "↻": CYCLE_R, "⟳": CYCLE_R, "↺": CYCLE_L, "⟲": CYCLE_L,
    "⤒": ("M5 4H19M12 20V8.5M6.5 14L12 8.5L17.5 14", ""), "⇪": ("M12 16V4.5M6.5 10L12 4.5L17.5 10M5 20H19", ""),
    "🧠": ("M12 4.5V19.5M12 6A2.8 2.8 0 0 0 6.8 6.6A3.2 3.2 0 0 0 4.5 11.8A3.4 3.4 0 0 0 6.6 17.4A2.9 2.9 0 0 0 12 18"
           "M12 6A2.8 2.8 0 0 1 17.2 6.6A3.2 3.2 0 0 1 19.5 11.8A3.4 3.4 0 0 1 17.4 17.4A2.9 2.9 0 0 1 12 18"
           "M8 11.5H12M12 14H16", ""),
    "⏩": ("", "M3 5.5L12 12L3 18.5ZM12 5.5L21 12L12 18.5Z"), "⏭": ("", "M4 5.5L14.5 12L4 18.5Z" + rect(16.5, 5.5, 3, 13)),
    "⏹": ("", rect(6, 6, 12, 12, 1)), "⏻": ("M12 3V11.5M7.3 6.3A8 8 0 1 0 16.7 6.3", ""),
    "❚": ("", rect(8.5, 3.5, 6.5, 17, 1)),
    "⚙": GEAR, "✏": PENCIL, "✎": PENCIL, "✍": PENCIL,
    "🐞": (rect(7.5, 8, 9, 12, 4.5) + "M12 8V20M9 7.5A3 3 0 0 1 15 7.5M7.5 13H4M20 13H16.5M7.8 10L5 7.5M16.2 10L19 7.5M7.8 16.5L5 19M16.2 16.5L19 19", ""),
    "🎆": ("M12 3V8M12 16V21M3 12H8M16 12H21M5.6 5.6L9 9M15 15L18.4 18.4M5.6 18.4L9 15M15 9L18.4 5.6", ""),
    "✨": ("", "M10 4L12 11L19 13L12 15L10 22L8 15L1 13L8 11ZM18.5 2L19.4 5.1L22.5 6L19.4 6.9L18.5 10L17.6 6.9L14.5 6L17.6 5.1Z"),
    "♾": ("M12 12C10 9 8.5 8 6.7 8A4 4 0 0 0 6.7 16C8.5 16 10 15 12 12C14 9 15.5 8 17.3 8A4 4 0 0 1 17.3 16C15.5 16 14 15 12 12Z", ""),
    "🔎": LENS, "🔍": LENS,
    "📷": ("M3 7.5H7.5L9 5H15L16.5 7.5H21V19H3Z" + circle(12, 13, 3.6), ""),
    "⇄": ("M4 8H20M16.5 4.5L20 8L16.5 11.5M20 16H4M7.5 12.5L4 16L7.5 19.5", ""),
    "💾": ("M4 4H16.5L20 7.5V20H4ZM8 4V9H15V4M7.5 20V13.5H16.5V20", ""),
    "🎧": ("M4 16V12.5A8 8 0 0 1 20 12.5V16", rect(3, 13.5, 4.6, 7, 1.6) + rect(16.4, 13.5, 4.6, 7, 1.6)),
    "▸": ("", "M8 5.5L17.5 12L8 18.5Z"), "◂": ("", "M16 5.5L6.5 12L16 18.5Z"), "▾": ("", "M5.5 8.5H18.5L12 17Z"),
    "🎛": ("M6 3.5V20.5M12 3.5V20.5M18 3.5V20.5", rect(3.5, 13, 5, 3.4, .8) + rect(9.5, 6.5, 5, 3.4, .8) + rect(15.5, 11, 5, 3.4, .8)),
    "⚡": ("", "M13.5 2.5L5 13.5H10.8L9.5 21.5L19 9.8H12.8Z"),
    "🔌": ("M9 3V8M15 3V8M6 8H18V11.5A6 6 0 0 1 6 11.5ZM12 17.5V21.5", ""),
    "🥁": ("M4 10.5C4 8 20 8 20 10.5V17C20 20.5 4 20.5 4 17ZM4 10.5C4 13.3 20 13.3 20 10.5M8 12.5V19M16 12.5V19M12 9.5L19 3.5", ""),
    "🤖": (rect(4.5, 8, 15, 11.5, 2.5) + "M12 8V4.5M2.5 12.5V15.5M21.5 12.5V15.5M9.5 16H14.5", circle(12, 3.9, 1.5) + circle(9, 12.3, 1.4) + circle(15, 12.3, 1.4)),
    "🔊": ("M15.5 9A4.2 4.2 0 0 1 15.5 15M18 6.2A8 8 0 0 1 18 17.8", "M3 9H7L12 4.8V19.2L7 15H3Z"),
    "⏰": (circle(12, 13, 7.2) + "M12 9V13L14.8 14.8M3.5 7L7 4M20.5 7L17 4", ""), "🕘": (circle(12, 12, 8.5) + "M12 6.8V12H7.8", ""),
    "🎯": (circle(12, 12, 8.8) + circle(12, 12, 4.8), circle(12, 12, 1.8)),
    "⌖": (circle(12, 12, 5.5) + "M12 2.5V9M12 15V21.5M2.5 12H9M15 12H21.5", ""),
    "🎨": ("M12 3.5A8.5 8.5 0 1 0 12 20.5C14.2 20.5 13.6 18.4 13.2 17.3C12.6 15.6 13.6 14.6 15.2 14.6H18C19.6 14.6 20.5 13.5 20.5 11.8C20.5 7 16.7 3.5 12 3.5Z",
           circle(7.8, 11.5, 1.3) + circle(10.8, 7.8, 1.3) + circle(15.3, 8.6, 1.3)),
    "🔥": ("M12.5 3C13 7 18 9 18 14.5A6 6 0 0 1 6 14.5C6 12 7.3 10.6 8.3 9.2C8.8 11 9.6 11.6 10.4 11.8C10 8.5 10.8 5 12.5 3Z", ""),
    "⬛": ("", rect(4.5, 4.5, 15, 15, 1.5)), "⛶": ("M4 9V4H9M15 4H20V9M20 15V20H15M9 20H4V15", ""),
    "🔔": ("M5 17.5C6.8 15.5 6.5 13 6.5 10.5A5.5 5.5 0 0 1 17.5 10.5C17.5 13 17.2 15.5 19 17.5ZM12 5V3M10 20.5H14", ""),
    "🎹": (rect(3, 5, 18, 14, 1.2) + "M9 13V19M15 13V19", rect(7.6, 5, 2.8, 8) + rect(13.6, 5, 2.8, 8)),
    "✋": HAND, "⚠": ("M12 4L21 19.5H3ZM12 10V14.2", circle(12, 16.8, 1)),
    "⏳": ("M6 3.5H18M6 20.5H18M7.5 3.5C7.5 9 16.5 15 16.5 20.5M16.5 3.5C16.5 9 7.5 15 7.5 20.5", ""),
    "⋯": ("", circle(5, 12, 1.7) + circle(12, 12, 1.7) + circle(19, 12, 1.7)),
    "🌐": (circle(12, 12, 8.8) + "M3.2 12H20.8M12 3.2C7.5 8 7.5 16 12 20.8M12 3.2C16.5 8 16.5 16 12 20.8", ""),
    "♥": ("", "M12 20.5L4.4 13C1.5 9.8 3.4 4.8 7.6 4.8C9.6 4.8 11 5.9 12 7.6C13 5.9 14.4 4.8 16.4 4.8C20.6 4.8 22.5 9.8 19.6 13Z"),
    "▶": ("", "M6 4L20 12L6 20Z"), "◀": ("", "M18 4L4 12L18 20Z"), "■": ("", rect(5, 5, 14, 14, 1)),
}
SMALL = {"♭", "♯", "♪", "▸", "◂", "▾", "●", "○"}   # van pegados a letras: avance más corto
NARROW = {"❚": (460, -230)}
KEEP = list(range(0x20, 0x180)) + [0x2B, 0x2010, 0x2011, 0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2020,
        0x2022, 0x2026, 0x2030, 0x2039, 0x203A, 0x20AC, 0x2122, 0x2190, 0x2191, 0x2192, 0x2193, 0x2212, 0x2248, 0x2260,
        0x2264, 0x2265, 0x25B2, 0x25BC, 0x25CF]


def icon_glyph(strokes, fills, weight, scale=43.0, dx=0):
    """Une trazos y rellenos y los pasa a contornos TrueType (caja de 24 → 1032 unidades, centrada en las mayúsculas)."""
    out = pathops.Path()
    if strokes:
        p = pathops.Path()
        parse_path(strokes, p.getPen())
        p.stroke({500: 1.7, 600: 1.8, 700: 1.95, 900: 2.2}[weight], pathops.LineCap.ROUND_CAP, pathops.LineJoin.ROUND_JOIN, 4)
        p.convertConicsToQuads()
        p.simplify()
        out = pathops.op(out, p, pathops.PathOp.UNION)
    if fills:
        q = pathops.Path()
        parse_path(fills, q.getPen())
        q.convertConicsToQuads()
        q.simplify()
        out = pathops.op(out, q, pathops.PathOp.UNION)
    out.simplify(clockwise=True)
    pen = TTGlyphPen(None)
    from fontTools.pens.transformPen import TransformPen
    # y=12 queda a media altura de mayúscula (350)
    out.draw(TransformPen(Cu2QuPen(pen, 1.0), (scale, 0, 0, -scale, 44 + dx, 350 + 12 * scale)))
    return pen.glyph()


def build(weight, name):
    f = TTFont(SRC)
    f = instancer.instantiateVariableFont(f, {"wght": weight}, inplace=False)
    cmap = f.getBestCmap()
    opt = subset.Options()
    opt.layout_features = ["kern", "mark", "mkmk", "ccmp", "locl"]
    opt.glyph_names = True
    opt.notdef_outline = True
    opt.name_IDs = ["*"]
    order = f.getGlyphOrder()
    # cifras tabulares por omisión
    for t in f["cmap"].tables:
        for d, g in zip(range(0x30, 0x3A), "zero one two three four five six seven eight nine".split()):
            if d in t.cmap and g + ".tf" in order:
                t.cmap[d] = g + ".tf"
    s = subset.Subsetter(opt)
    s.populate(unicodes=[u for u in KEEP if u in cmap])
    s.subset(f)

    glyf, hmtx = f["glyf"], f["hmtx"]
    names = list(f.getGlyphOrder())
    seen = {}
    maps = {}
    for ch, (st, fi) in ICONS.items():
        gn = seen.get((st, fi, ch in SMALL, ch in NARROW))
        if gn is None:
            gn = "icon%04X" % ord(ch)
            seen[(st, fi, ch in SMALL, ch in NARROW)] = gn
            adv, dx = NARROW.get(ch, (800, -160) if ch in SMALL else (1120, 0))
            glyf[gn] = icon_glyph(st, fi, weight, dx=dx)
            g = glyf[gn]
            g.recalcBounds(glyf)
            hmtx[gn] = (adv, getattr(g, "xMin", 0))
            names.append(gn)
        maps[ord(ch)] = gn
    f.setGlyphOrder(names)
    f["maxp"].numGlyphs = len(names)
    from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
    full = dict(f.getBestCmap())
    full.update(maps)
    full[0xFE0F] = full[0x200D] = "iconvs"     # selectores invisibles
    glyf["iconvs"] = TTGlyphPen(None).glyph()
    hmtx["iconvs"] = (0, 0)
    f.setGlyphOrder(names + ["iconvs"] if "iconvs" not in names else names)
    tabs = []
    for fmt, pid, eid in ((4, 0, 3), (12, 0, 4), (4, 3, 1), (12, 3, 10)):
        t = CmapSubtable.newSubtable(fmt)
        t.platformID, t.platEncID, t.language = pid, eid, 0
        t.format = fmt
        t.cmap = {k: v for k, v in full.items() if fmt == 12 or k < 0x10000}
        tabs.append(t)
    f["cmap"].tables = tabs

    n = f["name"]
    ps = "JockerSans-" + name
    for r in list(n.names):
        if r.nameID in (16, 17, 21, 22, 25) or r.nameID > 25:
            n.removeNames(nameID=r.nameID)
    for i, v in {1: FAMILY, 2: name, 3: "1.0;JMX;" + ps, 4: f"{FAMILY} {name}", 6: ps,
                 10: "Montserrat (OFL 1.1) con cifras tabulares e iconos de Jocker-MX"}.items():
        n.setName(v, i, 3, 1, 0x409)
        n.setName(v, i, 1, 0, 0)
    os2 = f["OS/2"]
    os2.usWeightClass = weight
    os2.fsSelection = (os2.fsSelection & ~0x61) | (0x20 if weight == 700 else 0x40 if weight == 500 else 0)
    f["head"].macStyle = 1 if weight == 700 else 0
    for tag in ("STAT", "avar", "fvar", "gvar", "HVAR", "MVAR", "DSIG", "GDEF_"):
        if tag in f:
            del f[tag]
    f["post"].formatType = 3.0
    path = os.path.join(OUT, ps + ".ttf")
    f.save(path)
    print(path, os.path.getsize(path) // 1024, "KB", len(ICONS), "iconos")


for w, nm in WEIGHTS.items():
    build(w, nm)
