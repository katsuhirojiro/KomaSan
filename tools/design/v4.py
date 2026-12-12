"""Koma-San — fourth study. Seven screens, drawn from what the tools actually are.

01  Illustration, the complete side arrangement, as it looks while a size is being set
02  Illustration, the brush's own panel open, with the gauges still in reach
03  Storyboard, a board of shots on paper
04  Animate, the drawing with its frame navigation
05  X-sheet, the grid: frames down, levels across, headers and numbers pinned
06  X-sheet, an exposure selected and held
07  X-sheet, the controls for that selection
"""

from __future__ import annotations

import os
import sys

import v4kit as k
from v4kit import (C, W, H, TOPBAR, COLW, PAPER_X1, GUTTER, SHELL, SHELL2, WELL,
                   HAIR, HAIR2, INK1, INK2, INK3, INK4, PAPER, PAPER2, ART,
                   PENCIL, CLAY, blend, glyph, topbar, column, gauge, panel,
                   row_slider, paper_fill, cover_crop, wet_patch, footprint,
                   xsheet, transport, ROW, LEVELS, RUNS, S, wash_stroke)
from v3kit import ink_paste, paper_clip, catmull, hatch_ellipse, serif, taper

ART_DIR = os.path.join(k.OUT, "art")
ROOFTOP = os.path.join(ART_DIR, "rooftop.png")
LEAP = os.path.join(k.ROOT, "docs", "design", "mockups", "v3", "art", "panels.png")
FIGURE = os.path.join(k.ROOT, "docs", "design", "mockups", "v3", "art", "figure.png")


def paste_ink(c, x, y, w, h, path, crop, paper=252.0, tint=(38, 35, 31),
              alpha=1.0, k=3.0, floor=246.0):
    """Ink onto the sheet: the drawing's own paper becomes transparent, so there is no
    rectangle around the art and no seam with the page."""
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


# --- shared canvas paint ----------------------------------------------------

def sky_wash(c, lead=(1332, 248)):
    """The sky being laid in, one stroke at a time, still wet where the brush is."""
    wash_stroke(c, [(660, 244), (800, 224), (940, 228), (1080, 210)], 132, 38)
    wash_stroke(c, [(1070, 212), (1170, 200), (1264, 216), (1370, 200)], 136, 42)
    wash_stroke(c, [(1188, 266), (1256, 254), (lead[0], lead[1])], 128, 46)
    footprint(c, lead[0], lead[1], 44)


# --- 01 ---------------------------------------------------------------------

def screen_01():
    c = C()
    topbar(c, "Illustration", "rooftop-chase", "74 %", note="scene 04")

    px0, py0 = 0, TOPBAR
    pw, ph = PAPER_X1, H - TOPBAR
    paper_fill(c, px0, py0, pw, ph, ROOFTOP, crop=cover_crop((1408, 766), pw / ph))

    sky_wash(c)

    column(c, size_num="120", size_val=0.47, op_num="86", op_val=0.86,
           held="size", layers=("6", None), colour=ART)
    return c, "01-illustration"


# --- 02 ---------------------------------------------------------------------

