"""Koma-San, second visual study: eight screens.

Run:  /tmp/venv/bin/python tools/design/v2.py [01 02 ...]
Out:  docs/design/mockups/v2/*-1920x1200.png

The three workspaces are not three skins of one layout:

  Illustration  follows Procreate - the page owns the screen, the tool cluster is one
                row, size and opacity live in a dedicated dock at the left edge, and
                everything else is a contextual panel that opens beside the tool.
  Storyboard    follows Clip Studio's Studio mode - a command bar, framed palettes in
                columns, a dense board page in the middle, a page strip along the
                bottom, notes in the margin where a board artist writes them.
  Animate       follows Clip Studio's timeline - a tool rail, the drawing, and an
                exposure timeline whose rows are the scene's layers.

All eight are drawn at 1920 x 1200 (the Redmi Pad SE in landscape) from the 1536 x 960
logical grid.
"""

from __future__ import annotations

import math
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from v2kit import (  # noqa: E402
    S, W, H, DARK, LIGHT, C, canvas, glyph, text, label, bar, icon_btn, icon_row,
    sep, palette, hline, hslider, vslider, switch, field, button, tabs, row,
    page, fit, skyline, runner, ball, contact_shadow, stroke, hatch, catmull,
    progress, swatch, save, clipped, status_bar,
)

TB = 40
ST = 26
ART_INK = "#201E1A"
ART_PENCIL = "#C2BAa9"
ART_FAINT = "#D9D2C2"


# === the drawing on the page ================================================

def head(c, x, y, w, h, ink=ART_INK, pencil=ART_PENCIL):
    """A profile drawn in one line, with the construction left showing underneath.

    No framing circle: a real page has an axis line and an eye line, drawn lightly,
    and the drawing sits on top of them.
    """
    def P(u, v):
        return (x + u * w, y + v * h)

    c.line([P(0.500, 0.02), P(0.500, 0.92)], pencil, 1)
    c.line([P(0.10, 0.312), P(0.78, 0.302)], pencil, 1)

    profile = [P(0.60, 0.07), P(0.45, 0.09), P(0.36, 0.17), P(0.33, 0.245),
               P(0.345, 0.305), P(0.245, 0.385), P(0.300, 0.405), P(0.285, 0.435),
               P(0.315, 0.453), P(0.293, 0.474), P(0.315, 0.495), P(0.298, 0.523),
               P(0.335, 0.556), P(0.400, 0.600), P(0.520, 0.616), P(0.600, 0.552),
               P(0.660, 0.450), P(0.720, 0.300), P(0.700, 0.140), P(0.600, 0.07)]
    stroke(c, profile, 3.0, ink, taper=0.18)

    ex, ey = P(0.372, 0.298)
    c.arc(ex - 0.048 * w, ey - 0.022 * h, 0.096 * w, 0.040 * h, 185, 355, ink, 2.0)
    c.circle(ex + 0.006 * w, ey + 0.002 * h, 0.014 * min(w, h), fill=ink)
    stroke(c, [P(0.318, 0.252), P(0.380, 0.236), P(0.452, 0.250)], 3.2, ink)
    stroke(c, [P(0.545, 0.395), P(0.600, 0.420), P(0.592, 0.485), P(0.545, 0.500)],
           1.5, ink)

    sweeps = [(0.560, 0.075, 0.700, 0.200, 0.760, 0.400, 0.740, 0.600),
              (0.520, 0.070, 0.660, 0.220, 0.720, 0.420, 0.700, 0.640),
              (0.480, 0.075, 0.610, 0.230, 0.665, 0.430, 0.650, 0.610),
              (0.610, 0.090, 0.740, 0.230, 0.790, 0.380, 0.770, 0.520),
              (0.630, 0.130, 0.760, 0.280, 0.800, 0.360, 0.780, 0.440)]
    for i, (a, b, cc_, d_, e_, f_, g, hh) in enumerate(sweeps):
        stroke(c, [P(a, b), P(cc_, d_), P(e_, f_), P(g, hh)], 2.4 - i * 0.25, ink,
               taper=0.35)

    stroke(c, [P(0.395, 0.600), P(0.380, 0.700), P(0.235, 0.800)], 2.6, ink)
    stroke(c, [P(0.560, 0.610), P(0.585, 0.700), P(0.760, 0.790)], 2.4, ink)
    stroke(c, [P(0.300, 0.760), P(0.480, 0.800), P(0.640, 0.760)], 1.7, ink)

    # the shadow side, hatched inside the jaw: tone, not decoration
    for i in range(9):
        t = i / 8.0
        c.line([P(0.285 + t * 0.09, 0.66 + t * 0.02),
                P(0.325 + t * 0.09, 0.80 - t * 0.03)], "#8A8375", 1)


def rooftop(c, x, y, w, h, ink=ART_INK, pencil=ART_PENCIL):
    """The page's drawing: the rooftop the project is named after.

    Ink line work - buildings with windows, a washing line, a figure on the parapet,
    a moon - and one hatched shadow. Drawn inside the page box, never outside it.
    """
    horizon = y + h * 0.775

    # moon, in one thin line
    c.circle(x + w * 0.855, y + h * 0.145, w * 0.045, outline=pencil, width=1.2)

    # birds
    for bx, by, bs in ((0.62, 0.12, 1.0), (0.68, 0.17, 0.8), (0.58, 0.20, 0.7)):
        px_, py_ = x + w * bx, y + h * by
        c.line([(px_ - 7 * bs, py_), (px_, py_ - 4 * bs), (px_ + 7 * bs, py_)],
               pencil, 1.1)

    # the city: blocks of different heights, each with its own window rhythm
    blocks = [(0.02, 0.36, 0.09), (0.11, 0.50, 0.08), (0.19, 0.42, 0.07),
              (0.26, 0.58, 0.10), (0.36, 0.46, 0.08), (0.44, 0.62, 0.09),
              (0.53, 0.40, 0.07), (0.60, 0.54, 0.10), (0.70, 0.44, 0.08),
              (0.78, 0.60, 0.09), (0.87, 0.38, 0.11)]
    for i, (u, top, ww) in enumerate(blocks):
        bx0, bx1 = x + w * u, x + w * (u + ww - 0.02)
        by0 = y + h * (0.775 - top)
        c.rect(bx0, by0, bx1 - bx0, horizon - by0, outline=ink, radius=0)
        # windows: small ticks, not a grid - two or three per floor
        floors = max(2, int((horizon - by0) / (h * 0.075)))
        for f in range(1, floors):
            wy = by0 + (horizon - by0) * f / floors
            c.hline(bx0, wy, bx1 - bx0, pencil)
            for k in range(2 + (i + f) % 2):
                wx = bx0 + (bx1 - bx0) * (0.24 + 0.28 * k)
                c.rect(wx, wy + 3, (bx1 - bx0) * 0.13, (horizon - by0) / floors - 8,
                       outline=pencil)
        if i in (3, 8):
            c.line([(bx0 + 6, by0), (bx0 + 6, by0 - h * 0.07)], ink, 1.2)
            c.line([(bx0 + 1, by0 - h * 0.05), (bx0 + 11, by0 - h * 0.05)], ink, 1)

    # the line the city sits on
    c.line([(x + w * 0.01, horizon), (x + w * 0.99, horizon)], ink, 1.2)

    # the roof the camera stands on: a shadow band, then the parapet's top edge
    py0 = horizon + h * 0.016
    c.line([(x + w * 0.01, py0), (x + w * 0.99, py0)], ink, 1.6)
    clipped(c, x + w * 0.01, py0 + 2, w * 0.98, h * 0.185,
            lambda s: hatch(s, 0, 0, w * 0.98, h * 0.185, 96, "#B4AB98", 82, 0.85,
                            0.30), fill=None)
    # the figure on the parapet, and its shadow beneath
    runner(c, x + w * 0.60, py0, h * 0.34, ink)
    contact_shadow(c, x + w * 0.60, py0 + 2, w * 0.035, "#C9C0AD")


def study(c, x, y, w, h):
    """The small value study an illustrator pins beside the drawing."""
    clipped(c, x, y, w, h,
            lambda s: skyline(s, 6, 4, w - 18, h - 12, 5),
            fill=c.pal.paper)
    c.rect(x, y, w, h, outline=ART_PENCIL)


def page_guides(c, x, y, w, h):
    c.rect(x, y, w, h, outline=ART_FAINT)
    c.hline(x, y + h / 2, w, ART_FAINT)
    c.vline(x + w / 2, y, h, ART_FAINT)


# === 01  Illustration ======================================================

