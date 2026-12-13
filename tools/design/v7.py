"""Koma-San — fifth study. The shell as Clip Studio's tablet layout has it, the gauges as
Procreate draws them, and the X-sheet as OpenToonz draws it.

01  Illustration — tools at the left edge, size above opacity beside them, canvas full bleed
02  Illustration — the brush's panel, with the gauges still in reach
03  Animate — the drawing, its frames, and the door into the sheet
04  X-sheet — the sheet as a sheet, with the arrows and the end-of-scene handle
05  X-sheet — an exposure selected and held
06  X-sheet — the rest of the operations behind the three dots
"""

from __future__ import annotations

import os
import sys

import v7kit as k
from v7kit import (C, W, H, TOPBAR, TOOLS_W, GAUGE_W, LEFT_W, RIGHT_W, CX0, CX1,
                   SHELL, SHELL2, WELL, HAIR, HAIR2, INK1, INK2, INK3, INK4,
                   PAPER, PAPER2, ART, PENCIL, CLAY, blend, glyph, menubar,
                   tools_left, gauges_left, strip_right, nav_strip, panel,
                   row_slider, paper_fill, cover_crop, footprint, wash_stroke,
                   xsheet, transport, ROW, LEVELS, RUNS, S, FRAME_W,
                   TOOLS_ANIMATE, TOOLS_ILLUS, level_bar, onion_panel,
                   colour_panel)
from v3kit import ink_paste, paper_clip, catmull, taper

ART_DIR = os.path.join(k.OUT, "art")
ROOFTOP = os.path.join(ART_DIR, "rooftop.png")
FIGURE = os.path.join(k.ROOT, "docs", "design", "mockups", "v3", "art", "figure.png")

# the rooftop as it is cropped into the canvas
CROP = cover_crop((1408, 768), (CX1 - CX0) / (H - TOPBAR))
SCALE = (H - TOPBAR) / CROP[3]


def to_screen(sx, sy):
    return (CX0 + (sx - CROP[0]) * SCALE, TOPBAR + (sy - CROP[1]) * SCALE)


def paste_ink(c, x, y, w, h, path, crop, paper=252.0, tint=(38, 35, 31),
              alpha=1.0, k=3.0, floor=246.0):
    """Ink onto the sheet: the drawing's own paper becomes transparent."""
    from PIL import Image
    im = Image.open(path).convert("L").crop(crop)
    im = im.resize((max(1, round(w * S)), max(1, round(h * S))), Image.LANCZOS)
    norm = im.point(lambda v: min(255, int(v * 255.0 / paper)))
    a = norm.point(lambda v: max(0, min(255, int((floor - v) * k * alpha))))
    ink = Image.new("RGB", im.size, tint)
    px, py = round(x * S), round(y * S)
    x0, y0 = max(0, -px), max(0, -py)
    x1 = min(im.size[0], c.img.size[0] - px)
    y1 = min(im.size[1], c.img.size[1] - py)
    if x1 <= x0 or y1 <= y0:
        return
    box = (x0, y0, x1, y1)
    region = c.img.crop((px + x0, py + y0, px + x1, py + y1))
    c.img.paste(Image.composite(ink.crop(box), region, a.crop(box)),
                (px + x0, py + y0))


# --- the canvas -------------------------------------------------------------

def canvas(c):
    paper_fill(c, CX0, TOPBAR, CX1 - CX0, H - TOPBAR, ROOFTOP, crop=CROP)


def sky_wash(c, lead=(1282, 292)):
    """The sky, laid in three strokes with a 120 px brush at 74 %: 89 screen px wide,
    wet along the lower edge of each, the tip resting where the fourth will start."""
    footprint(c, lead[0], lead[1], 44)


# --- 01 ---------------------------------------------------------------------

def screen_01():
    c = C()
    menubar(c, "rooftop-chase", zoom="74 %")
    canvas(c)
    sky_wash(c)
    tools_left(c, active="Ink brush")
    gauges_left(c, "120", 0.47, "px", "86", 0.86, held="size", brush=("Wash", "Bristle"))
    strip_right(c, colour=ART, layers="6")
    return c, "01-illustration"