def screen_02():
    c = C()
    topbar(c, "Illustration", "rooftop-chase", "74 %", note="scene 04")

    paper_fill(c, 0, TOPBAR, PAPER_X1, H - TOPBAR, ROOFTOP,
               crop=cover_crop((1408, 766), PAPER_X1 / (H - TOPBAR)))
    sky_wash(c, lead=(640, 300))

    px, pw2, pw_top = 1108, 316, 716
    c.rect(px, TOPBAR, pw2, pw_top - TOPBAR, fill=SHELL)
    c.line(px + 0.5, TOPBAR, px + 0.5, pw_top, HAIR, 1)
    c.line(px + 1, pw_top - 0.5, px + pw2, pw_top - 0.5, HAIR, 1)

    c.text(px + 22, TOPBAR + 18, "Wash brush", 16.5, "semibold", INK1)
    c.text(px + 22, TOPBAR + 42, "Bristle · 120 px · 86 %", 11.5, "regular", INK3)
    c.text(px + pw2 - 22, TOPBAR + 19, "Done", 12.5, "medium", INK2, "ra")
    c.line(px + 22, TOPBAR + 64, px + pw2 - 22, TOPBAR + 64, HAIR, 1)

    # a strip of the page's own paper, so the brush is seen on the stock it draws on
    band_x, band_y, band_w, band_h = px + 20, TOPBAR + 76, pw2 - 40, 108
    c.rect(band_x, band_y, band_w, band_h, fill=PAPER)
    _preview_stroke(c, band_x, band_y, band_w, band_h)
    c.text(px + 22, band_y + band_h + 14, "The stroke at 120 px", 11, "regular", INK3)

    y = TOPBAR + 232
    for label, val, v, unit in (("Flow", "74", 0.74, " %"),
                                ("Wet edge", "32", 0.32, ""),
                                ("Grain", "14", 0.14, ""),
                                ("Texture", "paper 2", 0.55, "")):
        row_slider(c, px + 22, y, pw2 - 44, label, val, v, unit=unit)
        y += 52

    # the pressure response, drawn, not described
    c.text(px + 22, y + 4, "Pressure", 12.5, "regular", INK2)
    c.text(px + pw2 - 22, y + 4, "soft start", 11.5, "regular", INK3, "ra")
    bx, by, bw, bh = px + 22, y + 28, pw2 - 44, 78
    c.line(bx, by + bh, bx + bw, by + bh, HAIR, 1)
    c.line(bx, by, bx, by + bh, HAIR, 1)
    for i in range(1, 4):
        c.line(bx, by + bh - bh * i / 4, bx + bw, by + bh - bh * i / 4, HAIR, 1)
    pts = [(bx + bw * t / 24, by + bh - bh * (0.06 + 0.94 * (t / 24) ** 1.5))
           for t in range(25)]
    for i in range(len(pts) - 1):
        c.line(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], INK1, 1.8)
    c.ellipse(pts[18][0], pts[18][1], 3.6, fill=SHELL, outline=INK1, w=1.6)

    y += 126
    c.line(px + 22, y, px + pw2 - 22, y, HAIR, 1)
    c.text(px + 22, y + 20, "Brush Studio", 12.5, "regular", INK2)
    glyph(c, "caret", px + pw2 - 38, y + 22, 15, INK3, 1.4)
    c.text(px + 22, y + 48, "Reset", 12, "regular", INK4)
    c.text(px + 86, y + 48, "Duplicate", 12, "regular", INK4)

    column(c, size_num="120", size_val=0.47, op_num="86", op_val=0.86,
           layers=("6", None), colour=ART)
    return c, "02-brush-panel"


def _preview_stroke(c, x, y, w, h):
    """A wet stroke, edge darkening where the wash pooled."""
    pts = catmull([(x + 20, y + h * 0.42), (x + w * 0.26, y + h * 0.30),
                   (x + w * 0.46, y + h * 0.54), (x + w * 0.66, y + h * 0.42),
                   (x + w - 20, y + h * 0.56)], 20)
    for i, (x_, y_, w_) in enumerate(taper(pts, 40, 5, 0.5)):
        c.dot(x_, y_, w_ / 2, "#413C34")
    # the pigment that pooled along the wet side, and one dry break at the end
    for i in range(len(pts) - 1):
        c.line(pts[i][0], pts[i][1] + 13, pts[i + 1][0], pts[i + 1][1] + 13,
               "#8C8577", 0.9)


# --- 03 ---------------------------------------------------------------------