def illustration_screen(pal=DARK):
    c = canvas(pal)
    p = pal
    dock = 56

    avail_h = H - TB - ST - 68
    pw = min(W - dock - 150, avail_h * 4 / 3)
    ph = pw * 3 / 4
    px = dock + 40 + (W - dock - 40 - 60 - pw) / 2
    py = TB + 34
    page(c, px, py, pw, ph, pal)
    rooftop(c, px + pw * 0.045, py + ph * 0.045, pw * 0.91, ph * 0.91)

    # --- top bar ------------------------------------------------------------
    bar(c, 0, 0, W, TB, p.chrome)
    icon_btn(c, 6, 5, "gallery", btn=30, size=17)
    sep(c, 42, 9, TB - 18)
    icon_row(c, 50, 5, ["wrench", "wand", "lasso", "transform"], 32, btn=30, size=17)
    sep(c, 182, 9, TB - 18)

    c.text(W / 2, TB / 2, "Rooftop chase", 12, "medium", p.ink1, "mm")
    tw = c.width_of("Rooftop chase", 12, "medium")
    c.disc(W / 2 - tw / 2 - 14, TB / 2, 2.2, p.ink4)
    c.text(W / 2 + tw / 2 + 10, TB / 2, "Illustration  ·  page 1", 10, "regular",
           p.ink3, "lm")

    icon_btn(c, W - 36, 5, "fullscreen", btn=30, size=17)
    c.disc(W - 68, TB / 2, 11, "#B9AF9A")
    c.circle(W - 68, TB / 2, 11, outline=p.hair2)
    icon_btn(c, W - 104, 5, "layers", btn=30, size=17)
    sep(c, W - 116, 9, TB - 18)
    icon_btn(c, W - 216, 5, "brush", btn=30, size=17, active=True)
    icon_btn(c, W - 184, 5, "smudge", btn=30, size=17)
    icon_btn(c, W - 152, 5, "eraser", btn=30, size=17)

    # --- the size / opacity dock -------------------------------------------
    c.rect(0, TB, dock, H - TB - ST, fill=p.chrome)
    c.vline(dock - 0.5, TB, H - TB - ST, p.hair)
    c.text(dock / 2, TB + 24, "BRUSH", 8, "medium", p.ink4, "mm", tracking=0.9)
    c.circle(dock / 2, TB + 56, 16, outline=p.hair)
    c.disc(dock / 2, TB + 56, 7, "#1D1B18")
    c.hline(10, TB + 84, dock - 20, p.hair)

    for tx, val in ((20, 0.45), (40, 1.0)):
        ty, th = TB + 100, 316
        c.vline(tx, ty, th, p.hair, 2)
        c.rect(tx - 1, ty + th * (1 - val), 4, th * val, fill=p.ink3)
        fy = ty + th * (1 - val)
        c.rect(tx - 6, fy - 5, 13, 9, fill=p.panel2, outline=p.ink3)
        c.rect(tx - 2, fy - 1, 5, 2, fill=p.ink1)

    c.hline(10, TB + 440, dock - 20, p.hair)
    c.text(dock / 2, TB + 452, "SIZE", 8, "medium", p.ink4, "mm", tracking=0.9)
    c.text(dock / 2, TB + 468, "34 px", 10, "medium", p.ink2, "mm")
    c.hline(10, TB + 490, dock - 20, p.hair)
    c.text(dock / 2, TB + 502, "OPACITY", 8, "medium", p.ink4, "mm", tracking=0.9)
    c.text(dock / 2, TB + 518, "100%", 10, "medium", p.ink2, "mm")

    status_bar(c, "Page 1 of 1   ·   Illustration",
               ["74%", "0°", "3200 × 2400", "300 dpi", "sRGB"])
    return c


def screen_01():
    save(illustration_screen(DARK), "01-illustration-1920x1200.png")


# === 02  Storyboard ========================================================