# --- 02 ---------------------------------------------------------------------

def screen_02():
    c = C()
    menubar(c, "rooftop-chase", zoom="74 %")
    canvas(c)

    px, pw = LEFT_W, 306
    pt, ph_top = TOPBAR + 50, 736
    c.rect(px, pt, pw, ph_top - pt, fill=SHELL)
    c.line(px + 0.5, pt, px + 0.5, ph_top, HAIR, 1)
    c.line(px, ph_top - 0.5, px + pw, ph_top - 0.5, HAIR, 1)

    c.text(px + 20, pt + 16, "Wash brush", 16, "semibold", INK1)
    c.text(px + 20, pt + 40, "Bristle · 120 px · 86 %", 11, "regular", INK3)
    c.text(px + pw - 20, pt + 17, "Done", 12, "medium", INK2, "ra")
    c.line(px + 20, pt + 62, px + pw - 20, pt + 62, HAIR, 1)

    bx, by, bw, bh = px + 18, pt + 74, pw - 36, 100
    c.rect(bx, by, bw, bh, fill=PAPER)
    _preview_stroke(c, bx, by, bw, bh)
    c.text(px + 20, by + bh + 12, "The stroke at 120 px", 11, "regular", INK3)

    y = by + bh + 44
    for label, val, v, unit in (("Flow", "74", 0.74, " %"),
                                ("Wet edge", "32", 0.32, ""),
                                ("Grain", "14", 0.14, ""),
                                ("Texture", "paper 2", 0.55, "")):
        row_slider(c, px + 20, y, pw - 40, label, val, v, unit=unit)
        y += 48

    c.text(px + 20, y + 2, "Pressure", 12, "regular", INK2)
    c.text(px + pw - 20, y + 2, "soft start", 11, "regular", INK3, "ra")
    gx, gy, gw, gh = px + 20, y + 24, pw - 40, 72
    c.line(gx, gy + gh, gx + gw, gy + gh, HAIR, 1)
    c.line(gx, gy, gx, gy + gh, HAIR, 1)
    for i in range(1, 4):
        c.line(gx, gy + gh - gh * i / 4, gx + gw, gy + gh - gh * i / 4, HAIR, 1)
    pts = [(gx + gw * t / 24, gy + gh - gh * (0.06 + 0.94 * (t / 24) ** 1.5))
           for t in range(25)]
    for i in range(len(pts) - 1):
        c.line(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], INK1, 1.7)
    c.ellipse(pts[18][0], pts[18][1], 3.4, fill=SHELL, outline=INK1, w=1.5)

    y += 116
    c.line(px + 20, y, px + pw - 20, y, HAIR, 1)
    c.text(px + 20, y + 16, "Brush Studio", 12, "regular", INK2)
    glyph(c, "chevron", px + pw - 32, y + 17, 13, INK3, 1.4)
    c.text(px + 20, y + 42, "Reset", 11.5, "regular", INK4)
    c.text(px + 78, y + 42, "Duplicate", 11.5, "regular", INK4)

    tools_left(c, active="Ink brush")
    gauges_left(c, "120", 0.47, "px", "86", 0.86, brush=("Wash", "Bristle"))
    strip_right(c, colour=ART, layers="6")
    return c, "02-brush-panel"


def _preview_stroke(c, x, y, w, h):
    pts = catmull([(x + 18, y + h * 0.42), (x + w * 0.26, y + h * 0.30),
                   (x + w * 0.46, y + h * 0.54), (x + w * 0.66, y + h * 0.42),
                   (x + w - 18, y + h * 0.56)], 20)
    for x_, y_, w_ in taper(pts, 19, 3.5, 0.55):
        c.dot(x_, y_, w_ / 2, "#453F36")
    for i in range(len(pts) - 1):
        c.line(pts[i][0], pts[i][1] + 9, pts[i + 1][0], pts[i + 1][1] + 9,
               "#A29A89", 0.9)