def screen_03():
    c = C()
    topbar(c, "Storyboard", "rooftop-chase", "62 %", note="board 1 of 8")

    bx, by, bw, bh = 56, 78, 1000, 704
    c.rect(bx, by, bw, bh, fill=PAPER)
    c.text(bx + 26, by + 18, "Rooftop chase — scene 04", 13, "medium", "#4A463D")
    c.text(bx + bw - 26, by + 19, "board 1 of 8", 11, "regular", "#8A8172", "ra")
    c.line(bx + 26, by + 42, bx + bw - 26, by + 42, "#D8D2C0", 1)

    items = [("A1", "wide", (0.14, 0.10, 0.66), 0.88, "1s"),
             ("A2", "on the wall", (0.04, 0.04, 0.82), 0.86, "2s"),
             ("A3", "the leap", (-0.03, -0.02, 1.00), 0.90, "1s"),
             ("A4", "mid-air", (0.10, -0.12, 0.94), None, "3s"),
             ("A5", "lands running", (-0.06, 0.06, 0.88), 0.90, "2s"),
             ("A6", "out of frame", (0.20, 0.02, 0.76), 0.88, "1s")]
    m, gut = 26, 46
    top_pad = 52
    bot_pad = 40
    pw = (bw - 2 * m - 2 * gut) / 3
    ph = (bh - top_pad - bot_pad - m * 0.4 - gut) / 2
    for i, (letter, note, (dx, dy, sc), floor, hold) in enumerate(items):
        col, row = i % 3, i // 3
        x = bx + m + col * (pw + gut)
        y = by + top_pad + row * (ph + gut)
        c.rect(x, y, pw, ph, fill=PAPER, outline="#8E8878", width=1)
        if floor is not None:
            fy = y + ph * floor
            c.line(x + 1, fy, x + pw - 1, fy, "#4A463D", 1.1)
        fw, fh = pw * 1.02 * sc, ph * 1.06 * sc
        c.clipped(x + 1, y + 1, pw - 2, ph - 2,
                  lambda s_, dx=dx, dy=dy, fw=fw, fh=fh: paste_ink(
                      s_, (pw - 2) * (0.5 - 0.62 * sc) + pw * dx,
                      (ph - 2) * (0.5 - 0.62 * sc) + ph * dy, fw, fh, FIGURE,
                      crop=(330, 70, 1090, 700), paper=241.0, k=4.2, floor=238.0),
                  bg=PAPER)
        on = i == 2
        if on:
            c.rect(x - 4, y - 4, pw + 8, ph + 8, outline=CLAY, width=1.3)
        c.text(x, y + ph + 10, letter, 11.5, "semibold" if on else "regular",
               "#3E3A32" if on else "#6B6557")
        c.text(x + 26, y + ph + 11, note, 11, "regular", "#8A8172")
        c.text(x + pw, y + ph + 11, hold, 11, "regular", "#8A8172", "ra")

    # the pages of the board
    sy = by + bh + 18
    for i in range(2):
        tx = bx + i * 92
        cur = i == 0
        c.rect(tx, sy, 72, 50, fill=PAPER)
        if cur:
            c.clipped(tx + 1, sy + 1, 70, 48,
                      lambda s_: paste_ink(s_, 0, 0, 70, 48, FIGURE,
                                           crop=(330, 70, 1090, 700),
                                           paper=241.0, k=4.2, floor=238.0),
                      bg=PAPER)
            c.rect(tx, sy, 72, 50, outline=INK1, width=1.6)
        else:
            c.rect(tx, sy, 72, 50, outline="#8E8878", width=1)
        c.text(tx + 36, sy + 56, str(i + 1), 10.5, "regular",
               INK2 if cur else INK4, "ma")
    c.text(bx + 210, sy + 20, "6 more pages", 11.5, "regular", INK4)
    c.text(bx + 400, sy + 10, "6 shots · 10 seconds", 11.5, "regular", INK3)
    c.text(bx + 400, sy + 30, "Add page", 11.5, "regular", INK4)

    # the scene's shots, at the side
    px, pw3 = 1088, 320
    panel(c, px, TOPBAR, pw3, H - TOPBAR)
    c.line(px + 1, TOPBAR, px + 1, H, HAIR, 1)
    c.text(px + 24, TOPBAR + 22, "Rooftop chase", 15, "medium", INK1)
    c.text(px + 24, TOPBAR + 44, "scene 04 · 6 shots · day", 11.5, "regular", INK3)
    c.line(px + 24, TOPBAR + 68, px + pw3 - 24, TOPBAR + 68, HAIR, 1)
    y = TOPBAR + 84
    for i, (letter, note, _crop, _floor, hold) in enumerate(items):
        on = i == 2
        if on:
            c.rect(px + 24, y + 6, 2.4, 26, fill=CLAY)
        c.text(px + 34, y + 6, letter, 12, "semibold" if on else "regular",
               INK1 if on else INK2)
        c.text(px + 66, y + 7, note, 11.5, "regular", INK3)
        c.text(px + pw3 - 24, y + 7, hold, 11.5, "regular",
               INK2 if on else INK4, "ra")
        y += 38
        c.line(px + 24, y - 6, px + pw3 - 24, y - 6, HAIR, 1)
    c.text(px + 24, y + 8, "Add shot", 11.5, "regular", INK4)
    glyph(c, "plus", px + 82, y + 9, 13, INK4, 1.4)

    column(c, tools=[("Pencil", "pencil"), ("Frame", "frame"), ("Text", "text"),
                     ("Lasso", "lasso"), ("Transform", "transform")],
           active="Frame", size_num="9", size_val=0.06, size_unit="px",
           op_num="100", op_val=1.0, layers=("2", None), colour=ART)
    return c, "03-storyboard"


