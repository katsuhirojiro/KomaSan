"""Koma-San — third study: eight screens of one instrument.

The drawings on the page are made the way the app makes them: pencil construction,
ink over it, a wash laid with a 120 px brush, and the wet stroke still at the
brush's footprint.

Run:  /tmp/venv/bin/python tools/design/v3.py [01 ... 08]
Out:  docs/design/mockups/v3/NN-name-1920x1200.png
"""

from __future__ import annotations

import math
import os
import sys

from v3kit import (ACCENT, S, catmull, ART, ART_MID, BOARD, BOARD2, C, HAIR, HAIR2, H, INK1,
                   INK2, INK3, INK4, PAPER, PAPER2, PENCIL, RAILW, STATUS, TOP,
                   W, WELL, chip, font, glyph, hatch_ellipse, hatch_rect,
                   ink_paste, ink_stroke, page, paper_clip, panel, pencil_stroke, rail,
                   ruled_slider, serif, status, taper, topbar)

PAGE_X, PAGE_Y, PAGE_W, PAGE_H = 255, 156, 900, 675
ART_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..",
                       "docs", "design", "mockups", "v3", "art")
HERO = os.path.join(ART_DIR, "hero.png")
LEAP = os.path.join(ART_DIR, "panels.png")
HERO_CROP = (152, 110, 1048, 786)
FIGURE = os.path.join(ART_DIR, "figure.png")
FIGURE_CROP = (360, 60, 1080, 700)


# ------------------------------------------------------------ drawn line work

def jline(c, x0, y0, x1, y1, color=ART, w=1.0, jitter=0.55, passes=2, seed=0):
    """A line put down by hand: two passes, never quite on top of each other."""
    for p in range(passes):
        dx = math.sin((x0 + seed + p * 7.1) * 1.7) * jitter * (0.5 + 0.5 * p)
        dy = math.cos((y0 + seed + p * 3.3) * 1.4) * jitter * (0.5 + 0.5 * p)
        c.line(x0 + dx, y0 + dy, x1 + dx * 0.6, y1 + dy * 0.6, color, w)


def joval(c, cx, cy, rx, ry, color=ART, w=1.2, jitter=0.6, seed=0):
    steps = 48
    pts = []
    for i in range(steps + 1):
        a = 2 * math.pi * i / steps
        r = 1 + math.sin(a * 3 + seed) * 0.004 + math.sin(a * 7 + seed * 2) * 0.003
        pts.append((cx + rx * r * math.cos(a), cy + ry * r * math.sin(a)))
    for i in range(len(pts) - 1):
        c.line(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], color, w)


def tower(c, cx, by, r, body_h, ink=ART, pencil=PENCIL, wash="#E9E1CA"):
    """A water tower seen slightly from below: cylinder, cone, four legs, a ladder."""
    ry = r * 0.30
    top = by - body_h

    # pencil construction, still visible: axis, ellipse boxes, ground line
    c.line(cx, top - r * 0.95, cx, by + r * 0.55, "#D5CCB4", 0.8)
    joval(c, cx, top, r * 1.02, ry * 1.02, "#D5CCB4", 0.7, seed=2)
    joval(c, cx, by, r * 1.02, ry * 1.02, "#D5CCB4", 0.7, seed=5)

    # body: a flat wash, then the ink line work over it
    c.rect(cx - r, top, 2 * r, body_h, fill=wash)
    c.oval(cx, by, r, ry, fill=wash)
    c.rect(cx - r, top, 2 * r, body_h, fill=None)
    c.oval(cx, top, r, ry, fill=None)

    # shading: hatch the cylinder's right side, clipped to the body
    c.clipped(cx + r * 0.06, top, r * 0.94, body_h,
              lambda s: hatch_rect(s, 0, 0, r * 0.94, body_h, 26, 2.6, ink, 0.7),
              bg=wash)
    # and the underside of the tank's lip
    c.clipped(cx - r, by - ry * 0.2, 2 * r, ry * 1.3,
              lambda s: hatch_rect(s, 0, 0, 2 * r, ry * 1.3, 40, 1.4, ink, 0.6),
              bg=wash)

    # ink outlines, hand-drawn
    jline(c, cx - r, top, cx - r, by, ink, 1.6, seed=1)
    jline(c, cx + r, top, cx + r, by, ink, 1.6, seed=3)
    joval(c, cx, top, r, ry, ink, 1.6, seed=4)
    # the front half of the bottom ellipse
    c.d.arc([(cx - r) * 1.25, (by - ry) * 1.25, (cx + r) * 1.25, (by + ry) * 1.25],
            0, 180, fill=ink, width=2)
    # cone roof
    apex = (cx, top - r * 0.92)
    jline(c, cx - r * 1.03, top - ry * 0.15, apex[0], apex[1], ink, 1.7, seed=6)
    jline(c, cx + r * 1.03, top - ry * 0.15, apex[0], apex[1], ink, 1.7, seed=7)
    c.d.arc([(cx - r * 1.04) * 1.25, (top - ry - ry * 1.15) * 1.25,
             (cx + r * 1.04) * 1.25, (top + ry * 0.2) * 1.25], 200, 340, fill=ink,
            width=2)
    # finial and flag halyard
    jline(c, apex[0], apex[1], apex[0], apex[1] - r * 0.22, ink, 1.3, seed=8)
    c.dot(apex[0], apex[1] - r * 0.24, 1.6, ink)

    # banding on the body
    for t in (0.30, 0.66):
        y = top + body_h * t
        jline(c, cx - r, y, cx + r, y, ink, 0.9, seed=9 + t, passes=1, jitter=0.4)

    # legs and bracing
    for dx in (-0.82, -0.34, 0.34, 0.82):
        x0 = cx + r * dx
        x1 = cx + r * (dx * 1.16)
        jline(c, x0, by + ry * 0.25, x1, by + r * 0.95, ink, 1.5, seed=dx * 10)
    for y0, y1 in ((by + r * 0.42, by + r * 0.66),):
        for a, b in ((-0.82, -0.34), (0.34, 0.82)):
            jline(c, cx + r * a * 1.06, y0, cx + r * b * 1.13, y1, ink, 0.9,
                  passes=1, seed=a * 3)
            jline(c, cx + r * b * 1.13, y0, cx + r * a * 1.06, y1, ink, 0.9,
                  passes=1, seed=b * 3)

    # ladder on the front-left
    lx0, lx1 = cx - r * 0.20, cx + r * 0.03
    jline(c, lx0, by + r * 0.88, lx0, top + body_h * 0.06, ink, 1.1, seed=11)
    jline(c, lx1, by + r * 0.88, lx1, top + body_h * 0.06, ink, 1.1, seed=12)
    rungs = 9
    for i in range(rungs):
        y = top + body_h * 0.10 + (by - top) * 0.78 * i / (rungs - 1)
        jline(c, lx0, y, lx1, y, ink, 0.9, seed=13 + i, passes=1, jitter=0.3)

    # a hatch band on the tank's lip, the darkest mark on the page
    c.d.arc([(cx - r * 1.0) * 1.25, (top + ry * 0.55) * 1.25,
             (cx + r * 1.0) * 1.25, (top + ry * 2.2) * 1.25], 15, 165, fill=ink,
            width=1)
    return top, apex