# --- 03 ---------------------------------------------------------------------

def drawings_strip(c, y, x1=None, count=9):
    """One thumbnail per drawing of the level, in order: tap one to expose it here."""
    c.text(CX0 + 14, y, "C Koma", 11.5, "medium", INK2)
    c.text(CX0 + 14 + c.tw("C Koma", 11.5, "medium") + 10, y + 1,
           "drawings 11–27 · 9 of 9", 10.5, "regular", INK4)
    x1 = CX1 if x1 is None else x1
    c.text(x1 - 16, y, "+ new drawing", 11, "regular", INK3, "ra")
    fx, fy = CX0 + 14, y + 20
    for f in list(range(11, 28, 2))[:count]:
        on = f == 17
        cw, ch = 136, 112
        c.rect(fx, fy, cw, ch, fill=PAPER)
        c.clipped(fx + 1, fy + 1, cw - 2, ch - 2,
                  lambda s_, ff=f: paste_ink(
                      s_, cw * 0.02 * (ff - 11), ch * 0.02 * (ff - 11),
                      cw * 0.94, ch * 0.96, FIGURE,
                      crop=(330 + (ff - 11) * 6, 62 + (ff - 11) * 1,
                            1090 - (ff - 11) * 2, 704), paper=241.0, k=4.2,
                      floor=238.0), bg=PAPER)
        c.text(fx + 6, fy + 5, str(f), 10, "medium", "#3E3A32")
        if on:
            c.rect(fx, fy, cw, ch, outline=INK1, width=2)
            c.rect(fx, fy + ch, cw, 3, fill=CLAY)
        else:
            c.rect(fx, fy, cw, ch, outline=HAIR2, width=1)
        fx += cw + 6