# --- 04 ---------------------------------------------------------------------

def screen_04():
    c = C()
    topbar(c, "Animate", "rooftop-chase", "63 %", note="scene 04")

    px, py, pw, ph = 143, 58, 1138, 640
    c.rect(px, py, pw, ph, fill=PAPER)

    def art(s):
        gy = ph * 0.845
        s.line(0, gy, pw, gy, ART, 1.2)
        s.line(0, gy + 9, pw, gy + 9, ART, 0.6)
        # the pencil guide, and where the leap has been and will be
        spine = catmull([(pw * 0.10, ph * 0.62), (pw * 0.34, ph * 0.26),
                         (pw * 0.62, ph * 0.22), (pw * 0.90, ph * 0.64)], 24)
        for i in range(len(spine) - 1):
            s.line(spine[i][0], spine[i][1], spine[i + 1][0], spine[i + 1][1],
                   "#C6BCA4", 0.8)
        fw, fh = pw * 0.36, ph * 0.46
        for fx, fy, a in ((pw * 0.245, ph * 0.505, 0.15),
                          (pw * 0.505, ph * 0.395, 1.0),
                          (pw * 0.765, ph * 0.545, 0.12)):
            paste_ink(s, fx - fw / 2, fy - fh / 2, fw, fh, FIGURE,
                      (330, 70, 1090, 700), paper=241.0, alpha=a, k=4.2, floor=238.0)
        s.text(pw * 0.505 - 62, ph * 0.075, "C3 · drawing 18", 11,
               "regular", "#7E7869")
        # the field guide: what the camera sees
        m = 54
        s.rect(m, m, pw - 2 * m, ph - 2 * m, outline="#D5CEBB", width=1)
        for cx, cy, sx, sy in ((m, m, 1, 1), (pw - m, m, -1, 1),
                               (m, ph - m, 1, -1), (pw - m, ph - m, -1, -1)):
            s.line(cx, cy, cx + 18 * sx, cy, "#BFB7A2", 1)
            s.line(cx, cy, cx, cy + 18 * sy, "#BFB7A2", 1)
    paper_clip(c, px, py, pw, ph, art)

    # --- the frames, under the drawing ------------------------------------
    sy = 712
    c.line(0, sy, W - COLW, sy, HAIR, 1)
    transport(c, sy, 18, 24, 12, "on twos", x1=W - COLW)
    glyph(c, "sheet", W - COLW - 148, sy + 16, 17, INK2, 1.5)
    c.text(W - COLW - 124, sy + 17, "X-sheet", 12, "medium", INK2)
    glyph(c, "onion", W - COLW - 62, sy + 17, 16, INK3, 1.3)
    c.text(W - COLW - 40, sy + 18, "skins", 11.5, "regular", INK4)

    fx, fy = 24, 764
    for f in range(13, 29, 2):
        on = f == 17
        cw, ch = 130, 104
        c.rect(fx, fy, cw, ch, fill=PAPER)
        c.clipped(fx + 1, fy + 1, cw - 2, ch - 2,
                  lambda s_, ff=f: paste_ink(
                      s_, cw * 0.02 * (ff - 13), ch * 0.02 * (ff - 13),
                      cw * 0.94, ch * 0.96, FIGURE,
                      crop=(330 + (ff - 13) * 22, 60 + (ff - 13) * 4,
                            1090 - (ff - 13) * 8, 706), paper=241.0, k=4.2, floor=238.0),
                  bg=PAPER)
        c.text(fx + 7, fy + 6, str(f), 10.5, "medium", "#3E3A32")
        c.text(fx + cw - 7, fy + 6, "C3", 9.5, "regular", "#8A8172", "ra")
        c.rect(fx, fy, cw, ch, outline=INK1 if on else HAIR2,
               width=2 if on else 1)
        if on:
            c.rect(fx, fy + ch, cw, 3, fill=CLAY)
        fx += cw + 8

    c.line(0, 892, W - COLW, 892, HAIR, 1)
    c.text(24, 906, "Drawing 18 of 24 · held two frames · restep by dragging a thumbnail",
           11.5, "regular", INK4)
    c.text(W - COLW - 24, 906, "24 frames at 12 fps", 11.5, "regular", INK4, "ra")

    column(c, tools=[("Ink brush", "brush"), ("Eraser", "eraser"),
                     ("Lasso", "lasso"), ("Transform", "transform")],
           active="Ink brush", size_num="120", size_val=0.47, op_num="100",
           op_val=1.0, layers=("3", None), colour=ART,
           brush=("Ink brush", "Bristle"))
    return c, "04-animate"