def screen_02():
    p = DARK
    c = canvas(p)

    bar(c, 0, 0, W, 36, p.chrome)
    x = 14
    for m in ["File", "Edit", "View", "Frame", "Help"]:
        c.text(x, 18, m, 10, "medium", p.ink2, "lm")
        x += c.width_of(m, 10, "medium") + 20
    sep(c, x, 9, 18)
    icon_row(c, x + 8, 3, ["undo", "redo"], 26, btn=26, size=14)
    c.text(W / 2, 18, "Rooftop chase   ·   Storyboard   ·   board 3 of 24", 10,
           "medium", p.ink2, "mm")
    sg = 118
    c.rect(W - sg - 14, 8, sg, 20, outline=p.hair, radius=2)
    c.rect(W - sg - 14 + sg / 2, 9, sg / 2 - 1, 18, fill=p.panel2)
    c.text(W - sg - 14 + sg / 4, 18, "Simple", 9, "medium", p.ink4, "mm")
    c.text(W - sg - 14 + sg * 0.75, 18, "Studio", 9, "medium", p.ink1, "mm")

    # --- left column --------------------------------------------------------
    lx, lw = 8, 190
    top = palette(c, lx, 44, lw, 106, "Tool")
    tools = ["pen", "brush", "smudge", "eraser", "grid", "dial", "transform",
             "hand", "search", "plus", "page", "more"]
    for i, t in enumerate(tools):
        bx = lx + 14 + (i % 6) * 27
        by = top + 10 + (i // 6) * 32
        sel = i == 1
        c.rect(bx, by, 24, 24, outline=p.hair2 if sel else p.hair, radius=2,
               fill=p.panel2 if sel else None)
        glyph(c, t, bx + 5, by + 5, 14, p.ink1 if sel else p.ink2, 1.3)

    top = palette(c, lx, 158, lw, 96, "Sub tool")
    for i, (nm, d) in enumerate([("G pen", "0.9"), ("Mapping pen", "0.4"),
                                 ("Dense water", "12")]):
        row(c, lx + 1, top + 2 + i * 24, lw - 2, 24, nm, selected=(i == 0), right=d)

    top = palette(c, lx, 262, lw, 158, "Layers")
    for i, (nm, eye) in enumerate([("Panel 4", True), ("Panel 3", True),
                                   ("Underdrawing", True), ("Reference", False),
                                   ("Grid", False)]):
        yy = top + 2 + i * 24
        if i == 0:
            c.rect(lx + 1, yy, lw - 2, 24, fill=p.accent)
        glyph(c, "eye", lx + 8, yy + 6, 11,
              p.paper if i == 0 else (p.ink2 if eye else p.ink4), 1.2)
        c.text(lx + 26, yy + 12, nm, 10, "regular",
               p.paper if i == 0 else p.ink1, "lm")
        hline(c, lx + 1, yy + 24, lw - 2)

    top = palette(c, lx, 428, lw, 128, "Colour")
    for i in range(8):
        swatch(c, lx + 14 + (i % 8) * 21, top + 10, 18, 16,
               ["#1F1D1A", "#3F3A33", "#6E675B", "#A79C88", "#C9C0AE",
                "#8C6A4A", "#5E6B63", "#7A4F42"][i])
    hslider(c, lx + 14, top + 42, lw - 40, 1.0, "Opacity", "100%")

    top = palette(c, lx, 564, lw, 116, "Page")
    c.text(lx + 12, top + 10, "A4  ·  1600 × 900", 10, "regular", p.ink2)
    c.text(lx + 12, top + 26, "4 panels  ·  16:9", 10, "regular", p.ink4)
    c.rect(lx + 12, top + 44, lw - 24, 42, fill=p.field, outline=p.hair)
    skyline(c, lx + 15, top + 46, lw - 34, 38, 2)

    top = palette(c, lx, 688, lw, H - 116 - 688, "Reference")
    c.rect(lx + 12, top + 8, lw - 24, H - 116 - 688 - 30, fill=p.field,
           outline=p.hair)
    skyline(c, lx + 15, top + 10, lw - 34, H - 116 - 688 - 46, 7)

    # --- right column -------------------------------------------------------
    rx, rw = W - 8 - 196, 196
    top = palette(c, rx, 44, rw, 132, "Scene")
    for i, (k, v) in enumerate([("Scene", "12"), ("Shot", "3"),
                                ("Duration", "2.0 s"), ("Camera", "pan left")]):
        yy = top + 10 + i * 26
        c.text(rx + 12, yy, k, 10, "regular", p.ink3, "lm")
        c.text(rx + rw - 12, yy, v, 10, "medium", p.ink1, "rm")
        if i < 3:
            hline(c, rx + 1, yy + 13, rw - 2)

    top = palette(c, rx, 186, rw, 104, "Board")
    for i, (k, v) in enumerate([("Panels", "4 · 16:9"),
                                ("Gutter", "22 px"), ("Captions", "on")]):
        yy = top + 10 + i * 26
        c.text(rx + 12, yy, k, 10, "regular", p.ink3, "lm")
        c.text(rx + rw - 12, yy, v, 10, "medium", p.ink1, "rm")
        if i < 2:
            hline(c, rx + 1, yy + 13, rw - 2)

    ny = 300
    top = palette(c, rx, ny, rw, H - 116 - ny, "Notes")
    c.text(rx + 12, top + 14, "Wind pulls the washing; she", 10, "regular", p.ink2)
    c.text(rx + 12, top + 32, "jumps before she looks.", 10, "regular", p.ink2)
    for i in range(3, 22):
        hline(c, rx + 1, top + 4 + i * 20, rw - 2)

    # --- the board page -----------------------------------------------------
    bx0, bx1 = lx + lw + 14, rx - 14
    by0, by1 = 44, H - 116
    page(c, bx0, by0, bx1 - bx0, by1 - by0, p)
    c.text(bx0 + 16, by0 + 14, "SB-03    ROOFTOP CHASE    SCENE 12", 8, "medium",
           "#A39B8B", tracking=1.1)
    c.text(bx1 - 16, by0 + 14, "2.0 s  ·  16:9", 8, "medium", "#A39B8B", "ra",
           tracking=1.1)
    c.hline(bx0 + 16, by0 + 28, bx1 - bx0 - 32, ART_FAINT)

    margin, gutter, cap = 30, 22, 30
    avail_w = (bx1 - bx0) - margin * 2
    pw_p = (avail_w - gutter) / 2
    ph_p = pw_p * 9 / 16
    notes = [("W · static", 1, "Wide — the rooftop at dusk, wind pulling at the washing."),
             ("M · pan →", 2, "She breaks into a run; the camera tracks left."),
             ("CU · hold", 3, "Close on the jump — the gap is wider than it looked."),
             ("M · tilt ↑", 4, "Landing, shoulder first; the city keeps going.")]
    for i, (note, shot, cap_txt) in enumerate(notes):
        col, rr = i % 2, i // 2
        x0 = bx0 + margin + col * (pw_p + gutter)
        y0 = by0 + 46 + rr * (ph_p + gutter + cap)
        c.rect(x0, y0, pw_p, ph_p, fill=p.paper, outline="#D6CEBD")
        clipped(c, x0 + 4, y0 + 4, pw_p - 8, ph_p - 8,
                lambda s, k=i: skyline(s, 6, ph_p * 0.10, pw_p - 26, ph_p * 0.58, k),
                fill=p.paper)
        c.line([(x0 + 10, y0 + ph_p * 0.80), (x0 + pw_p - 10, y0 + ph_p * 0.80)],
               ART_PENCIL, 1)
        if i < 3:
            runner(c, x0 + pw_p * (0.28 + 0.14 * i), y0 + ph_p * 0.81,
                   ph_p * 0.26, ART_INK)
        c.text(x0 + pw_p - 8, y0 + ph_p - 12, note, 8, "medium", "#9E9585", "ra",
               tracking=0.7)
        c.text(x0 + 8, y0 + ph_p - 12, str(shot), 8, "medium", "#9E9585")
        c.text(x0 + 2, y0 + ph_p + 10, "%d.  " % (i + 1), 9, "medium", "#7C7565")
        c.text(x0 + 22, y0 + ph_p + 10, cap_txt, 9, "regular", "#5E594C")

    # --- page strip ---------------------------------------------------------
    sy = H - 106
    top = palette(c, bx0, sy, bx1 - bx0, 94, "Pages")
    for i in range(7):
        tw_, th_ = 100, 52
        tx = bx0 + 16 + i * (tw_ + 14)
        cur = i == 2
        c.rect(tx, top + 8, tw_, th_, fill=p.paper,
               outline=p.accent2 if cur else p.hair)
        for k in range(4):
            kx = tx + 6 + (k % 2) * (tw_ / 2 - 3)
            ky = top + 12 + (k // 2) * (th_ / 2 - 2)
            c.rect(kx, ky, tw_ / 2 - 10, th_ / 2 - 10, outline="#C9C1B0")
        c.text(tx + tw_ / 2, top + th_ + 16, "SB-0%d" % (i + 1), 9,
               "medium" if cur else "regular",
               p.ink1 if cur else p.ink4, "ma", tracking=0.6)
    save(c, "02-storyboard-1920x1200.png")


# === 03  Animate ===========================================================

def screen_03():
    p = DARK
    c = canvas(p)
    FRAMES = 24
    DRAWINGS = 6                      # on fours: 24 frames, 6 drawings
    per = FRAMES // DRAWINGS

    bar(c, 0, 0, W, 36, p.chrome)
    x = 14
    for m in ["File", "Edit", "View", "Playback", "Help"]:
        c.text(x, 18, m, 10, "medium", p.ink2, "lm")
        x += c.width_of(m, 10, "medium") + 20
    sep(c, x, 9, 18)
    icon_row(c, x + 8, 3, ["undo", "redo"], 26, btn=26, size=14)
    c.text(W / 2, 18, "Shot 12 — bounce   ·   frame 7 of 24   ·   drawing A2", 10,
           "medium", p.ink2, "mm")
    sg = 118
    c.rect(W - sg - 14, 8, sg, 20, outline=p.hair, radius=2)
    c.rect(W - sg - 14 + sg / 2, 9, sg / 2 - 1, 18, fill=p.panel2)
    c.text(W - sg - 14 + sg / 4, 18, "Simple", 9, "medium", p.ink4, "mm")
    c.text(W - sg - 14 + sg * 0.75, 18, "Studio", 9, "medium", p.ink1, "mm")

    # --- rail ---------------------------------------------------------------
    rail_w = 52
    c.rect(0, 36, rail_w, H - 36, fill=p.chrome)
    c.vline(rail_w - 0.5, 36, H - 36, p.hair)
    for i, t in enumerate(["pen", "brush", "smudge", "eraser", "lasso", "grid",
                           "transform", "camera", "hand", "search"]):
        y = 50 + i * 34
        icon_btn(c, 7, y, t, btn=30, size=16, active=(i == 3))
        if i in (3, 7):
            hline(c, 14, y + 32, rail_w - 28)

    # --- right column -------------------------------------------------------
    rx, rw = W - 8 - 176, 176
    top = palette(c, rx, 44, rw, 124, "Frame")
    for i, (k, v) in enumerate([("Frame", "7 / 24"), ("Drawing", "A2"),
                                ("Hold", "4 frames"), ("Time", "0.29 s")]):
        yy = top + 10 + i * 25
        c.text(rx + 12, yy, k, 10, "regular", p.ink3, "lm")
        c.text(rx + rw - 12, yy, v, 10, "medium", p.ink1, "rm")
        if i < 3:
            hline(c, rx + 1, yy + 13, rw - 2)

    top = palette(c, rx, 180, rw, 186, "Onion skin")
    for i, (k, v, on) in enumerate([("Before", "2", True), ("After", "1", True),
                                    ("In colour", "", False)]):
        yy = top + 14 + i * 30
        c.text(rx + 12, yy + 6, k, 10, "regular", p.ink2, "lm")
        if v:
            c.text(rx + rw - 48, yy + 6, v, 10, "medium", p.ink1, "rm")
        switch(c, rx + rw - 36, yy, on)
    hline(c, rx + 1, top + 106, rw - 2)
    for i, (k, v) in enumerate([("Opacity", "35%"), ("Tint", "auto")]):
        yy = top + 118 + i * 22
        c.text(rx + 12, yy + 6, k, 10, "regular", p.ink3, "lm")
        c.text(rx + rw - 12, yy + 6, v, 10, "medium", p.ink2, "rm")

    top = palette(c, rx, 378, rw, 110, "Playback")
    icon_row(c, rx + 12, top + 8, ["prev", "play", "next", "loop"], 30, btn=26,
             size=14)
    c.text(rx + 12, top + 52, "24 fps", 10, "medium", p.ink2)
    c.text(rx + rw - 12, top + 52, "on fours", 10, "regular", p.ink4, "ra")
    hslider(c, rx + 12, top + 68, rw - 40, 0.29, None, "frame 7")

    top = palette(c, rx, 500, rw, 152, "Drawing")
    c.rect(rx + 12, top + 10, rw - 24, 78, fill=p.paper, outline=p.hair)
    ball(c, rx + rw / 2, top + 58, 16, 1.0, ART_INK)
    c.text(rx + 12, top + 100, "A2  ·  held 4 frames", 10, "medium", p.ink2)
    c.text(rx + 12, top + 118, "drawn at 1000 × 750", 9, "regular", p.ink4)

    top = palette(c, rx, 664, rw, H - 12 - 664, "Shot notes")
    for i, line in enumerate(["Arc from the roof edge,", "apex on A3, landing",
                              "on A5 — keep the", "camera still."]):
        c.text(rx + 12, top + 16 + i * 18, line, 10, "regular", p.ink3)

    # --- the page -----------------------------------------------------------
    ax0, ax1 = rail_w + 8, rx - 14
    ay0, ay1 = 44, H - 8 - 252
    pw = min(ax1 - ax0 - 80, (ay1 - ay0 - 24) * 4 / 3)
    ph = pw * 3 / 4
    px = ax0 + (ax1 - ax0 - pw) / 2
    py = ay0 + (ay1 - ay0 - ph) / 2
    page(c, px, py, pw, ph, p)

    # three drawings of one bounce, and the arc the rest will follow
    keys = [(0.22, 0.74), (0.42, 0.40), (0.62, 0.40)]
    pts = [(px + pw * u, py + ph * v) for u, v in keys]
    arc = [(px + pw * u, py + ph * v) for u, v in
           [(0.10, 0.86), (0.22, 0.60), (0.34, 0.36), (0.50, 0.22), (0.66, 0.36),
            (0.80, 0.62), (0.90, 0.86)]]
    c.line(catmull(arc, 20), "#D5CDBB", 1)
    ground = py + ph * 0.86
    c.line([(px + 30, ground), (px + pw - 30, ground)], ART_PENCIL, 1.2)

    ball(c, pts[0][0], pts[0][1], ph * 0.070, 1.0, "#DED6C5")
    ball(c, pts[2][0], pts[2][1], ph * 0.070, 1.0, "#EDE6D6")
    ball(c, pts[1][0], pts[1][1], ph * 0.072, 1.0, ART_INK)
    contact_shadow(c, pts[1][0], ground, ph * 0.055, "#DCD4C2")
    for i, (sx_, sy_) in enumerate(pts):
        c.line([(sx_, sy_ + ph * 0.075), (sx_, ground)], "#DFD7C5", 0.8)
        c.text(sx_, ground + 14, "A%d" % (i + 1), 8, "medium", "#9E9585", "ma",
               tracking=0.6)
    c.text(px + 26, py + 22, "SHOT 12  ·  BOUNCE  ·  24 FRAMES  ·  ON FOURS", 8,
           "medium", "#A39B8B", tracking=1.1)

    # --- timeline -----------------------------------------------------------
    tx0, tx1 = rail_w + 8, rx - 14
    ty0, ty1 = H - 8 - 244, H - 8
    top = palette(c, tx0, ty0, tx1 - tx0, ty1 - ty0, "Timeline")
    names_w = 158
    body_h = ty1 - ty0 - 22
    c.rect(tx0 + 1, top, names_w, body_h - 1, fill=p.panel2)
    c.vline(tx0 + names_w, top, body_h - 1, p.hair)
    cell = (tx1 - tx0 - names_w - 8) / FRAMES
    ruler_h = 22

    for f in range(FRAMES):
        cx = tx0 + names_w + 4 + f * cell
        c.vline(cx, top + ruler_h - 7, 6, p.hair)
        if (f + 1) % 2 == 0:
            c.text(cx + cell, top + 8, str(f + 1), 8, "regular", p.ink4, "mm")
    c.hline(tx0 + names_w, top + ruler_h - 0.5, tx1 - tx0 - names_w - 1, p.hair)

    rows = [("Character", "A", 0), ("Effects", "B", 1), ("Camera", "C", 2)]
    for li, (nm, code, kind) in enumerate(rows):
        ry = top + ruler_h + li * 42
        c.rect(tx0 + 2, ry, names_w - 2, 42,
               fill=p.panel if li % 2 == 0 else p.panel2)
        glyph(c, "eye", tx0 + 9, ry + 8, 11, p.ink3, 1.1)
        glyph(c, "lock", tx0 + 9, ry + 23, 10, p.ink4, 1.0)
        c.text(tx0 + 28, ry + 12, nm, 10, "medium", p.ink1, "lm")
        c.text(tx0 + 28, ry + 28, "%s  ·  %d layer" % (code, 1), 8, "regular",
               p.ink4, "lm")
        c.hline(tx0 + 1, ry + 42, tx1 - tx0 - 2, p.hair)

        if kind == 0:
            for d in range(DRAWINGS):
                cx = tx0 + names_w + 4 + d * per * cell
                cw = per * cell
                cur = d == 1
                c.rect(cx + 2, ry + 6, cw - 4, 15,
                       fill=p.accent if cur else p.field,
                       outline=p.accent2 if cur else p.hair)
                c.text(cx + cw / 2, ry + 13.5, "A%d" % (d + 1), 8, "medium",
                       p.paper if cur else p.ink2, "mm")
                c.rect(cx + 2, ry + 6, 2, 15, fill=p.paper if cur else p.ink3)
        elif kind == 1:
            for d in (2, 4):
                cx = tx0 + names_w + 4 + d * per * cell
                c.rect(cx + 2, ry + 6, per * cell * 2 - 4, 15, fill=p.field,
                       outline=p.hair)
                c.text(cx + per * cell, ry + 13.5, "FX", 8, "medium", p.ink3, "mm")
        else:
            cw = tx1 - tx0 - names_w - 8
            c.rect(tx0 + names_w + 4, ry + 18, cw * 0.62, 1.6, fill=p.ink2)
            c.text(tx0 + names_w + 12, ry + 27, "static", 8, "regular", p.ink4)
            c.rect(tx0 + names_w + 4 + cw * 0.62, ry + 18, cw * 0.30, 1.6,
                   fill=p.ink4)
            c.text(tx0 + names_w + 8 + cw * 0.62, ry + 27, "pan →", 8, "regular",
                   p.ink4)

    # playhead on frame 7, through every row
    phx = tx0 + names_w + 4 + 6 * cell
    c.rect(phx, top + ruler_h - 8, 1.6, 42 * 3 + 8, fill=p.accent2)
    c.rect(phx - 4, top + ruler_h - 8, 9, 6, fill=p.accent2)

    # transport
    by = ty1 - 34
    c.hline(tx0 + 1, by, tx1 - tx0 - 2, p.hair)
    icon_row(c, tx0 + 12, by + 3, ["prev", "pause", "next"], 28, btn=26, size=13)
    sep(c, tx0 + 104, by + 8, 18)
    c.text(tx0 + 116, by + 17, "24 fps", 10, "medium", p.ink2, "lm")
    c.text(tx0 + 176, by + 17, "on fours  ·  loop", 10, "regular", p.ink3, "lm")
    c.text(tx1 - 14, by + 17, "24 frames  ·  1.0 s", 10, "regular", p.ink3, "rm")
    save(c, "03-animate-1920x1200.png")


# === 04  Brush Studio ======================================================

def screen_04():
    p = DARK
    c = canvas(p)

    bar(c, 0, 0, W, 36, p.chrome)
    c.text(14, 18, "Brush Studio", 11, "medium", p.ink1, "lm")
    c.text(102, 18, "Ink pen", 10, "regular", p.ink3, "lm")
    button(c, W - 14 - 62, 7, 62, "Save", "solid", h=22)
    c.text(W - 90, 18, "Cancel", 10, "regular", p.ink3, "rm")

    # --- the brush set ------------------------------------------------------
    lw = 244
    c.rect(0, 36, lw, H - 36, fill=p.panel)
    c.vline(lw - 0.5, 36, H - 36, p.hair)
    top = palette(c, 0, 36, lw, 40, "Brush set", tools=("menu",))
    brushes = [("Ink pen", 0.55, "0.9"), ("Pencil 2B", 0.30, "0.6"),
               ("Mapping pen", 0.18, "0.4"), ("Brush pen", 0.80, "1.2"),
               ("Dry ink", 0.45, "0.8"), ("Soft eraser", 0.40, "—"),
               ("Hard eraser", 0.55, "—"), ("Smudge", 0.35, "—")]
    for i, (nm, weight, size) in enumerate(brushes):
        yy = 76 + i * 52
        sel = i == 0
        if sel:
            c.rect(1, yy, lw - 2, 52, fill=p.accent)
        c.text(14, yy + 14, nm, 11, "medium" if sel else "regular",
               p.paper if sel else p.ink1, "lm")
        c.text(lw - 14, yy + 14, size, 9, "regular",
               p.paper if sel else p.ink4, "rm")
        pts = [(30 + j * 7, yy + 36 + 5 * math.sin(j / 2.4)) for j in range(23)]
        stroke(c, pts, 1 + weight * 6, p.paper if sel else p.ink3, taper=0.45)
        if i < 7:
            hline(c, 1, yy + 52, lw - 2)
    c.text(14, 76 + 8 * 52 + 16, "+   New brush", 10, "medium", p.ink3, "lm")

    # --- the stroke, at size ------------------------------------------------
    mx0, mx1 = lw + 1, W - 404
    c.rect(mx0, 36, mx1 - mx0, H - 36, fill=p.desk)
    c.text(mx0 + 20, 56, "PREVIEW", 9, "medium", p.ink4, tracking=0.9)
    pvx, pvy, pvw, pvh = mx0 + 20, 72, mx1 - mx0 - 40, 322
    page(c, pvx, pvy, pvw, pvh, p)
    specs = [(1.4, "1 px"), (3.0, "4 px"), (5.0, "9 px"), (8.0, "18 px"),
             (12.0, "28 px"), (17.0, "44 px")]
    for i, (wd, note) in enumerate(specs):
        yy = pvy + 40 + i * 46
        pts = [(pvx + 44 + j * 13, yy + 10 * math.sin(j / 2.6 + i)) for j in range(20)]
        stroke(c, pts, wd, ART_INK, taper=0.5)
        c.text(pvx + pvw - 18, yy - 10, note, 9, "regular", "#8A8375", "ra")
    c.text(pvx + 20, pvy + pvh + 12,
           "Drawn by the same ribbon renderer the canvas uses — no preview texture.",
           10, "regular", p.ink4)

    gy = pvy + pvh + 38
    c.text(mx0 + 20, gy, "GRAIN", 9, "medium", p.ink4, tracking=0.9)
    for i in range(5):
        gx = mx0 + 20 + i * 80
        c.rect(gx, gy + 14, 70, 46, fill=p.panel,
               outline=p.accent2 if i == 1 else p.hair)
        for j in range(30):
            import random
            random.seed(i * 31 + j)
            c.disc(gx + 5 + random.random() * 60, gy + 18 + random.random() * 38,
                   0.8, p.ink4 if i else p.ink3)
        c.text(gx + 35, gy + 66, ["None", "Soft", "Canvas", "Noise", "Paper"][i],
               9, "medium" if i == 1 else "regular",
               p.ink2 if i == 1 else p.ink4, "ma")

    oy = gy + 96
    c.text(mx0 + 20, oy, "ON PAPER, 100%", 9, "medium", p.ink4, tracking=0.9)
    for i, (lbl, drawer) in enumerate([("over hatching", "hatch"),
                                       ("over a sketch", "sky"),
                                       ("on a dark ground", "dark")]):
        bx = mx0 + 20 + i * 250
        by = oy + 14
        bw, bh = 232, 118
        c.rect(bx, by, bw, bh, fill=p.paper if i != 2 else "#2A2620",
               outline=p.hair)
        if drawer == "hatch":
            clipped(c, bx + 1, by + 1, bw - 2, bh - 2,
                    lambda s: hatch(s, 14, 12, bw - 34, bh - 26, 18, "#B4AB98", 58,
                                    0.8, 0.9), fill=p.paper)
        elif drawer == "sky":
            clipped(c, bx + 1, by + 1, bw - 2, bh - 2,
                    lambda s: skyline(s, 8, 10, bw - 24, bh - 26, 4), fill=p.paper)
        pts = [(bx + 30 + j * 8, by + bh / 2 + 8 * math.sin(j / 3.0)) for j in range(24)]
        stroke(c, pts, 2.4, ART_INK if i != 2 else "#F2ECDF", taper=0.6)
        c.text(bx, by + bh + 12, lbl, 9, "regular", p.ink4)

    # --- the settings stack -------------------------------------------------
    rx, rw = W - 392, 384
    top = palette(c, rx, 44, rw, 176, "Stroke path")
    hslider(c, rx + 16, top + 12, rw - 48, 0.45, "Size", "34 px")
    hslider(c, rx + 16, top + 58, rw - 48, 1.0, "Opacity", "100%")
    hslider(c, rx + 16, top + 104, rw - 48, 0.92, "Flow", "92%")

    top = palette(c, rx, 228, rw, 218, "Dynamics")
    c.rect(rx + 16, top + 12, rw - 32, 108, fill=p.field, outline=p.hair)
    for i in range(1, 4):
        c.vline(rx + 16 + (rw - 32) * i / 4, top + 12, 108, p.hair)
        c.hline(rx + 16, top + 12 + 108 * i / 4, rw - 32, p.hair)
    cu = [(rx + 26, top + 112), (rx + 16 + (rw - 32) * 0.36, top + 84),
          (rx + 16 + (rw - 32) * 0.70, top + 46), (rx + rw - 26, top + 22)]
    c.line(catmull(cu, 18), p.accent2, 1.6)
    for kx, ky in cu:
        c.rect(kx - 3, ky - 3, 6, 6, fill=p.panel2, outline=p.ink2)
    c.text(rx + 22, top + 108, "light", 8, "regular", p.ink4)
    c.text(rx + rw - 22, top + 108, "heavy", 8, "regular", p.ink4, "ra")
    for i, (k, v) in enumerate([("Velocity", "off"), ("Taper", "both ends")]):
        yy = top + 152 + i * 26
        c.text(rx + 16, yy, k, 10, "regular", p.ink3, "lm")
        c.text(rx + rw - 16, yy, v, 10, "medium", p.ink2, "rm")

    top = palette(c, rx, 454, rw, 176, "Rendering")
    for i, (k, v, on) in enumerate([("Wet mix", "0", None),
                                    ("Blend mode", "Normal", None),
                                    ("Glaze", "", True),
                                    ("Flip horizontal", "", False)]):
        yy = top + 12 + i * 30
        c.text(rx + 16, yy + 6, k, 10, "regular", p.ink2, "lm")
        if v:
            c.text(rx + rw - 50, yy + 6, v, 10, "medium", p.ink1, "rm")
        if on is not None:
            switch(c, rx + rw - 44, yy, on)
        hline(c, rx + 1, yy + 22, rw - 2)

    top = palette(c, rx, 638, rw, 108, "Stabilisation")
    hslider(c, rx + 16, top + 12, rw - 48, 0.66, "Amount", "66%")
    hslider(c, rx + 16, top + 50, rw - 48, 0.25, "Motion filter", "25%")

    top = palette(c, rx, 754, rw, H - 30 - 754, "Presets")
    for i, (nm, d) in enumerate([("Inking", "34 px"), ("Sketch", "12 px"),
                                 ("Wash", "60 px")]):
        yy = top + 2 + i * 26
        c.text(rx + 16, yy + 13, nm, 10, "regular", p.ink2, "lm")
        c.text(rx + rw - 16, yy + 13, d, 9, "regular", p.ink4, "rm")
        hline(c, rx + 1, yy + 26, rw - 2)

    sy2 = oy + 190
    c.text(mx0 + 20, sy2, "TIP", 9, "medium", p.ink4, tracking=0.9)
    for i, (nm, kind) in enumerate([("Round", "round"), ("Flat", "flat"),
                                    ("Chisel", "chisel"), ("Spray", "spray"),
                                    ("Grain", "grain")]):
        bx = mx0 + 20 + i * 150
        by = sy2 + 14
        c.rect(bx, by, 138, 62, fill=p.paper, outline=p.hair)
        cx, cy2 = bx + 69, by + 31
        if kind == "round":
            c.disc(cx, cy2, 15, ART_INK)
        elif kind == "flat":
            c.rect(cx - 20, cy2 - 6, 40, 12, fill=ART_INK)
        elif kind == "chisel":
            c.d.polygon([((cx - 18) * S, (cy2 + 8) * S), ((cx - 4) * S, (cy2 - 10) * S),
                         ((cx + 18) * S, (cy2 + 2) * S), ((cx + 2) * S, (cy2 + 12) * S)],
                        fill=ART_INK)
        elif kind == "spray":
            for k in range(26):
                import random
                random.seed(k + i * 7)
                c.disc(cx - 14 + random.random() * 28,
                       cy2 - 12 + random.random() * 24, 1.0, "#3A362E")
        else:
            for k in range(5):
                c.line([(cx - 16, cy2 - 10 + k * 5), (cx + 16, cy2 - 12 + k * 5)],
                       "#3A362E", 1.4)
        c.text(bx + 69, by + 74, nm, 9, "regular", p.ink3, "ma")

    c.rect(0, H - 30, W, 30, fill=p.chrome)
    c.hline(0, H - 30.5, W, p.hair)
    c.text(14, H - 15, "Ink pen  ·  34 px at 300 dpi  ·  drawing A2", 10, "regular",
           p.ink4, "lm")
    c.text(W - 14, H - 15, "Duplicate      Reset", 10, "medium", p.ink4, "rm")
    save(c, "04-brush-studio-1920x1200.png")


# === 05  X-sheet, printed ==================================================

def screen_05():
    p = LIGHT
    c = canvas(p)
    FRAMES = 24
    starts = [(0, "A1", 2), (2, "A2", 4), (6, "A3", 3), (9, "A4", 4),
              (13, "A5", 2), (15, "A6", 4), (19, "A7", 5)]

    bar(c, 0, 0, W, 36, p.chrome)
    c.text(14, 18, "X-sheet", 11, "medium", p.ink1, "lm")
    c.text(78, 18, "Shot 12 — bounce", 10, "regular", p.ink3, "lm")
    tabs(c, W // 2 - 96, 6, 192, ["X-sheet", "Timeline"], 0, h=24, fill=p.panel2)
    c.text(W - 14, 18, "PRINT     24 fps     A4", 9, "medium", p.ink4, "rm",
           tracking=0.9)

    # --- left column --------------------------------------------------------
    lw = 196
    top = palette(c, 8, 44, lw, 172, "Shot")
    for i, (k, v) in enumerate([("Production", "Rooftop chase"), ("Shot", "12"),
                                ("Scene", "3 · pan left"),
                                ("Duration", "24 f · 1.0 s"),
                                ("Drawings", "A1 – A7")]):
        yy = top + 12 + i * 27
        c.text(20, yy, k, 10, "regular", p.ink3, "lm")
        c.text(8 + lw - 12, yy, v, 10, "medium", p.ink1, "rm")
        hline(c, 9, yy + 14, lw - 2)

    top = palette(c, 8, 228, lw, 122, "Timing")
    for i, (k, v) in enumerate([("Exposure", "on twos"), ("Hold to", "frame 21"),
                                ("Frame 7", "A3 · hold 3")]):
        yy = top + 12 + i * 27
        c.text(20, yy, k, 10, "regular", p.ink3, "lm")
        c.text(8 + lw - 12, yy, v, 10, "medium", p.ink1, "rm")

    top = palette(c, 8, 362, lw, 132, "Key")
    for i, (sym, d) in enumerate([("A3", "a drawing"), ("|", "held frames"),
                                  ("●", "current frame"), ("→", "camera move")]):
        yy = top + 12 + i * 27
        c.text(20, yy, sym, 10, "medium", p.ink2, "lm")
        c.text(48, yy, d, 10, "regular", p.ink4, "lm")

    top = palette(c, 8, 506, lw, 96, "Playback")
    icon_row(c, 20, top + 8, ["prev", "play", "next"], 30, btn=26, size=14)
    c.text(20, top + 52, "frame 7  ·  0.29 s", 10, "regular", p.ink3)

    top = palette(c, 8, 614, lw, 120, "Export")

    for i, (k, on) in enumerate([("PDF sheet", True), ("CSV timing", True),
                                 ("PNG sequence", False)]):
        yy = top + 8 + i * 26
        c.text(20, yy + 8, k, 10, "regular", p.ink2, "lm")
        switch(c, 8 + lw - 42, yy + 2, on, w=22, h=12)

    top = palette(c, 8, 746, lw, H - 32 - 746, "Notes")
    for i in range(6):
        hline(c, 9, top + 20 + i * 22, lw - 2)

    # --- the sheet ----------------------------------------------------------
    sx0, sx1 = 216, W - 226
    sy0, head_h, row_h = 44, 26, 30
    sy1 = sy0 + head_h + FRAMES * row_h
    c.rect(sx0, sy0, sx1 - sx0, sy1 - sy0, fill=p.panel2, outline=p.hair)

    pos = {}
    x = sx0
    for name, w_ in [("FRAME", 44), ("ACTION", 92), ("DIAL", 50), ("CAMERA", 124)]:
        pos[name] = x
        x += w_
    pos["NOTES"] = x
    c.rect(sx0 + 1, sy0 + 1, sx1 - sx0 - 2, head_h - 2, fill=p.panel)
    for name in ["FRAME", "ACTION", "DIAL", "CAMERA", "NOTES"]:
        c.text(pos[name] + 8, sy0 + head_h / 2, name, 8, "medium", p.ink3, "lm",
               tracking=0.9)
        if name != "NOTES":
            c.vline(pos[name], sy0, sy1 - sy0, p.hair)
    c.hline(sx0, sy0 + head_h, sx1 - sx0, p.hair2)

    for r in range(FRAMES):
        ry = sy0 + head_h + r * row_h
        cur = r == 6
        c.rect(sx0 + 1, ry, sx1 - sx0 - 2, row_h,
               fill=p.accent if cur else (p.panel2 if r % 2 == 0 else p.panel))
        c.hline(sx0, ry + row_h - 0.5, sx1 - sx0, p.hair)
        c.text(pos["FRAME"] + 22, ry + row_h / 2, str(r + 1), 9, "regular",
               p.paper if cur else p.ink4, "mm")
        if cur:
            c.rect(sx0 + 1, ry, 3, row_h, fill=p.accent2)

    # exposure: one vertical line per drawing, its code at the top of the line
    for r0, code, hold in starts:
        y0 = sy0 + head_h + r0 * row_h
        y1 = y0 + hold * row_h
        cur = r0 <= 6 < r0 + hold
        col = p.paper if cur else p.ink3
        c.rect(pos["ACTION"] + 14, y0 + 4, 1.2, y1 - y0 - 6, fill=col)
        c.text(pos["ACTION"] + 24, y0 + row_h / 2 - 1, code, 10, "medium",
               p.paper if cur else p.ink1, "lm")
        c.rect(pos["ACTION"] + 14, y0 + 4, 7, 1.2, fill=col)
        c.text(pos["DIAL"] + 16, y0 + row_h / 2 - 1, str(r0 // 2 + 1), 9, "regular",
               p.paper if cur else p.ink4, "lm")

    for r0, code, hold in starts:
        if r0 in (0, 6, 19):
            yy = sy0 + head_h + r0 * row_h + row_h / 2
            cur = r0 <= 6 < r0 + hold
            c.text(pos["CAMERA"] + 8, yy, {0: "static", 6: "hold",
                                           19: "pan →"}[r0], 10, "regular",
                   p.paper if cur else p.ink3, "lm")

    for r0, note in [(3, "wind pulls the washing — keep the cloth loose"),
                     (13, "she looks before she jumps: one frame only")]:
        yy = sy0 + head_h + r0 * row_h + row_h / 2
        c.text(pos["NOTES"] + 10, yy, note, 10, "regular", p.ink3, "lm")

    # --- the drawings, as they were drawn ----------------------------------
    dx0 = sx1 + 12
    top = palette(c, dx0, 44, W - 8 - dx0, H - 32 - 44, "Drawings")
    for i in range(7):
        ty = top + 14 + i * 84
        c.rect(dx0 + 12, ty, 96, 54, fill=p.paper, outline=p.hair)
        lift = [40, 20, 6, 22, 30, 34, 40][i]
        ball(c, dx0 + 12 + 48, ty + lift, 12, 1.0, ART_INK)
        c.hline(dx0 + 12, ty + 48, 96, ART_PENCIL)
        c.text(dx0 + 12, ty + 64, "A%d" % (i + 1), 9, "medium", p.ink2)
        c.text(dx0 + 108, ty + 64, "frame %d" % (starts[i][0] + 1), 9, "regular",
               p.ink4, "ra")

    top = palette(c, dx0, 700, W - 8 - dx0, 236, "Current drawing")
    c.rect(dx0 + 16, top + 14, 150, 84, fill=p.paper, outline=p.hair)
    ball(c, dx0 + 16 + 75, top + 14 + 40, 18, 1.0, ART_INK)
    c.hline(dx0 + 16, top + 14 + 76, 150, ART_PENCIL)
    c.text(dx0 + 16, top + 110, "A3  ·  frame 7", 10, "medium", p.ink1)
    c.text(dx0 + 16, top + 128, "held 3 frames", 9, "regular", p.ink4)
    c.text(dx0 + 16, top + 146, "1000 × 750", 9, "regular", p.ink4)

    c.rect(0, H - 32, W, 32, fill=p.chrome)
    c.hline(0, H - 32.5, W, p.hair)
    c.text(14, H - 16, "24 frames  ·  on twos  ·  1.0 s", 10, "regular", p.ink3,
           "lm")
    c.text(W - 14, H - 16, "Add row   ·   Delete row   ·   Export", 10, "medium",
           p.ink4, "rm")
    save(c, "05-xsheet-1920x1200.png")


# === 06  Project creation ==================================================

def screen_06():
    p = LIGHT
    c = canvas(p)

    wx0, wy0, wx1, wy1 = 104, 66, W - 104, H - 66
    c.rect(wx0, wy0, wx1 - wx0, wy1 - wy0, fill=p.panel, outline=p.hair2, radius=3)
    c.rect(wx0 + 1, wy0 + 1, wx1 - wx0 - 2, 34, fill=p.chrome)
    c.text(wx0 + 18, wy0 + 18, "New project", 12, "medium", p.ink1, "lm")
    glyph(c, "close", wx1 - 28, wy0 + 12, 13, p.ink3, 1.2)
    hline(c, wx0 + 1, wy0 + 35, wx1 - wx0 - 2, p.hair2)

    # --- the stage ----------------------------------------------------------
    lx0, ly0 = wx0 + 1, wy0 + 36
    lx1 = wx0 + 596
    c.rect(lx0, ly0, lx1 - lx0, wy1 - 56 - ly0, fill="#BEB7A7")
    c.vline(lx1, ly0, wy1 - 56 - ly0, p.hair2)
    pw = min(lx1 - lx0 - 150, wy1 - 56 - ly0 - 190) * 4 / 3
    ph = pw * 3 / 4
    ppx = lx0 + (lx1 - lx0 - pw) / 2
    ppy = ly0 + 74
    page(c, ppx, ppy, pw, ph, p, edge="#9E9585")
    c.rect(ppx, ppy, pw, ph, outline="#A79E8B")
    c.rect(ppx + 20, ppy + 20, pw - 40, ph - 40, outline="#CFC7B6")

    c.text(ppx + pw / 2, ppy + ph / 2, "3200 × 2400", 10, "regular", "#A69E8D",
           "mm")

    # dimension marks, anchored to the page the way a print shop draws them
    dy = ppy - 18
    c.line([(ppx, dy), (ppx + pw, dy)], "#9E9585", 1)
    c.vline(ppx, dy - 5, 5, "#9E9585")
    c.vline(ppx + pw, dy - 5, 5, "#9E9585")
    c.rect(ppx + pw / 2 - 30, dy - 9, 60, 12, fill="#BEB7A7")
    c.text(ppx + pw / 2, dy - 3, "271 mm", 9, "regular", "#3E3A33", "ma")

    c.text(ppx, ppy + ph + 24, "203 mm tall", 9, "regular", "#3E3A33")
    c.text(ppx + pw, ppy + ph + 24, "300 dpi  ·  37.9 MB  ·  sRGB", 10, "regular",
           "#3E3A33", "ra")

    # --- the form -----------------------------------------------------------
    fx = lx1 + 34
    fw = wx1 - 34 - fx
    y = wy0 + 60
    label(c, fx, y, "Type")
    rows = [("Illustration", "One page to draw on. Layers, brushes, vector and raster.",
             (26, 20)),
            ("Storyboard", "Boards of panels with notes, exported as a sequence.",
             (32, 18)),
            ("Animate", "Drawings on an exposure sheet, played at a frame rate.",
             (20, 26))]
    for i, (nm, d, (gw, gh)) in enumerate(rows):
        ry = y + 18 + i * 64
        if i == 0:
            c.rect(fx - 10, ry - 6, fw + 10, 60, fill=p.panel2, outline=p.hair)
            c.rect(fx - 10, ry - 6, 2, 60, fill=p.accent2)
        else:
            hline(c, fx, ry + 54, fw, p.hair)
        c.rect(fx + 4, ry + 14, gw, gh, outline="#8A8375" if i == 0 else p.ink4)
        c.text(fx + 52, ry + 20, nm, 11, "medium", p.ink1, "lm")
        c.text(fx + 52, ry + 38, d, 9, "regular", p.ink3, "lm")
    y += 18 + 3 * 64 + 22

    label(c, fx, y, "Preset")
    presets = [("Screen", "1920 × 1200", (34, 21)),
               ("Print", "3200 × 2400", (30, 22)),
               ("Square", "2400 × 2400", (24, 24)),
               ("Landscape", "3840 × 2160", (36, 20))]
    for i, (nm, dims, (gw, gh)) in enumerate(presets):
        bx = fx + i * 96
        sel = i == 1
        c.rect(bx, y + 16, 84, 76, fill=p.panel2 if sel else None,
               outline=p.accent2 if sel else p.hair)
        c.rect(bx + (84 - gw - 8) / 2 + 4, y + 28, gw, gh,
               outline="#8A8375" if sel else p.ink4)
        c.text(bx + 42, y + 76, nm, 9, "medium", p.ink1 if sel else p.ink3, "ma")
        c.text(bx + 42, y + 98, dims, 8, "regular", p.ink4, "ma")
    y += 116

    field(c, fx, y, 132, "Width", "3200", "px")
    field(c, fx + 148, y, 132, "Height", "2400", "px")
    field(c, fx + 296, y, 116, "Resolution", "300", "dpi")
    y += 54
    field(c, fx, y, 132, "Pages", "1")
    field(c, fx + 148, y, 132, "Bleed", "0", "mm")
    y += 54

    label(c, fx, y, "Name")
    field(c, fx, y + 15, fw, "", "Rooftop chase", ".koma")
    y += 64

    y += 10
    label(c, fx, y, "Source")
    for i, (k, v) in enumerate([("Background", "Paper white"),
                                ("Colour profile", "sRGB"),
                                ("Layer template", "Line art · Colour · Sketch"),
                                ("Save to", "Documents / Koma-San")]):
        yy = y + 22 + i * 28
        c.text(fx, yy, k, 10, "regular", p.ink2, "lm")
        c.text(fx + fw, yy, v, 10, "medium", p.ink3, "rm")
        hline(c, fx, yy + 14, fw, p.hair)

    hline(c, wx0 + 1, wy1 - 56, wx1 - wx0 - 2, p.hair2)
    c.text(wx0 + 20, wy1 - 28, "Nothing is written to disk until Create is pressed.",
           10, "regular", p.ink3, "lm")
    button(c, wx1 - 18 - 92, wy1 - 42, 92, "Cancel", "line")
    button(c, wx1 - 18 - 92 - 10 - 158, wy1 - 42, 158, "Create illustration",
           "solid")
    save(c, "06-project-creation-1920x1200.png")


# === 07  Layers and the contextual palettes ================================

def screen_07():
    p = DARK
    c = canvas(p)
    col_w = 264
    col_x = W - 8 - col_w

    bar(c, 0, 0, W, TB, p.chrome)
    icon_btn(c, 6, 5, "gallery", btn=30, size=17)
    sep(c, 42, 9, TB - 18)
    icon_row(c, 50, 5, ["wrench", "wand", "lasso", "transform"], 32, btn=30, size=17)
    c.text(W / 2 - 40, TB / 2, "Rooftop chase", 12, "medium", p.ink1, "mm")
    c.text(W / 2 + 34, TB / 2, "Illustration", 10, "regular", p.ink3, "lm")
    icon_btn(c, col_x - 42, 5, "fullscreen", btn=30, size=17)
    icon_btn(c, col_x - 78, 5, "layers", btn=30, size=17, active=True)
    sep(c, col_x - 92, 9, TB - 18)
    icon_btn(c, col_x - 128, 5, "brush", btn=30, size=17)
    icon_btn(c, col_x - 160, 5, "smudge", btn=30, size=17)
    icon_btn(c, col_x - 192, 5, "eraser", btn=30, size=17)

    # --- the page -----------------------------------------------------------
    avail_w = col_x - 46 - 34 - 70
    avail_h = H - TB - ST - 68
    pw = min(avail_w, avail_h * 4 / 3)
    ph = pw * 3 / 4
    px = 46 + 34 + (avail_w - pw) / 2
    py = TB + 32
    page(c, px, py, pw, ph, p)
    rooftop(c, px + pw * 0.045, py + ph * 0.045, pw * 0.91, ph * 0.91)

    c.rect(0, TB, 46, H - TB - 24, fill=p.chrome)
    c.vline(45.5, TB, H - TB - 24, p.hair)
    for i, t in enumerate(["brush", "smudge", "eraser", "lasso", "transform",
                           "hand"]):
        icon_btn(c, 8, TB + 16 + i * 36, t, btn=30, size=17, active=(i == 0))

    # --- the brush, in context ---------------------------------------------
    top = palette(c, col_x, 44, col_w, 148, "Brush", tools=("menu", "fold", "close"))
    c.rect(col_x + 1, 45, 2, 20, fill=p.accent2)
    c.circle(col_x + 32, top + 32, 16, outline=p.hair)
    c.disc(col_x + 32, top + 32, 7, "#1D1B18")
    c.text(col_x + 60, top + 22, "Ink pen", 11, "medium", p.ink1, "lm")
    c.text(col_x + 60, top + 38, "34 px  ·  1.2 mm", 9, "regular", p.ink4, "lm")
    hslider(c, col_x + 16, top + 62, col_w - 48, 0.45, "Size", "34 px")
    hslider(c, col_x + 16, top + 98, col_w - 48, 1.0, "Opacity", "100%")

    # --- layers -------------------------------------------------------------
    ly, lh = 200, 330
    top = palette(c, col_x, ly, col_w, lh, "Layers", tools=("menu", "plus"))
    c.text(col_x + 16, top + 12, "Normal", 10, "medium", p.ink2)
    c.text(col_x + col_w - 16, top + 12, "100%", 10, "regular", p.ink4, "ra")
    progress(c, col_x + 16, top + 32, col_w - 32, 1.0)
    hy = top + 46
    layers = [("Line art", "N", True, False), ("Hair", "N", True, False),
              ("Shadow", "M", True, False), ("Tone", "M", True, True),
              ("Underdrawing", "N", False, False), ("Paper", "N", True, True)]
    for i, (nm, blend, eye, lock) in enumerate(layers):
        yy = hy + i * 44
        sel = i == 2
        if sel:
            c.rect(col_x + 1, yy, col_w - 2, 44, fill=p.accent)
        c.rect(col_x + 12, yy + 8, 34, 28, fill=p.paper, outline=p.hair)
        draw_thumb(c, col_x + 14, yy + 10, 30, 24, i)
        glyph(c, "eye", col_x + 54, yy + 15, 11,
              p.paper if sel else (p.ink2 if eye else p.ink4), 1.1)
        c.text(col_x + 76, yy + 16, nm, 10, "medium" if sel else "regular",
               p.paper if sel else p.ink1, "lm")
        c.text(col_x + 76, yy + 30, "Normal · 100%" if not lock else "locked",
               8, "regular", p.paper if sel else p.ink4)
        c.text(col_x + col_w - 16, yy + 22, blend, 9, "medium",
               p.paper if sel else p.ink3, "rm")
        if i < 5:
            hline(c, col_x + 1, yy + 44, col_w - 2)

    # --- colour -------------------------------------------------------------
    cy = ly + lh + 10
    ch = H - ST - cy - 10
    top = palette(c, col_x, cy, col_w, ch, "Colour", tools=("menu", "fold", "close"))
    wx, wy, wr = col_x + col_w / 2, top + 74, 54

    # hue ring, drawn sober: one pass, no bloom
    for i in range(90):
        a0 = i * 4
        c.d.arc([(wx - wr) * S, (wy - wr) * S, (wx + wr) * S, (wy + wr) * S],
                a0, a0 + 5, fill=hsv_hex(i * 4), width=round(10 * S))
    # value / saturation square, as a coarse gradient
    sq = 66
    for i in range(12):
        for j in range(12):
            sv = j / 11.0
            vv = 1 - i / 13.0
            c.rect(wx - sq / 2 + i * sq / 12, wy - sq / 2 + j * sq / 12,
                   sq / 12 + 0.5, sq / 12 + 0.5, fill=hsv_sv(0.06, sv, vv * 0.95))
    c.rect(wx - 4, wy - 4, 8, 8, outline="#FFFFFF")

    # value bar and recents: the two things a colour palette must have
    vb_y = wy + wr + 16
    c.rect(col_x + 16, vb_y, col_w - 32, 8, fill="#1A1815")
    for i in range(28):
        c.rect(col_x + 16 + i * (col_w - 32) / 28, vb_y,
               (col_w - 32) / 28 + 0.6, 8, fill=hsv_sv(0.06, 0.55, i / 27.0))
    c.rect(col_x + 16 + (col_w - 32) * 0.72, vb_y - 2, 2.5, 12, fill=p.ink1)
    c.text(col_x + 16, vb_y + 22, "RECENT", 8, "medium", p.ink4, tracking=0.9)
    for r in range(2):
        for i in range(8):
            col = ["#1F1D1A", "#4A443A", "#8C6A4A", "#B4AB98", "#6E675B",
                   "#3F5A72", "#5E6B63", "#A5563F"][(i + r * 3) % 8]
            swatch(c, col_x + 16 + i * 29, vb_y + 34 + r * 22, 26, 18, col)

    c.text(col_x + 16, cy + ch - 64, "8C6A4A", 10, "medium", p.ink2)
    c.text(col_x + col_w - 16, cy + ch - 64, "sRGB", 9, "regular", p.ink4, "ra")
    for i, col in enumerate(SWATCHES):
        swatch(c, col_x + 16 + i * 30, cy + ch - 46, 26, 20, col)
    for i, g in enumerate(["menu", "plus", "minus", "check"]):
        glyph(c, g, col_x + 16 + i * 26, cy + ch - 20, 12, p.ink4, 1.1)
    status_bar(c, "Shadow  ·  6 layers  ·  Normal 100%",
               ["74%", "3200 × 2400", "300 dpi", "sRGB"])
    save(c, "07-layers-palettes-1920x1200.png")


SWATCHES = ["#1F1D1A", "#3F3A33", "#6E675B", "#A79C88", "#C9C0AE",
            "#8C6A4A", "#5E6B63", "#7A4F42"]


def draw_thumb(c, x, y, w, h, i):
    if i in (0, 4):
        c.line([(x + 4, y + h - 6), (x + w * 0.4, y + 5), (x + w - 4, y + h - 8)],
               ART_INK if i == 0 else ART_PENCIL, 1.1)
    elif i == 1:
        for k in range(4):
            c.line([(x + 5 + k * 5, y + 4), (x + 10 + k * 5, y + h - 4)],
                   ART_INK, 1)
    elif i == 2:
        c.d.rectangle([(x + 4) * S, (y + 6) * S, (x + w - 6) * S, (y + h - 5) * S],
                      fill="#CFC6B2")
    elif i == 3:
        for k in range(3):
            c.line([(x + 3, y + 5 + k * 6), (x + w - 3, y + 5 + k * 6)],
                   "#B9AF9C", 1)
    else:
        c.d.rectangle([(x + 3) * S, (y + 3) * S, (x + w - 3) * S, (y + h - 3) * S],
                      fill="#EFEADF")


def hsv_hex(deg):
    import colorsys
    r, g, b = colorsys.hsv_to_rgb((deg % 360) / 360.0, 0.55, 0.74)
    return "#%02X%02X%02X" % (int(r * 255), int(g * 255), int(b * 255))


def hsv_sv(hue, sat, val):
    import colorsys
    r, g, b = colorsys.hsv_to_rgb(hue, sat, val)
    return "#%02X%02X%02X" % (int(r * 255), int(g * 255), int(b * 255))


# === 08  Light and dark ====================================================

def screen_08():
    c = canvas(DARK)
    c.rect(0, 0, W, H, fill="#221F1B")

    c.text(44, 44, "Koma-San", 15, "semibold", "#EDE8DE")
    c.text(44, 66, "One structure, two appearances — 1920 × 1200, landscape", 11,
           "regular", "#8C8577")
    c.text(W - 44, 50, "SAME INK  ·  SAME RULES  ·  SAME MEASUREMENTS", 9, "medium",
           "#7A7365", "ra", tracking=0.9)

    tw, th = 716, 448
    for i, (pal, name, note) in enumerate([
            (LIGHT, "LIGHT — unbleached paper",
             "daylight, and anything that will be printed"),
            (DARK, "DARK — warm graphite",
             "night work, and a page that has to be the brightest thing")]):
        img = illustration_screen(pal).img
        img = img.resize((round(tw * S), round(th * S)), Image.LANCZOS)
        x0, y0 = 44 + i * (tw + 12), 96
        c.img.paste(img, (round(x0 * S), round(y0 * S)))
        c.rect(x0 - 1, y0 - 1, tw + 2, th + 2, outline="#4A4438")
        c.text(x0, y0 + th + 20, name, 10, "medium", "#EDE8DE", tracking=0.4)
        c.text(x0, y0 + th + 38, note, 10, "regular", "#8C8577")

    # the same tokens, side by side: the comparison the sheet exists for
    y = 96 + th + 74
    hline(c, 44, y, W - 88, "#3E382C")
    rows = [("desk", "desk"), ("chrome", "chrome"), ("panel", "panel"),
            ("panel 2", "panel2"), ("field", "field"), ("hairline", "hair"),
            ("ink 1", "ink1"), ("ink 3", "ink3")]
    for i, (nm, attr) in enumerate(rows):
        bx = 44 + i * 106
        c.text(bx, y + 74, nm, 8, "medium", "#7A7365", tracking=0.7)
        swatch(c, bx, y + 22, 34, 22, getattr(LIGHT, attr), outline="#4A4438")
        swatch(c, bx + 38, y + 22, 34, 22, getattr(DARK, attr), outline="#4A4438")
    c.text(44, y + 6, "LIGHT", 8, "medium", "#6A6355", tracking=0.9)
    c.text(82, y + 6, "DARK", 8, "medium", "#6A6355", tracking=0.9)

    y2 = y + 96
    cols = [("CHROME", "40 px bar, a 46 px dock, nothing over the page"),
            ("PANELS", "framed: 22 px title bar, 1 px outline, radius 2"),
            ("TYPE", "Inter 8 / 9 / 10 / 11 / 12 / 15, tabular figures"),
            ("ACCENT", "#3F5A72 — a selected row, the playhead, focus")]
    for i, (k, v) in enumerate(cols):
        cx = 44 + i * ((W - 88) / 4)
        c.text(cx, y2 + 20, k, 8, "medium", "#7A7365", tracking=0.9)
        c.text(cx, y2 + 38, v, 10, "regular", "#B7AF9F")

    # where the vocabulary came from, stated plainly
    y3 = y2 + 78
    hline(c, 44, y3, W - 88, "#3E382C")
    borrowed = [("PROCREATE", ["a single tool row above the page",
                               "size and opacity docked at the left edge",
                               "one contextual panel, opened from its tool",
                               "layers as flat rows, one accent for selection"]),
                ("CLIP STUDIO PAINT", ["framed palettes with a 22 px title bar",
                                       "a command bar and a tool hierarchy",
                                       "dense rows: the sheet, the timeline",
                                       "Simple mode and Studio mode"]),
                ("KOMA-SAN", ["the page is never covered by chrome",
                              "one accent, and only for state",
                              "three workspaces, three compositions",
                              "every measurement from one 4 px grid"])]
    for i, (head, items) in enumerate(borrowed):
        cx = 44 + i * ((W - 88) / 3)
        c.text(cx, y3 + 22, head, 8, "medium", "#7A7365", tracking=0.9)
        for j, it in enumerate(items):
            c.text(cx, y3 + 40 + j * 18, it, 10, "regular", "#9E9689")
    save(c, "08-light-and-dark-1920x1200.png")


# === run ===================================================================

SCREENS = {
    "01": screen_01, "02": screen_02, "03": screen_03, "04": screen_04,
    "05": screen_05, "06": screen_06, "07": screen_07, "08": screen_08,
}


def main(argv):
    want = [a for a in argv[1:] if not a.startswith("-")]
    for key, fn in SCREENS.items():
        if want and key not in want:
            continue
        fn()


if __name__ == "__main__":
    main(sys.argv)