def screen_03():
    c = C()
    menubar(c, "rooftop-chase", zoom="63 %")

    pw, ph = 1000, 520
    px = CX0 + (CX1 - CX0 - pw) / 2
    py = 56
    c.rect(px, py, pw, ph, fill=PAPER)

    def art(s):
        gy = ph * 0.875
        s.line(0, gy, pw, gy, ART, 1.2)
        s.line(0, gy + 8, pw, gy + 8, ART, 0.6)
        spine = catmull([(pw * 0.08, ph * 0.62), (pw * 0.34, ph * 0.24),
                         (pw * 0.64, ph * 0.20), (pw * 0.92, ph * 0.66)], 24)
        for i in range(len(spine) - 1):
            s.line(spine[i][0], spine[i][1], spine[i + 1][0], spine[i + 1][1],
                   "#C6BCA4", 0.8)
        fh = ph * 0.695
        fw = fh * 1.21
        # the skins: two cels back in the previous colour, one ahead in the next,
        # each step further away drawn fainter, which is what step opacity means
        for fx, fy, tint, a in ((pw * 0.205, ph * 0.505, (170, 96, 74), 0.08),
                                (pw * 0.300, ph * 0.470, (170, 96, 74), 0.14),
                                (pw * 0.500, ph * 0.395, None, 1.0),
                                (pw * 0.700, ph * 0.492, (96, 122, 168), 0.13)):
            if tint is None:
                paste_ink(s, fx - fw / 2, fy - fh / 2, fw, fh, FIGURE,
                          (330, 70, 1090, 700), paper=241.0, k=4.2, floor=238.0)
            else:
                paste_ink(s, fx - fw / 2, fy - fh / 2, fw, fh, FIGURE,
                          (330, 70, 1090, 700), paper=241.0, tint=tint,
                          alpha=a, k=6.0, floor=232.0)
        s.text(pw * 0.036, ph * 0.048, "C3 · drawing 18 · frame 17", 10.5,
               "regular", "#7E7869")
        m = 34
        s.rect(m, m, pw - 2 * m, ph - 2 * m, outline="#D5CEBB", width=1)
        for cx_, cy_, sx_, sy_ in ((m, m, 1, 1), (pw - m, m, -1, 1),
                                   (m, ph - m, 1, -1), (pw - m, ph - m, -1, -1)):
            s.line(cx_, cy_, cx_ + 15 * sx_, cy_, "#BFB7A2", 1)
            s.line(cx_, cy_, cx_, cy_ + 15 * sy_, "#BFB7A2", 1)
    paper_clip(c, px, py, pw, ph, art)

    # which column the next stroke lands in, in the sheet's own order
    level_bar(c, CX0, CX1, 588, active="C", label="9 levels")

    # the frames, and the verbs that move through them
    sy = 646
    c.line(CX0, sy, CX1, sy, HAIR, 1)
    glyph(c, "prev", CX0 + 14, sy + 15, 16, INK2, 1.5)
    glyph(c, "play", CX0 + 48, sy + 14, 17, INK1, 1.5)
    glyph(c, "next", CX0 + 82, sy + 15, 16, INK2, 1.5)
    c.text(CX0 + 116, sy + 12, "17", 15, "semibold", INK1)
    c.text(CX0 + 116 + c.tw("17", 15, "semibold") + 4, sy + 17, "/ 24", 11,
           "regular", INK3)
    c.text(CX0 + 186, sy + 16, "12 fps", 11, "regular", INK3)
    c.text(CX0 + 240, sy + 16, "on twos", 11, "regular", INK3)

    # flip: hold it and the frames run under the thumb, release and you are back
    fx = CX0 + 320
    c.rect(fx, sy + 6, 86, 28, outline=HAIR2, width=1, radius=3)
    glyph(c, "frame", fx + 9, sy + 12, 16, INK2, 1.4)
    c.text(fx + 30, sy + 13, "Flip", 11.5, "medium", INK2)

    # onion skin: the state, and the way into its settings
    ox = CX0 + 418
    c.rect(ox, sy + 6, 132, 28, fill="#313131", outline=HAIR2, width=1, radius=3)
    glyph(c, "onion", ox + 9, sy + 11, 17, INK1, 1.4)
    c.text(ox + 32, sy + 13, "Onion 2·1", 11.5, "medium", INK1)
    glyph(c, "chevron", ox + 112, sy + 13, 12, INK3, 1.4)
    c.text(CX1 - 16, sy + 16, "scene 04 · 24 frames · C Koma", 11, "regular",
           INK4, "ra")

    drawings_strip(c, 690)

    c.line(CX0, 828, CX1, 828, HAIR, 1)
    c.text(CX0 + 14, 842, "Drawing 18 of 24 · held on twos · flip runs the level "
                         "under your thumb", 11, "regular", INK4)
    c.text(CX1 - 16, 842, "the sheet is one tap away, at the right", 11, "regular",
           INK4, "ra")

    tools_left(c, tools=TOOLS_ANIMATE, active="Ink brush")
    gauges_left(c, "120", 0.47, "px", "100", 1.0, brush=("Ink brush", "Bristle"))
    strip_right(c, colour=ART, layers="3", sheet=True)
    return c, "03-animate"