def skyline(c, x, y, w, ink=PENCIL, base=None):
    """A low run of far roofs in pencil: they hold the horizon and stay quiet."""
    base = base if base is not None else y + 60
    specs = [(0.00, 26, 0.10), (0.10, 44, 0.09), (0.19, 18, 0.07), (0.26, 38, 0.13),
             (0.39, 12, 0.06), (0.45, 52, 0.11), (0.56, 30, 0.09), (0.65, 46, 0.10),
             (0.75, 22, 0.12), (0.87, 34, 0.10)]
    for u, h, bw in specs:
        bx = x + w * u
        by = base - h
        c.line(bx, base, bx, by, ink, 0.8)
        c.line(bx, by, bx + w * bw, by, ink, 0.8)
        c.line(bx + w * bw, by, bx + w * bw, base, ink, 0.8)
        c.line(bx - 1, base, bx + w * bw + 1, base, ink, 0.9)
        # one window mark per roof, no more
        c.line(bx + w * bw * 0.32, by + 7, bx + w * bw * 0.32, by + 13, ink, 0.7)
        c.line(bx + w * bw * 0.58, by + 7, bx + w * bw * 0.58, by + 13, ink, 0.7)


def wash_edge(x, y, w, h, pts):
    """A wash laid by hand: the tone stops along a slightly uneven line."""
    line_pts = [(x + w * u, y + h * v) for u, v in pts]
    poly = line_pts + [(x + w, y + h * 0.028), (x, y + h * 0.028)]
    c.poly(poly, fill="#E8DEC2")
    inner = [(x, y + h * 0.028), (x + w * 0.30, y + h * 0.028),
             (x + w * 0.30, y + h * 0.34), (x + w * 0.12, y + h * 0.355),
             (x, y + h * 0.345)]
    c.poly(inner, fill="#E0D5B4")
    return line_pts


def wet_edge(c, x, y, w, h, line_pts, upto=0.62, tone="#DCCFA9"):
    """The last stroke of the wash: still wet, still at the brush's footprint."""
    seg = [p for p in line_pts if (p[0] - x) / w >= upto - 0.001]
    if len(seg) < 2:
        return seg[-1]
    for px_, py_, pw in taper(seg, h * 0.042, h * 0.042, 0.5):
        c.dot(px_, py_ + h * 0.006, pw / 2, tone)
    # the water line at the stroke's lower edge, darker and thin
    for px_, py_, pw in taper(seg, h * 0.004, h * 0.003, 0.5):
        c.dot(px_, py_ + h * 0.028, pw / 2, "#C3B694")
    return seg[-1]


def footprint(c, x, y, r=14):
    """What the brush will lay down, at the size it will lay it."""
    c.ellipse(x, y, r, outline=ACCENT, w=1.1)
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        c.line(x + dx * (r + 2), y + dy * (r + 2), x + dx * (r + 7), y + dy * (r + 7),
               ACCENT, 0.9)
    c.dot(x, y, 0.9, ACCENT)


# -------------------------------------------------------------------- screens

def wash_boundary(x, y, w, h, n=34):
    """A wash edge laid by hand: it wanders, and it never sits on a straight line."""
    pts = []
    for i in range(n):
        t = i / (n - 1)
        u = 0.995 - 0.40 * t
        v = (0.015 + 0.44 * (t ** 0.85)
             + math.sin(t * 5.1) * 0.016
             + math.sin(t * 11.3 + 0.7) * 0.007)
        pts.append((x + w * u, y + h * v))
    return pts


def illustration_page(c, x, y, w, h, wet=True):
    """Paper, a wash being laid into the sky, and the ink over both."""
    page(c, x, y, w, h)
    edge = wash_boundary(x, y, w, h)
    poly = edge + [(x + w * 0.995, y + h * 0.70), (x + w * 0.995, y + h * 0.02)]
    c.wash(poly, (222, 205, 165), 150)

    ink_paste(c, x, y, w, h, HERO, crop=HERO_CROP)

    if wet:
        # the last pass of the brush: a wet band along the edge, over the ink
        seg = edge[14:]
        for i, (px_, py_, pw) in enumerate(taper(seg, 15.0, 9.0, 0.55)):
            c.damp(px_, py_ + 1, pw / 2, (203, 183, 140), 62)
        for i, (px_, py_, pw) in enumerate(taper(seg, 2.6, 1.6, 0.55)):
            c.damp(px_, py_ + 6.5, pw / 2, (188, 167, 122), 120)
        return seg[-1]
    return None


def screen_01():
    c = C()
    topbar(c, "Illustration", "rooftop-chase.koma", ART_MID)
    end = illustration_page(c, PAGE_X, PAGE_Y, PAGE_W, PAGE_H)
    if end:
        footprint(c, end[0], end[1] + 4, 13)

    tools = [("Wash", "brush"), ("Pencil", "pencil"), ("Marker", "marker"),
             ("Eraser", "eraser"), ("Lasso", "lasso"), ("Transform", "transform"),
             ("Brush studio", "sliders"), ("Layers", "layers")]
    _, size_ky = rail(c, tools, "Wash", size_px=120, size_max=256, op=0.86,
                      held="size",
                      bottom=[("layers", "6 LAYERS", None),
                              ("colour", "COLOUR", None)])

    x0 = W - RAILW
    bw, bh = 138, 74
    by = min(max(TOP + 10, size_ky - bh / 2), H - STATUS - bh - 16)
    bx = x0 - bw - 28
    c.line(bx + bw, by + bh / 2, x0 + 16, size_ky, HAIR2, 1)
    chip(c, bx, by, bw, bh, "SIZE", "120", "px", "DRAG  UP / DOWN")

    status(c, "Rooftop chase  ·  page 1 of 8  ·  120 px wash",
           ["74 %", "3200 × 2400", "300 dpi"])
    return c