# --- 05 / 06 / 07 -----------------------------------------------------------

SHEET_Y = 96
SHEET_H = 740


def _sheetbar(c, frame, total, right):
    c.line(0, 52, W - COLW, 52, HAIR, 1)
    c.text(20, 64, "X-sheet", 15, "semibold", INK1)
    c.text(108, 67, "scene 04 · 24 frames · 12 fps · Koma on twos", 11.5,
           "regular", INK3)
    c.text(W - COLW - 22, 67, right, 11.5, "regular", INK4, "ra")


def screen_05():
    c = C()
    topbar(c, "Animate", "rooftop-chase", "100 %", note="scene 04")
    _sheetbar(c, 27, 24, "scrolled to frame 12")
    xsheet(c, 0, 96, W - COLW, 736, 12, 20, 27)
    c.line(0, 832, W - COLW, 832, HAIR, 1)
    # horizontal scrollbar: there are more columns than screen
    c.rect(58, 838, W - COLW - 58, 4, fill=HAIR)
    c.rect(58 + 120, 838, 620, 4, fill=HAIR2)
    transport(c, 852, 27, 24, 12, "on twos", "x-sheet · 24 frames", x1=W - COLW)
    c.line(0, 904, W - COLW, 904, HAIR, 1)
    c.text(24, 918, "Select a cell to edit it. Drag a column edge to resize.", 11.5,
           "regular", INK4)
    glyph(c, "grid", W - COLW - 214, 917, 15, INK4, 1.3)
    c.text(W - COLW - 192, 918, "8 of 10 columns", 11.5, "regular", INK4)
    c.ellipse(W - COLW - 84, 925, 4, fill=CLAY)
    c.text(W - COLW - 72, 918, "frame 27", 11.5, "regular", INK4)
    column(c, tools=[("Ink brush", "brush"), ("Eraser", "eraser"),
                     ("Lasso", "lasso"), ("Transform", "transform")],
           active="Ink brush", size_num="12", size_val=0.10, op_num="100",
           op_val=1.0, layers=("8", None), colour=ART)
    return c, "05-xsheet"