def screen_04():
    """The onion skin's settings, given the room to be a real panel."""
    c = C()
    menubar(c, "rooftop-chase", zoom="63 %")
    pw, ph = 1000, 520
    px = CX0 + (CX1 - CX0 - pw) / 2
    py = 56
    c.rect(px, py, pw, ph, fill=PAPER)

    def art(s):
        gy = ph * 0.875
        s.line(0, gy, pw, gy, ART, 1.2)
        fh = ph * 0.695
        fw = fh * 1.21
        for fx, fy, tint, a in ((pw * 0.300, ph * 0.470, (170, 96, 74), 0.14),
                                (pw * 0.500, ph * 0.395, None, 1.0),
                                (pw * 0.700, ph * 0.492, (96, 122, 168), 0.13)):
            if tint is None:
                paste_ink(s, fx - fw / 2, fy - fh / 2, fw, fh, FIGURE,
                          (330, 70, 1090, 700), paper=241.0, k=4.2, floor=238.0)
            else:
                paste_ink(s, fx - fw / 2, fy - fh / 2, fw, fh, FIGURE,
                          (330, 70, 1090, 700), paper=241.0, tint=tint,
                          alpha=a, k=6.0, floor=232.0)
    paper_clip(c, px, py, pw, ph, art)

    level_bar(c, CX0, CX1, 588, active="C", label="9 levels")

    sy = 610
    c.line(CX0, sy, CX1, sy, HAIR, 1)
    glyph(c, "prev", CX0 + 14, sy + 15, 16, INK2, 1.5)
    glyph(c, "play", CX0 + 48, sy + 14, 17, INK1, 1.5)
    glyph(c, "next", CX0 + 82, sy + 15, 16, INK2, 1.5)
    c.text(CX0 + 116, sy + 12, "17", 15, "semibold", INK1)
    c.text(CX0 + 116 + c.tw("17", 15, "semibold") + 4, sy + 17, "/ 24", 11,
           "regular", INK3)
    c.text(CX0 + 186, sy + 16, "12 fps", 11, "regular", INK3)
    c.text(CX0 + 240, sy + 16, "on twos", 11, "regular", INK3)
    fx = CX0 + 320
    c.rect(fx, sy + 6, 86, 28, outline=HAIR2, width=1, radius=3)
    glyph(c, "frame", fx + 9, sy + 12, 16, INK2, 1.4)
    c.text(fx + 30, sy + 13, "Flip", 11.5, "medium", INK2)
    ox = CX0 + 418
    c.rect(ox, sy + 6, 132, 28, fill="#313131", outline=HAIR2, width=1, radius=3)
    glyph(c, "onion", ox + 9, sy + 11, 17, INK1, 1.4)
    c.text(ox + 32, sy + 13, "Onion 2·1", 11.5, "medium", INK1)
    glyph(c, "chevron", ox + 112, sy + 13, 12, INK3, 1.4)

    onion_panel(c, CX1 - 352, 96, 336)
    drawings_strip(c, 690)
    c.text(CX0 + 14, 880, "Cels before and after, the colour they are drawn in, and "
                         "how fast they fall off — one panel, opened from the button "
                         "that shows the same numbers.", 11, "regular", INK4)
    tools_left(c, tools=TOOLS_ANIMATE, active="Ink brush")
    gauges_left(c, "120", 0.47, "px", "100", 1.0, brush=("Ink brush", "Bristle"))
    strip_right(c, colour=ART, layers="3", sheet=True)
    return c, "04-onion-skin"


# --- 04 / 05 / 06 -----------------------------------------------------------

SCENE_END = 24


def _sheetbar(c, right):
    c.line(0, TOPBAR, CX1, TOPBAR, HAIR, 1)
    c.text(16, TOPBAR + 12, "X-sheet", 14, "semibold", INK1)
    c.text(94, TOPBAR + 14, "scene 04 · 24 frames · 12 fps · Koma on twos", 11,
           "regular", INK3)
    c.text(CX1 - 16, TOPBAR + 14, right, 11, "regular", INK4, "ra")


def screen_05():
    c = C()
    menubar(c, "rooftop-chase", zoom="100 %")
    _sheetbar(c, "columns A–H · scrolled to frame 8")
    xsheet(c, 0, 88, CX1, 704, 8, 25, 21, scene_end=SCENE_END, active_col="A")
    transport(c, 812, 21, SCENE_END, 12, "on twos", "x-sheet · 24 frames", x1=CX1)
    c.line(0, 866, CX1, 866, HAIR, 1)
    c.text(16, 880, "Drag the bar at the scene's end to give it more frames. "
                    "The arrows at the right step frames and columns.", 11,
           "regular", INK4)
    nav_strip(c, 21, SCENE_END, "A")
    return c, "05-xsheet"