def sheet_stroke(c, x, y, w, h, kind="wash", color=ART, scale=1.0):
    """A sample of what a brush does, drawn the way that brush draws."""
    base = (x + 8, y + h * 0.60)
    mid = (x + w * 0.45, y + h * 0.42)
    end = (x + w - 8, y + h * 0.50)
    pts = [base, (x + w * 0.26, y + h * 0.44), mid, (x + w * 0.72, y + h * 0.38),
           end]
    if kind == "wash":
        for px_, py_, pw in taper(pts, 13 * scale, 10 * scale, 0.6):
            c.damp(px_, py_, pw / 2, (46, 42, 34), 70)
        for px_, py_, pw in taper(pts, 1.4, 0.8, 0.6):
            c.damp(px_, py_ + 4.6 * scale, pw / 2, (52, 47, 38), 120)
    elif kind in ("flat", "grad", "bleed"):
        for i, (px_, py_, pw) in enumerate(taper(pts, 12 * scale, 10 * scale, 0.6)):
            if kind == "flat":
                c.damp(px_, py_, pw / 2, (40, 36, 30), 190)
            elif kind == "grad":
                n = max(1, len(taper(pts, 12 * scale, 10 * scale, 0.6)) - 1)
                c.damp(px_, py_, pw / 2, (40, 36, 30), int(20 + 210 * (1 - i / n)))
            else:
                c.damp(px_, py_, pw / 2, (44, 40, 33), 120)
        if kind == "bleed":
            for i, (px_, py_, pw) in enumerate(taper(pts, 22 * scale, 18 * scale, 0.6)):
                c.damp(px_, py_ + 5, pw / 2, (44, 40, 33), 26)
    elif kind == "pencil":
        for i, (px_, py_, pw) in enumerate(taper(pts, 2.2 * scale, 0.6, 0.6)):
            c.dot(px_ + math.sin(i * 2.3) * 0.5, py_ + math.cos(i * 1.7) * 0.5,
                  max(0.25, pw / 2), color)
    elif kind == "marker":
        for px_, py_, pw in taper(pts, 7.0 * scale, 6.0 * scale, 0.9):
            c.damp(px_, py_, pw / 2, (58, 52, 42), 150)
        for px_, py_, pw in taper(pts, 1.0, 0.6, 0.9):
            c.damp(px_, py_ + 3.4 * scale, pw / 2, (70, 63, 50), 160)
    elif kind == "air":
        for i, (px_, py_, pw) in enumerate(taper(pts, 10.0 * scale, 5.0, 0.8)):
            for k in range(4):
                u = ((i * 37 + k * 53) % 100) / 100.0 - 0.5
                v = ((i * 71 + k * 29) % 100) / 100.0 - 0.5
                c.dot(px_ + u * pw * 1.5, py_ + v * pw * 0.9, 0.3, color)
    elif kind == "eraser":
        for i, (px_, py_) in enumerate(catmull(pts, 12)):
            if (i // 3) % 2:
                continue
            c.ellipse(px_, py_, 3.4 * scale, outline="#7A7263", w=0.8)


def setting_row(c, x, y, w, label, value, v, live=False):
    c.text(x, y, label, 11, "regular", INK2)
    c.text(x + w, y, value, 11, "semibold", INK1, "ra")
    ruled_slider(c, x, y + 15, w, v, live)


def screen_02():
    c = C()
    topbar(c, "Illustration", "rooftop-chase.koma", ART_MID, note="brush panel")
    px, py, pw, ph = 150, 162, 792, 594
    end = illustration_page(c, px, py, pw, ph)
    if end:
        footprint(c, end[0], end[1], 15)

    x = W - RAILW - 340
    y = TOP
    h = H - STATUS - TOP
    panel(c, x, y, 340, h)
    c.caps(x + 24, y + 22, "BRUSH", 7.6, INK3, 1.5)
    c.caps(x + 340 - 24, y + 22, "WET FLAT 01", 7.6, INK4, 1.3, "medium", "r")
    c.d.text(((x + 23) * S, (y + 62) * S), "Wash", font=serif(30), fill=INK1,
             anchor="ls")
    c.caps(x + 24, y + 74, "FLAT · 120 PX · 86 % · PAPER 1", 7.6, INK4, 1.3)

    # the sample sits on paper: one paper area, because ink needs paper
    c.rect(x, y + 94, 340, 116, fill=PAPER)
    sheet_stroke(c, x + 26, y + 106, 288, 92, "wash", scale=1.2)

    yy = y + 226
    setting_row(c, x + 24, yy, 292, "Size", "120 px", 120 / 256)
    setting_row(c, x + 24, yy + 50, 292, "Flow", "78 %", 0.78)
    setting_row(c, x + 24, yy + 100, 292, "Wet edge", "40 %", 0.40)
    setting_row(c, x + 24, yy + 150, 292, "Grain", "12 %", 0.12)
    c.caps(x + 24, yy + 190, "SIZE AND FLOW MIRROR THE RAIL GAUGES", 6.9, INK4, 1.15)

    # the curve, drawn on the board: no box
    cy = y + 470
    c.caps(x + 24, cy, "PRESSURE", 7.4, INK3, 1.5)
    c.caps(x + 316, cy, "EDITED", 7.0, INK4, 1.2, "medium", "r")
    gx0, gy0, gw, gh = x + 24, cy + 22, 292, 84
    for i in range(5):
        c.line(gx0, gy0 + gh * i / 4, gx0 + gw, gy0 + gh * i / 4, INK4, 0.4)
        c.line(gx0 + gw * i / 4, gy0, gx0 + gw * i / 4, gy0 + gh, INK4, 0.4)
    curve = [(gx0, gy0 + gh), (gx0 + gw * 0.22, gy0 + gh * 0.55),
             (gx0 + gw * 0.52, gy0 + gh * 0.26), (gx0 + gw, gy0 + gh * 0.18)]
    spine = catmull(curve, 16)
    for i in range(len(spine) - 1):
        c.line(spine[i][0], spine[i][1], spine[i + 1][0], spine[i + 1][1], INK1, 1.4)
    kx, ky = spine[int(len(spine) * 0.52)]
    c.rect(kx - 4, ky - 4, 8, 8, fill=ACCENT)

    # footer
    fy = y + h - 62
    c.line(x + 24, fy - 16, x + 316, fy - 16, HAIR, 1)
    c.text(x + 24, fy, "Brush Studio", 11.5, "medium", INK1)
    glyph(c, "chevron", x + 128, fy + 1, 12, INK3, 1.3)
    c.text(x + 316, fy, "Done", 11.5, "semibold", INK1, "ra")

    tools = [("Wash", "brush"), ("Pencil", "pencil"), ("Marker", "marker"),
             ("Eraser", "eraser"), ("Lasso", "lasso"), ("Transform", "transform"),
             ("Brush studio", "sliders"), ("Layers", "layers")]
    rail(c, tools, "Wash", size_px=120, size_max=256, op=0.86,
         bottom=[("layers", "6 LAYERS", None), ("colour", "COLOUR", None)])
    status(c, "Rooftop chase  ·  page 1 of 8  ·  brush panel",
           ["74 %", "3200 × 2400", "300 dpi"])
    return c


def screen_03():
    """Brush selection: a shelf beside the rail, not a library over the canvas."""
    c = C()
    topbar(c, "Illustration", "rooftop-chase.koma", ART_MID, note="brush shelf")
    page(c, 108, 150, 744, 558)
    ink_paste(c, 108, 150, 744, 558, HERO, crop=HERO_CROP)

    x = W - RAILW - 384
    y = TOP
    h = H - STATUS - TOP
    c.rect(x, y, 384, h, fill=BOARD)
    c.line(x + 0.5, y, x + 0.5, y + h, HAIR, 1)
    c.caps(x + 24, y + 24, "BRUSHES", 7.8, INK3, 1.6)
    c.caps(x + 384 - 46, y + 24, "34", 7.8, INK4, 1.3, "medium", "r")
    glyph(c, "close", x + 384 - 26, y + 18, 15, INK3, 1.3)

    cats = ["PENCIL", "INK", "WASH", "MARKER", "AIR", "ERASER"]
    cx = x + 24
    for cat in cats:
        on = cat == "WASH"
        w = c.caps(cx, y + 50, cat, 7.4, INK1 if on else INK4, 1.4)
        if on:
            c.line(cx, y + 64, cx + w, y + 64, ACCENT, 1.4)
        cx += w + 18
    c.line(x + 24, y + 84, x + 360, y + 84, HAIR, 1)

    brushes = [("Wet flat", "wash", True), ("Flat wash", "flat", False),
               ("Dry brush", "pencil", False), ("Soft round", "air", False),
               ("Rake", "marker", False), ("Sponge", "air", False),
               ("Fan", "pencil", False), ("Gradient", "grad", False)]
    ry = y + 96
    c.rect(x + 146, ry + 4, 384 - 146, 9 * 66 - 6, fill=PAPER)
    for name, kind, cur in brushes:
        if cur:
            c.rect(x + 14, ry + 22, 2.4, 20, fill=ACCENT)
        c.text(x + 28, ry + 22, name, 12.5, "medium" if cur else "regular",
               INK1 if cur else INK2)
        sheet_stroke(c, x + 158, ry + 1, 214, 58, kind, ART, 0.85)
        c.line(x + 24, ry + 66, x + 140, ry + 66, HAIR, 1)
        ry += 66
    # the row under the finger: its sample is lit, nothing is filled
    c.text(x + 28, ry + 22, "Bleed", 12.5, "medium", INK1)
    sheet_stroke(c, x + 158, ry + 1, 214, 58, "bleed", ART, 0.85)
    c.rect(x + 122, ry + 27, 4, 4, fill=ACCENT)

    fy = y + h - 88
    c.line(x + 24, fy - 18, x + 360, fy - 18, HAIR, 1)
    c.text(x + 24, fy, "All 34 brushes", 11.5, "regular", INK2)
    glyph(c, "chevron", x + 122, fy + 2, 12, INK3, 1.3)
    c.text(x + 24, fy + 34, "New brush", 11.5, "regular", INK2)
    glyph(c, "plus", x + 112, fy + 34, 12, INK3, 1.3)

    tools = [("Wash", "brush"), ("Pencil", "pencil"), ("Marker", "marker"),
             ("Eraser", "eraser"), ("Lasso", "lasso"), ("Transform", "transform"),
             ("Brush studio", "sliders"), ("Layers", "layers")]
    rail(c, tools, "Wash", size_px=120, size_max=256, op=0.86,
         bottom=[("layers", "6 LAYERS", None), ("colour", "COLOUR", None)])
    status(c, "Rooftop chase  ·  brush shelf  ·  wash",
           ["74 %", "3200 × 2400", "300 dpi"])
    return c


def screen_04():
    """Brush Studio: a test sheet on the left, the parameters on the right."""
    c = C()
    topbar(c, "Illustration", "rooftop-chase.koma", ART_MID, note="brush studio")

    c.d.text((108 * S, 132 * S), "Wash", font=serif(36), fill=INK1, anchor="ls")
    c.caps(108, 142, "BRUSH STUDIO  ·  FLAT 01  ·  EDITED 4 MIN AGO", 7.6, INK4, 1.4)

    # the test sheet
    sx, sy, sw, sh = 108, 166, 660, 566
    page(c, sx, sy, sw, sh)
    # three strokes at three sizes, each labelled with the size it was drawn at
    for i, (yy, wmax, label) in enumerate(((0.16, 26, "160 px"), (0.34, 13, "80 px"),
                                           (0.46, 5.0, "24 px"))):
        pts = [(sx + 40, sy + sh * yy), (sx + sw * 0.34, sy + sh * (yy - 0.06)),
               (sx + sw * 0.62, sy + sh * (yy + 0.03)),
               (sx + sw - 40, sy + sh * (yy - 0.05))]
        for px_, py_, pw in taper(pts, wmax, wmax * 0.25, 0.6):
            c.damp(px_, py_, pw / 2, (30, 27, 22), 230 if wmax < 10 else 86)
        if wmax > 10:
            for px_, py_, pw in taper(pts, 1.4, 0.9, 0.6):
                c.damp(px_, py_ + wmax * 0.30, pw / 2, (34, 31, 25), 90)
        c.caps(sx + 40, sy + sh * yy - 26, label, 6.8, "#8B8370", 1.1)
    # a wash field, to show the wet edge the brush is known for
    patch = []
    pcx, pcy = sx + sw * 0.50, sy + sh * 0.695
    prx, pry = sw * 0.415, sh * 0.105
    for i in range(72):
        t = 2 * math.pi * i / 72
        rr = 1 + 0.035 * math.sin(t * 3 + 1.1) + 0.02 * math.sin(t * 7 + 0.4)
        patch.append((pcx + prx * rr * math.cos(t), pcy + pry * rr * math.sin(t)))
    c.wash(patch, (222, 205, 165), 160)
    c.wash(patch, (214, 196, 154), 40)
    # the dab ladder: what the tip actually is
    c.caps(sx + 40, sy + sh - 46, "TIP", 7.0, "#8B8370", 1.3)
    for i in range(6):
        r = 3 + i * 5.2
        c.ellipse(sx + 100 + i * 62, sy + sh - 42, r, fill="#E6DDC7",
                  outline=ART, w=1.1)
        c.caps(sx + 100 + i * 62, sy + sh - 22, f"{int(12 + i * 24)}", 6.6,
               "#8B8370", 1.0, "medium", "c")

    # the parameters
    gx, gw = 830, 540
    c.line(796, 96, 796, H - STATUS - 40, HAIR, 1)
    y = 120
    c.caps(gx, y, "SHAPE", 7.6, INK3, 1.5)
    c.caps(gx + gw, y, "RASTER", 7.0, INK4, 1.2, "medium", "r")
    y += 30
    for label, value, v in (("Size", "120 px", 120 / 256),
                            ("Taper in", "34 %", 0.34),
                            ("Taper out", "62 %", 0.62)):
        setting_row(c, gx, y, gw, label, value, v)
        y += 50
    y += 6
    c.line(gx, y, gx + gw, y, HAIR, 1)

    y += 26
    c.caps(gx, y, "DENSITY", 7.6, INK3, 1.5)
    y += 30
    for label, value, v in (("Flow", "78 %", 0.78),
                            ("Wet edge", "40 %", 0.40),
                            ("Grain", "12 %", 0.12)):
        setting_row(c, gx, y, gw, label, value, v)
        y += 50
    y += 6
    c.line(gx, y, gx + gw, y, HAIR, 1)

    y += 26
    c.caps(gx, y, "PRESSURE", 7.6, INK3, 1.5)
    c.caps(gx + gw, y, "SIZE AND FLOW", 7.0, INK4, 1.2, "medium", "r")
    p0y = y + 22
    for i in range(5):
        c.line(gx, p0y + 110 * i / 4, gx + 300, p0y + 110 * i / 4, INK4, 0.4)
        c.line(gx + 300 * i / 4, p0y, gx + 300 * i / 4, p0y + 110, INK4, 0.4)
    curve = [(gx, p0y + 110), (gx + 70, p0y + 62), (gx + 160, p0y + 30),
             (gx + 300, p0y + 20)]
    spine = catmull(curve, 18)
    for i in range(len(spine) - 1):
        c.line(spine[i][0], spine[i][1], spine[i + 1][0], spine[i + 1][1], INK1, 1.5)
    kx, ky = spine[int(len(spine) * 0.55)]
    c.rect(kx - 4, ky - 4, 8, 8, fill=ACCENT)
    c.caps(gx, p0y + 122, "LIGHT", 6.6, INK4, 1.1)
    c.caps(gx + 300, p0y + 122, "HEAVY", 6.6, INK4, 1.1, "medium", "r")
    c.caps(gx + 330, p0y + 46, "LINEAR", 6.8, INK1, 1.2)
    c.line(gx + 330, p0y + 58, gx + 330 + c.caps_w("LINEAR", 6.8, 1.2), p0y + 58,
           ACCENT, 1.2)
    c.caps(gx + 330, p0y + 70, "SMOOTHED", 6.8, INK4, 1.2)

    # texture thumbnails: paper, canvas, none
    tx, ty = gx, p0y + 154
    c.caps(gx, ty, "TEXTURE", 7.6, INK3, 1.5)
    ty += 16
    for i, (name, sel) in enumerate((("TOOTH", True), ("CANVAS", False),
                                     ("NONE", False))):
        bx = tx + i * 118
        c.rect(bx, ty, 100, 74, fill=PAPER)
        if i == 0:
            for k in range(90):
                c.dot(bx + (k * 37) % 96 + 2, ty + (k * 53) % 70 + 2, 0.7,
                      "#B9B09A")
        elif i == 1:
            for k in range(0, 96, 7):
                c.line(bx + k, ty + 2, bx + k, ty + 72, "#C6BDA7", 0.6)
            for k in range(0, 72, 7):
                c.line(bx + 2, ty + k, bx + 98, ty + k, "#CFC6B0", 0.6)
        if sel:
            c.rect(bx - 3, ty - 3, 106, 80, outline=ACCENT, width=1.1)
        c.caps(bx, ty + 80, name, 6.8, INK2 if sel else INK4, 1.2)

    # footer
    fy = H - STATUS - 34
    c.line(gx - 24, fy - 22, gx + gw, fy - 22, HAIR, 1)
    c.text(108, fy, "Revert", 11.5, "regular", INK3)
    c.text(178, fy, "Duplicate", 11.5, "regular", INK3)
    bw = 96
    c.rect(gx + gw - bw, fy - 12, bw, 34, fill=INK1)
    c.text(gx + gw - bw + 24, fy - 2, "Done", 11.5, "semibold", BOARD)

    tools = [("Wash", "brush"), ("Pencil", "pencil"), ("Marker", "marker"),
             ("Eraser", "eraser"), ("Lasso", "lasso"), ("Transform", "transform"),
             ("Brush studio", "sliders"), ("Layers", "layers")]
    rail(c, tools, "Brush studio", size_px=120, size_max=256, op=0.86,
         bottom=[("layers", "6 LAYERS", None), ("colour", "COLOUR", None)])
    status(c, "Rooftop chase  ·  brush studio  ·  wash",
           ["120 px", "78 % flow", "paper 1"])
    return c


PANEL_NOTES = ["W · static", "M · pan →", "CU · 50 mm", "M · push in",
               "W · static", "CU · hand"]


def screen_05():
    """Storyboard: the board on paper, shots listed at the side, pages below."""
    c = C()
    topbar(c, "Storyboard", "rooftop-chase.koma", ART_MID, note="board 1 / 8")

    bx, by, bw, bh = 64, 116, 1000, 700
    page(c, bx, by, bw, bh)
    # the sheet's own header
    c.caps(bx + 28, by + 22, "ROOFTOP CHASE  ·  SCENE 04", 7.6, "#6B6455", 1.4)
    c.caps(bx + bw - 28, by + 22, "BOARD 1 OF 8", 7.6, "#8B8370", 1.3, "medium", "r")
    c.line(bx + 28, by + 36, bx + bw - 28, by + 36, "#D5CCB6", 1)

    cols, rows = 3, 2
    m, gut = 28, 28
    items = [("A1", (170, 120, 620, 600)), ("A2", (300, 150, 470, 450)),
             ("A3", (470, 170, 330, 330)), ("A4", (250, 330, 470, 450)),
             ("A5", (560, 200, 470, 450)), ("A6", (430, 210, 380, 380))]
    pw = (bw - 2 * m - (cols - 1) * gut) / cols
    ph = (bh - 2 * m - (rows - 1) * gut - 34) / rows
    for i, (letter, crop) in enumerate(items):
        col, row = i % cols, i // cols
        px_ = bx + m + col * (pw + gut)
        py_ = by + 52 + m + row * (ph + gut)
        c.rect(px_, py_, pw, ph, fill=PAPER, outline="#7A7263", width=1.1)
        # the frame is cropped: each panel shows a different part of the leap
        c.clipped(px_ + 1, py_ + 1, pw - 2, ph - 2,
                  lambda s, cr=crop: ink_paste(s, 0, 0, pw - 2, ph - 2, LEAP,
                                               crop=(cr[0], cr[1],
                                                     cr[0] + cr[2],
                                                     cr[1] + cr[3])),
                  bg=PAPER)
        c.caps(px_, py_ - 12, letter, 7.4, "#6B6455", 1.3)
        c.caps(px_ + pw, py_ - 12, PANEL_NOTES[i], 6.9, "#8B8370", 1.1,
               "medium", "r")
        if i == 2:   # the shot being worked on
            c.rect(px_ - 3, py_ - 3, pw + 6, ph + 6, outline=ACCENT, width=1.1)

    # page strip: three pages, this one current
    sy = by + bh + 22
    for i in range(3):
        tx = bx + i * 96
        c.rect(tx, sy, 74, 52, fill=PAPER, outline="#C9C0AA" if i else None,
               width=0.8)
        if i == 0:
            c.clipped(tx + 1, sy + 1, 72, 50,
                      lambda s: ink_paste(s, 0, 0, 72, 50, LEAP,
                                          crop=(150, 20, 710, 580)), bg=PAPER)
            c.rect(tx, sy, 74, 52, outline=ACCENT, width=1.1)
        c.caps(tx, sy + 60, f"{i+1}", 6.8, INK3 if i == 0 else INK4, 1.0)
    c.caps(bx + 320, sy + 18, "BOARD 1  ·  6 SHOTS  ·  8 SEC", 7.0, INK4, 1.2)
    c.text(bx + 320, sy + 32, "+ Add page", 10.5, "regular", INK3)

    # the shot list
    px2 = W - RAILW - 300
    panel(c, px2, TOP, 300, H - STATUS - TOP)
    c.caps(px2 + 22, TOP + 22, "SCENE 04", 7.6, INK3, 1.5)
    c.d.text(((px2 + 21) * S, (TOP + 62) * S), "Rooftop chase", font=serif(23),
             fill=INK1, anchor="ls")
    c.caps(px2 + 22, TOP + 72, "6 SHOTS  ·  8 SEC  ·  DAY", 7.2, INK4, 1.2)
    y = TOP + 100
    for i, (letter, note) in enumerate(zip("A1 A2 A3 A4 A5 A6".split(),
                                           PANEL_NOTES)):
        on = i == 2
        if on:
            c.rect(px2 + 22, y + 14, 2.4, 20, fill=ACCENT)
        c.text(px2 + 34, y + 16, letter, 11, "semibold" if on else "regular",
               INK1 if on else INK2)
        c.caps(px2 + 74, y + 18, note, 6.9, INK3 if on else INK4, 1.1)
        c.text(px2 + 278, y + 16, ["1+0", "2+0", "1+0", "3+0", "2+0", "1+0"][i],
               10, "regular", INK3 if not on else INK1, "ra")
        c.line(px2 + 22, y + 46, px2 + 278, y + 46, HAIR, 1)
        y += 46
    c.text(px2 + 22, y + 22, "Add shot", 11, "regular", INK3)
    glyph(c, "plus", px2 + 76, y + 24, 11, INK3, 1.2)

    tools = [("Pencil", "pencil"), ("Frame", "frame"), ("Text", "text"),
             ("Lasso", "lasso"), ("Transform", "transform"),
             ("Brush studio", "sliders"), ("Layers", "layers")]
    rail(c, tools, "Pencil", size_px=9, size_max=256, op=1.0,
         bottom=[("layers", "2 LAYERS", None), ("colour", "COLOUR", None)])
    status(c, "Rooftop chase  ·  storyboard  ·  board 1 of 8  ·  A3 selected",
           ["62 %", "board 1", "8 shots"])
    return c


def ball(c, x, y, r, squash=0.0, ink=ART):
    rx, ry = r * (1 + squash), r * (1 - squash)
    c.oval(x, y, rx, ry, fill=PAPER, outline=ink, w=1.5)
    hatch_ellipse(c, x + rx * 0.20, y + ry * 0.04, rx * 0.74, ry * 0.90, 13, 0.55,
                  ink, 0.7)


def ground_shadow(c, x, y, rx, ry):
    pts = [(x + rx * math.cos(a * math.pi / 16), y + ry * math.sin(a * math.pi / 16))
           for a in range(32)]
    c.wash(pts, (58, 53, 43), 30)
    c.line(x - rx, y, x + rx, y, "#9A917C", 0.5)


def screen_06():
    """Animate: the drawing is the screen; the timeline is a strip beneath it."""
    c = C()
    topbar(c, "Animate", "rooftop-chase.koma", ART_MID, note="scene 04 · 12 fps")

    px, py, pw, ph = 150, 92, 860, 630
    page(c, px, py, pw, ph)

    def art(s):
        gy = ph * 0.88
        s.line(0, gy, pw, gy, ART, 1.2)
        s.line(0, gy + 9, pw, gy + 9, ART, 0.7)
        # the pencil guide the animator drew before the keys
        spine = catmull([(pw * 0.18, ph * 0.52), (pw * 0.36, ph * 0.30),
                         (pw * 0.62, ph * 0.28), (pw * 0.82, ph * 0.58)], 22)
        for i in range(len(spine) - 1):
            s.line(spine[i][0], spine[i][1], spine[i + 1][0], spine[i + 1][1],
                   "#C6BDA7", 0.7)
        fig_w, fig_h = pw * 0.40, ph * 0.44
        for (fx, fy, a, label) in ((pw * 0.295, ph * 0.470, 0.16, "A3"),
                                   (pw * 0.575, ph * 0.315, 1.0, "A4"),
                                   (pw * 0.815, ph * 0.585, 0.14, "A5")):
            ink_paste(s, fx - fig_w / 2, fy - fig_h / 2, fig_w, fig_h, FIGURE,
                      crop=FIGURE_CROP, alpha=a)
            s.caps(fx - 74, fy - fig_h / 2 - 16, label, 6.8,
                   "#5F5949" if a > 0.5 else "#8B8370", 1.1)
    paper_clip(c, px, py, pw, ph, art)

    # --- the strip --------------------------------------------------------
    ty = 748
    c.line(0, ty, W - RAILW, ty, HAIR, 1)
    c.caps(20, ty + 12, "TIMELINE  ·  SCENE 04", 7.2, INK4, 1.4)
    c.caps(W - RAILW - 20, ty + 12, "12 FPS  ·  HOLDS ON FOURS", 7.2, INK4, 1.2,
           "medium", "r")

    glyph(c, "prev", 22, ty + 36, 16, INK2, 1.4)
    glyph(c, "play", 56, ty + 36, 16, INK1, 1.4)
    glyph(c, "next", 90, ty + 36, 16, INK2, 1.4)
    c.text(126, ty + 34, "07", 14, "semibold", INK1)
    c.text(152, ty + 38, "/ 24", 9.5, "regular", INK3)

    rx0, rx1 = 210, W - RAILW - 132
    cols = 24
    cw = (rx1 - rx0) / cols
    for f in range(cols + 1):
        x = rx0 + f * cw
        c.line(x, ty + 34, x, ty + 42 if f % 4 == 0 else ty + 38, HAIR2, 1)
        if f % 4 == 0 and f < cols:
            c.text(x + 3, ty + 21, str(f + 1), 7.2, "regular", INK4)
    layers = [("BALL", [(1, 2), (3, 2), (7, 3), (10, 4), (14, 2), (16, 4), (20, 5)]),
              ("SHADOW", [(1, 2), (3, 2), (7, 3), (10, 4), (14, 2), (16, 4),
                          (20, 5)]),
              ("BG", [(1, 24)])]
    for li, (name, spans) in enumerate(layers):
        ry = ty + 46 + li * 20
        c.caps(20, ry + 4, name, 6.8, INK4, 1.1)
        c.line(rx0, ry, rx1, ry, HAIR, 1)
        for start, length in spans:
            x = rx0 + (start - 1) * cw
            w = length * cw
            on = li == 0 and start == 7
            if on:
                c.wash([(x + 1, ry + 3), (x + w - 1, ry + 3), (x + w - 1, ry + 15),
                        (x + 1, ry + 15)], (196, 80, 47), 150)
                c.rect(x + 1, ry + 3, 2, 12, fill=ACCENT)
            else:
                c.rect(x + 1, ry + 3, w - 2, 12, outline=INK4, width=0.7)
    c.line(rx0, ty + 46 + 3 * 20, rx1, ty + 46 + 3 * 20, HAIR, 1)

    phx = rx0 + 6.5 * cw
    c.line(phx, ty + 16, phx, ty + 106, ACCENT, 1.2)

    # the way into the sheet, at the strip's end
    c.line(W - RAILW - 120, ty + 24, W - RAILW - 120, ty + 92, HAIR, 1)
    glyph(c, "sheet", W - RAILW - 100, ty + 40, 16, INK2, 1.3)
    c.caps(W - RAILW - 78, ty + 43, "X-SHEET", 7.2, INK2, 1.2)
    c.caps(W - RAILW - 78, ty + 57, "OPEN", 6.6, INK4, 1.1)

    tools = [("Pencil", "pencil"), ("Wash", "brush"), ("Marker", "marker"),
             ("Eraser", "eraser"), ("Lasso", "lasso"), ("Transform", "transform"),
             ("Brush studio", "sliders"), ("Layers", "layers")]
    rail(c, tools, "Pencil", size_px=9, size_max=256, op=1.0,
         bottom=[("layers", "3 LAYERS", None), ("colour", "COLOUR", None)])
    status(c, "Rooftop chase  ·  animate  ·  drawing A3  ·  held 3 frames",
           ["63 %", "frame 7 / 24", "12 fps"])
    return c


def screen_07():
    """The X-sheet, opened on demand: a paper sheet over the drawing."""
    c = C()
    topbar(c, "Animate", "rooftop-chase.koma", ART_MID, note="x-sheet")

    sx, sy, sw, sh = 44, 74, 1316, 806
    c.rect(sx, sy, sw, sh, fill=PAPER)
    c.line(sx, sy, sx + sw, sy, "#8A8271", 1)

    c.d.text(((sx + 28) * S, (sy + 48) * S), "X-sheet", font=serif(27), fill=ART,
             anchor="ls")
    c.caps(sx + 148, sy + 44, "ROOFTOP CHASE  ·  SCENE 04  ·  DRAWING A3  ·  FRAME 7",
           7.2, "#7B7462", 1.25)
    c.caps(sx + sw - 76, sy + 44, "12 FPS  ·  24 FRAMES  ·  3 LAYERS", 7.2,
           "#7B7462", 1.2, "medium", "r")
    glyph(c, "close", sx + sw - 38, sy + 30, 16, "#6B6455", 1.3)
    c.line(sx + 28, sy + 64, sx + sw - 28, sy + 64, "#8A8271", 1)

    cols = [("F", 34), ("DIAL", 54), ("BALL", 244), ("SHADOW", 208), ("BG", 208),
            ("CAMERA", 150), ("NOTE", None)]
    xcs = {}
    cx = sx + 28
    for name, wdt in cols:
        wdt = wdt if wdt else (sx + sw - 28 - cx)
        xcs[name] = (cx, wdt)
        c.caps(cx + 8, sy + 76, name, 6.8, "#7B7462", 1.25)
        cx += wdt
    hy = sy + 94
    c.line(sx + 28, hy, sx + sw - 28, hy, "#8A8271", 1)

    nframes = 16
    rows_top = hy
    rows_h = sy + sh - 62 - rows_top
    rh = rows_h / nframes
    rows_bot = rows_top + nframes * rh
    lx, rx = sx + 28, sx + sw - 28

    spans = [("A1", 1, 2), ("A2", 3, 4), ("A3", 7, 9), ("A4", 10, 13),
             ("A5", 14, 15)]

    def celly(f):
        return rows_top + (f - 1) * rh

    # the ruled sheet: frame numbers, dial, and one light rule per frame
    for f in range(1, nframes + 1):
        ry = celly(f)
        cur = f == 7
        c.text(xcs["F"][0] + 12, ry + rh / 2 - 6, f"{f:02d}", 9, "regular",
               "#3B372E" if cur else "#8B8370")
        if f % 2 == 0:
            c.text(xcs["DIAL"][0] + 12, ry + rh / 2 - 6, str(f * 2), 9,
                   "regular", "#8B8370")
        c.line(lx, ry, rx, ry, "#D5CCB6", 1)
    c.line(lx, rows_bot, rx, rows_bot, "#D5CCB6", 1)

    # the current frame, marked at the head of its line
    c.rect(xcs["F"][0] + 6, celly(7), 2.4, rh, fill=ACCENT)

    # the drawing columns: one cell per exposure, not one per frame
    ballx, ballw = xcs["BALL"]
    shx, shw = xcs["SHADOW"]
    for name, a_, b_ in spans:
        y0 = celly(a_)
        hh = (b_ - a_ + 1) * rh
        # a cell is paper over the rules, then its own border
        c.rect(ballx + 1, y0 + 1, ballw - 2, hh - 2, fill=PAPER,
               outline="#BDB4A0", width=0.9)
        if a_ <= 7 <= b_:
            c.rect(ballx + 1, y0 + 1, ballw - 2, hh - 2, fill=None,
                   outline=ACCENT, width=1.0)
        c.clipped(ballx + 9, y0 + 8, 54, 30,
                  lambda s, cc=(470, 175, 790, 505): ink_paste(
                      s, 0, 0, 54, 30, LEAP, crop=cc), bg=PAPER)
        c.text(ballx + 74, y0 + 12, name, 10, "semibold", "#3B372E")
        c.caps(ballx + 74, y0 + 28, f"{b_ - a_ + 1} FRAMES  ·  HELD", 6.2,
               "#8B8370", 1.0)
        # the shadow follows the same exposure
        c.rect(shx + 1, y0 + 1, shw - 2, hh - 2, fill=PAPER, outline="#D8CFB9",
               width=0.8)
        c.text(shx + 12, y0 + 10, name, 9.5, "regular", "#5F5949")
        if a_ <= 7 <= b_:
            # the hold's lower edge: drag it to extend
            c.line(ballx + 130, y0 + hh - 1, ballx + 176, y0 + hh - 1, ACCENT, 2)
            c.rect(ballx + 148, y0 + hh - 5, 10, 8, fill=ACCENT)

    # the background, held for the whole shot
    bgx, bgw = xcs["BG"]
    c.rect(bgx + 1, rows_top + 1, bgw - 2, nframes * rh - 2, fill=PAPER,
           outline="#D8CFB9", width=0.8)
    c.text(bgx + 12, rows_top + 10, "BG 01", 9.5, "regular", "#5F5949")
    c.caps(bgx + 56, rows_top + 12, "HELD, ALL 24 FRAMES", 6.2, "#8B8370", 1.0)

    # the camera move, over the four frames it runs
    camx, camw = xcs["CAMERA"]
    c.rect(camx + 1, celly(10) + 1, camw - 2, 4 * rh - 2, fill=PAPER,
           outline="#D8CFB9", width=0.8)
    c.text(camx + 12, celly(10) + 10, "pan →", 9.5, "regular", "#5F5949")
    c.caps(camx + 12, celly(10) + 26, "EASE IN, 4 FRAMES", 6.0, "#8B8370", 1.0)

    # the note on the current drawing
    nx, nw = xcs["NOTE"]
    c.caps(nx + 10, celly(7) + rh / 2 - 4, "HOLD 3  ·  ADD 2 INBETWEENS", 6.4,
           "#7B7462", 1.1)
    c.caps(nx + 10, celly(10) + 10, "CAMERA PASSES THE TANK", 6.4, "#7B7462", 1.1)

    # column rules, drawn last so the sheet reads as a ruled table
    for name in ("DIAL", "BALL", "SHADOW", "BG", "CAMERA", "NOTE"):
        cx_ = xcs[name][0]
        c.line(cx_, rows_top, cx_, rows_bot, "#C9C0AA", 1)

    # the sheet's own command row
    fy = sy + sh - 38
    c.line(sx + 28, fy - 20, sx + sw - 28, fy - 20, "#8A8271", 1)
    xx = sx + 28
    for label in ("Insert", "Remove", "Extend", "Copy", "Paste"):
        tw = c.text(xx, fy, label, 10.5, "regular", "#3B372E")
        xx += tw + 26
    c.caps(sx + sw - 240, fy + 2, "A3  ·  FRAMES 7–9", 6.8,
           "#8B8370", 1.1, "medium", "r")
    c.text(sx + sw - 84, fy, "Done", 10.5, "semibold", "#3B372E")

    status(c, "Rooftop chase  ·  x-sheet  ·  A3 selected  ·  frames 7–9",
           ["12 fps", "24 frames", "3 layers"])
    return c


def screen_08():
    """Project creation: a printed form on the desk, not a wizard."""
    c = C()
    c.rect(0, 0, W, H, fill=BOARD)
    # a hint of the workspace behind, unlit
    c.line(0, TOP, W, TOP, HAIR, 1)
    c.caps(20, 20, "KOMA-SAN", 8.4, INK3, 2.0)
    c.caps(W - 20, 20, "NO DOCUMENT OPEN", 7.6, INK4, 1.4, "medium", "r")

    mx, my, mw, mh = 300, 132, 936, 700
    c.rect(mx, my, mw, mh, fill=PAPER)

    # left: the page at its proportion, measured
    lx = mx + 56
    c.caps(lx, my + 46, "NEW PROJECT", 7.6, "#8B8370", 1.5)
    c.d.text(((lx - 2) * S, (my + 92) * S), "Rooftop chase", font=serif(27),
             fill=ART, anchor="ls")

    px_, py_ = lx + 22, my + 136
    pw_, ph_ = 320, 240
    c.rect(px_, py_, pw_, ph_, fill="#FDFCF6", outline="#B9B09A", width=1.1)
    # dimension lines, drawn the way a drafting sheet draws them
    c.line(px_ - 18, py_, px_ - 18, py_ + ph_, "#B9B09A", 1)
    for yy in (py_, py_ + ph_):
        c.line(px_ - 18, yy, px_ - 8, yy, "#B9B09A", 1)
    c.line(px_, py_ - 18, px_ + pw_, py_ - 18, "#B9B09A", 1)
    for xx in (px_, px_ + pw_):
        c.line(xx, py_ - 18, xx, py_ - 8, "#B9B09A", 1)
    c.caps(px_ + pw_ / 2, py_ - 30, "3200 PX", 6.8, "#7B7462", 1.3, "medium", "c")
    c.d.text(((px_ - 26) * S, (py_ + ph_ / 2) * S), "2400 px",
             font=font("medium", 8.2), fill="#7B7462", anchor="rs")
    c.caps(px_, py_ + ph_ + 14, "271 × 203 MM  ·  300 DPI  ·  SRGB", 7.0,
           "#8B8370", 1.2)
    c.caps(px_ + pw_, py_ + ph_ + 14, "37.9 MB", 7.0, "#8B8370", 1.2, "medium", "r")

    # presets, as proportions rather than names in boxes
    c.caps(lx, my + 424, "PRESET", 7.2, "#8B8370", 1.4)
    for i, (name, w_, h_) in enumerate((("PRINT", 0.75, 0.56), ("SCREEN", 0.75, 0.42),
                                        ("SQUARE", 0.60, 0.60))):
        bx_ = lx + i * 116
        bw_, bh_ = 78, 78
        c.rect(bx_, my + 440, bw_, bh_, fill=None, outline="#C9C0AA", width=0.8)
        rw, rh = w_ * bw_ * 0.78, h_ * bh_ * 0.86
        c.rect(bx_ + (bw_ - rw) / 2, my + 440 + (bh_ - rh) / 2, rw, rh,
               fill=None, outline=ART if i == 0 else "#8B8370", width=1.1)
        c.caps(bx_, my + 528, name, 6.8, ART if i == 0 else "#8B8370", 1.2)
    c.caps(lx, my + 556, "4 : 3  ·  3200 × 2400  ·  300 DPI", 6.8, "#8B8370", 1.1)

    # right: the form, ruled, not boxed
    fx = mx + 500
    fw = 388
    c.line(fx - 22, my + 46, fx - 22, my + mh - 46, "#D9D0BA", 1)

    def field(y, label, value, note=None, caret=False):
        c.caps(fx, y, label, 6.8, "#8B8370", 1.3)
        c.text(fx, y + 16, value, 13, "regular", ART)
        if caret:
            vw = c.tw(value, 13)
            c.line(fx + vw + 2, y + 14, fx + vw + 2, y + 32, ART, 1.2)
        if note:
            c.caps(fx + fw, y + 18, note, 6.8, "#8B8370", 1.1, "medium", "r")
        c.line(fx, y + 40, fx + fw, y + 40, "#C9C0AA", 1)

    field(my + 52, "NAME", "rooftop-chase.koma", "KOMA DOCUMENT", caret=True)
    field(my + 108, "TYPE", "Illustration", "OF 3")

    # the three workspaces, as words with one chosen
    yy = my + 176
    c.caps(fx, yy, "WORKSPACE", 6.8, "#8B8370", 1.3)
    xx = fx
    for i, name in enumerate(("Illustration", "Storyboard", "Animate")):
        on = i == 0
        tw = c.text(xx, yy + 16, name, 12.5, "medium" if on else "regular",
                    ART if on else "#9C9480")
        if on:
            c.line(xx, yy + 34, xx + tw, yy + 34, ACCENT, 1.4)
        xx += tw + 22

    field(my + 246, "PAGES", "1", None)
    field(my + 302, "BLEED", "0 mm", "PRINT SAFE")
    field(my + 358, "COLOUR", "sRGB", "8 BIT")
    field(my + 414, "BACKGROUND", "Paper white", "PAPER 1")

    c.caps(fx, my + 486, "TEMPLATE", 6.8, "#8B8370", 1.3)
    c.text(fx, my + 502, "Line art  ·  Colour  ·  Sketch", 12, "regular", ART)
    c.line(fx, my + 526, fx + fw, my + 526, "#C9C0AA", 1)

    # the dialog's own actions
    ay = my + mh - 52
    c.text(fx, ay, "Cancel", 11.5, "regular", "#6B6455")
    bw2 = 138
    c.rect(fx + fw - bw2, ay - 12, bw2, 38, fill=ART)
    c.text(fx + fw - bw2 + 26, ay - 1, "Create page", 11.5, "semibold", PAPER)
    c.caps(fx + fw, ay + 30, "NO FILE IS WRITTEN UNTIL YOU DRAW", 6.4,
           "#9A917C", 1.1, "medium", "r")
    return c


SCREENS = {"01": ("01-illustration", screen_01),
           "02": ("02-brush-panel", screen_02),
           "03": ("03-brush-shelf", screen_03),
           "04": ("04-brush-studio", screen_04),
           "05": ("05-storyboard", screen_05),
           "06": ("06-animate", screen_06),
           "07": ("07-xsheet", screen_07),
           "08": ("08-project", screen_08)}


if __name__ == "__main__":
    keys = [k for k in sys.argv[1:] if k in SCREENS] or list(SCREENS)
    for k in keys:
        name, fn = SCREENS[k]
        print(fn().save(f"{name}-1920x1200.png"))