def screen_06():
    c = C()
    topbar(c, "Animate", "rooftop-chase", "100 %", note="scene 04")
    _sheetbar(c, 18, 24, "columns B–I · scrolled right")
    xsheet(c, 0, 96, W - COLW, 736, 6, 20, 18, sel=("D", 11, 19),
           col_shift=132)
    c.line(0, 832, W - COLW, 832, HAIR, 1)
    c.rect(58, 838, W - COLW - 58, 4, fill=HAIR)
    c.rect(58 + 120, 838, 620, 4, fill=HAIR2)
    transport(c, 852, 18, 24, 12, "on twos", "D · drawing 5 · 9 frames", x1=W - COLW)
    c.line(0, 904, W - COLW, 904, HAIR, 1)
    c.text(24, 918, "D — Dial · frames 11–19 · drawing 5 held", 11.5, "regular", INK2)
    c.text(400, 918, "Drag the corner to extend the hold.", 11.5, "regular", INK4)
    column(c, tools=[("Ink brush", "brush"), ("Eraser", "eraser"),
                     ("Lasso", "lasso"), ("Transform", "transform")],
           active="Ink brush", size_num="12", size_val=0.10, op_num="100",
           op_val=1.0, layers=("8", None), colour=ART)
    return c, "06-xsheet-selection"


def screen_07():
    c = C()
    topbar(c, "Animate", "rooftop-chase", "100 %", note="scene 04")
    _sheetbar(c, 18, 24, "columns B–I · scrolled right")
    xsheet(c, 0, 96, W - COLW, 700, 6, 19, 18, sel=("D", 11, 19),
           col_shift=132)
    c.line(0, 796, W - COLW, 796, HAIR, 1)

    # the controls for what is selected, where the selection is
    c.rect(0, 797, W - COLW, 60, fill=SHELL2)
    c.text(22, 810, "D — Dial · frames 11–19 · drawing 5", 12, "medium", INK1)
    c.text(22, 830, "Hold 9 · step on twos", 11, "regular", INK3)
    x = 400
    for name, kind in (("Insert", "insert"), ("Remove", "remove"),
                       ("Hold", "hold"), ("Repeat", "repeat"), ("Blank", "blank")):
        glyph(c, kind, x, 811, 17, INK2, 1.4, bg=SHELL2)
        tw = c.text(x + 24, 815, name, 12, "regular", INK2)
        x += 24 + tw + 26
    c.line(x + 2, 806, x + 2, 848, HAIR, 1)
    c.text(x + 20, 815, "Hold for", 11.5, "regular", INK4)
    c.rect(x + 82, 808, 44, 26, outline=HAIR2, width=1, radius=2)
    c.text(x + 104, 814, "9", 12, "medium", INK1, "ma")
    c.text(x + 134, 815, "frames", 11.5, "regular", INK4)
    c.text(W - COLW - 22, 815, "Paste", 12, "regular", INK4, "ra")
    c.text(W - COLW - 84, 815, "Copy", 12, "regular", INK2, "ra")

    transport(c, 858, 18, 24, 12, "on twos", "x-sheet", x1=W - COLW)
    c.line(0, 910, W - COLW, 910, HAIR, 1)
    c.text(24, 924, "Frame numbers and column headers stay while the sheet moves.",
           11.5, "regular", INK4)
    column(c, tools=[("Ink brush", "brush"), ("Eraser", "eraser"),
                     ("Lasso", "lasso"), ("Transform", "transform")],
           active="Lasso", size_num="12", size_val=0.10, op_num="100",
           op_val=1.0, layers=("8", None), colour=ART)
    return c, "07-xsheet-controls"


SCREENS = {"01": ("01-illustration", screen_01),
           "02": ("02-brush-panel", screen_02),
           "03": ("03-storyboard", screen_03),
           "04": ("04-animate", screen_04),
           "05": ("05-xsheet", screen_05),
           "06": ("06-xsheet-selection", screen_06),
           "07": ("07-xsheet-controls", screen_07)}


def main(argv):
    want = argv[1:] or list(SCREENS)
    for key in want:
        name, fn = SCREENS[key]
        c, _ = fn()
        path = c.save(name + "-1920x1200.png")
        print("wrote", os.path.relpath(path, k.ROOT))


if __name__ == "__main__":
    main(sys.argv)