def screen_06():
    c = C()
    menubar(c, "rooftop-chase", zoom="100 %")
    _sheetbar(c, "D — Dial held 11–19")
    xsheet(c, 0, 88, CX1, 704, 8, 25, 18, sel=("D", 11, 19),
           col_shift=WIDTH_SHIFT, scene_end=SCENE_END, active_col="D")
    transport(c, 812, 18, SCENE_END, 12, "on twos", "D · drawing 5 · 9 frames",
              x1=CX1)
    c.line(0, 866, CX1, 866, HAIR, 1)
    c.text(16, 880, "D — Dial · frames 11–19 · drawing 5, held nine frames", 11,
           "regular", INK2)
    nav_strip(c, 18, SCENE_END, "D")
    return c, "06-xsheet-selection"


WIDTH_SHIFT = 155


def screen_07():
    c = C()
    menubar(c, "rooftop-chase", zoom="100 %")
    _sheetbar(c, "D — Dial held 11–19")
    xsheet(c, 0, 88, CX1, 704, 8, 25, 18, sel=("D", 11, 19),
           col_shift=WIDTH_SHIFT, scene_end=SCENE_END, active_col="D")
    transport(c, 812, 18, SCENE_END, 12, "on twos", "D · drawing 5 · 9 frames",
              x1=CX1)
    nav_strip(c, 18, SCENE_END, "D")

    # the rest of the operations, behind the three dots
    mx, my, mw = CX1 - 250, 382, 226
    c.rect(mx, my, mw, 300, fill=SHELL2, outline=HAIR2, width=1)
    c.text(mx + 16, my + 14, "Frames 11–19 · D", 11.5, "medium", INK1)
    c.line(mx + 16, my + 38, mx + mw - 16, my + 38, HAIR, 1)
    y = my + 48
    for name, kind, detail in (("Insert 9 frames", "insert", "below"),
                               ("Remove 9 frames", "remove", "the run"),
                               ("Hold 4 more", "hold", "13 frames"),
                               ("Repeat drawing 5", "repeat", "to 27"),
                               ("Blank", "blank", ""),
                               ("Set scene length", "grid", "24")):
        glyph(c, kind, mx + 16, y + 2, 15, INK3, 1.4, bg=SHELL2)
        c.text(mx + 40, y + 3, name, 11.5, "regular", INK2)
        if detail:
            c.text(mx + mw - 16, y + 4, detail, 10.5, "regular", INK4, "ra")
        c.line(mx + 16, y + 28, mx + mw - 16, y + 28, HAIR, 1)
        y += 34
    c.text(mx + 16, y + 6, "Extend the scene to 48 frames", 11.5, "regular", INK2)
    c.text(mx + 16, y + 24, "the end handle, dragged", 10.5, "regular", INK4)
    return c, "07-xsheet-more"


def screen_c1():
    """The colour wheel, where the ink swatch is: opened from the right edge."""
    c = C()
    menubar(c, "rooftop-chase", zoom="74 %")
    canvas(c)
    tools_left(c, active="Ink brush")
    gauges_left(c, "120", 0.47, "px", "86", 0.86, brush=("Wash", "Bristle"))
    strip_right(c, colour="#3E7A56", layers="6")
    colour_panel(c, CX1 - 404, 150, hue=0.405, sat=0.62, val=0.50, hexv="#3E7A56")
    return c, "01-colour-panel"


def screen_c2():
    """The ring under a finger: hue is the only thing that changes, and it says so."""
    c = C()
    menubar(c, "rooftop-chase", zoom="74 %")
    canvas(c)
    tools_left(c, active="Ink brush")
    gauges_left(c, "120", 0.47, "px", "86", 0.86, brush=("Wash", "Bristle"))
    strip_right(c, colour="#B0533A", layers="6")
    colour_panel(c, CX1 - 404, 150, hue=0.022, sat=0.72, val=0.70, hexv="#B0533A",
                 held="hue")
    return c, "02-colour-hue"


def screen_c3():
    """The same panel in a scene: one colour, one place, at every stage of the project."""
    c = C()
    menubar(c, "rooftop-chase", zoom="63 %")

    pw, ph = 700, 404
    px, py = CX0 + 24, 60
    c.rect(px, py, pw, ph, fill=PAPER)

    def art(s):
        gy = ph * 0.875
        s.line(0, gy, pw, gy, ART, 1.2)
        fh = ph * 0.695
        fw = fh * 1.21
        for fx, fy, tint, a in ((pw * 0.300, ph * 0.470, (170, 96, 74), 0.14),
                                (pw * 0.500, ph * 0.395, None, 1.0),
                                (pw * 0.700, ph * 0.492, (96, 122, 168), 0.13)):
            if tint is None:
                paste_ink(s, fx - fw / 2, fy - fh / 2, fw, fh, FIGURE,
                          (330, 70, 1090, 700), paper=241.0, k=4.2, floor=238.0)
            else:
                paste_ink(s, fx - fw / 2, fy - fh / 2, fw, fh, FIGURE,
                          (330, 70, 1090, 700), paper=241.0, tint=tint,
                          alpha=a, k=6.0, floor=232.0)
    paper_clip(c, px, py, pw, ph, art)

    bar1 = CX0 + 24 + pw
    level_bar(c, CX0 + 24, bar1, 486, active="C", label="", pad=30)
    sy = 544
    c.line(CX0 + 24, sy, bar1, sy, HAIR, 1)
    glyph(c, "prev", CX0 + 38, sy + 15, 16, INK2, 1.5)
    glyph(c, "play", CX0 + 72, sy + 14, 17, INK1, 1.5)
    glyph(c, "next", CX0 + 106, sy + 15, 16, INK2, 1.5)
    c.text(CX0 + 140, sy + 12, "17", 15, "semibold", INK1)
    c.text(CX0 + 140 + c.tw("17", 15, "semibold") + 4, sy + 17, "/ 24", 11,
           "regular", INK3)
    c.text(CX0 + 210, sy + 16, "12 fps", 11, "regular", INK3)
    c.text(CX0 + 264, sy + 16, "on twos", 11, "regular", INK3)
    fx = CX0 + 344
    c.rect(fx, sy + 6, 86, 28, outline=HAIR2, width=1, radius=3)
    glyph(c, "frame", fx + 9, sy + 12, 16, INK2, 1.4)
    c.text(fx + 30, sy + 13, "Flip", 11.5, "medium", INK2)
    ox = CX0 + 442
    c.rect(ox, sy + 6, 132, 28, fill="#313131", outline=HAIR2, width=1, radius=3)
    glyph(c, "onion", ox + 9, sy + 11, 17, INK1, 1.4)
    c.text(ox + 32, sy + 13, "Onion 2·1", 11.5, "medium", INK1)
    glyph(c, "chevron", ox + 112, sy + 13, 12, INK3, 1.4)
    c.text(bar1, sy + 16, "scene 04 · 24 frames · C Koma", 11, "regular", INK4, "ra")

    drawings_strip(c, 588, x1=bar1, count=5)

    tools_left(c, tools=TOOLS_ANIMATE, active="Ink brush")
    gauges_left(c, "120", 0.47, "px", "100", 1.0, brush=("Ink brush", "Bristle"))
    strip_right(c, colour="#B0533A", layers="3", sheet=True)
    colour_panel(c, CX1 - 404, 96, hue=0.022, sat=0.72, val=0.70, hexv="#B0533A")
    c.text(CX1 - 404 + 18, 660, "one panel, at the same distance, in a scene", 10.5,
           "regular", INK4)
    return c, "03-colour-in-scene"


SCREENS = {"01": ("01-colour-panel", screen_c1),
           "02": ("02-colour-hue", screen_c2),
           "03": ("03-colour-in-scene", screen_c3),
           "04": ("04-illustration", screen_01),
           "05": ("05-animate", screen_03),
           "06": ("06-onion-skin", screen_04),
           "07": ("07-xsheet", screen_05),
           "08": ("08-xsheet-selection", screen_06),
           "09": ("09-xsheet-more", screen_07)}


def main(argv):
    want = argv[1:] or list(SCREENS)
    for key in want:
        name, fn = SCREENS[key]
        c, _ = fn()
        path = c.save(name + "-1920x1200.png")
        print("wrote", os.path.relpath(path, k.ROOT))


if __name__ == "__main__":
    main(sys.argv)
