"""Koma-San — seventh study, the working kit.

Three revisions of "make it look designed" produced a themed mockup. This kit goes the
other way: neutral graphite chrome, a paper surface that fills the screen instead of
sitting in a frame, type in normal case at readable sizes, one clay accent that appears
only where the finger is, and — the part that cannot be faked — a real exposure sheet:
uniform rows, one column per level, a frozen frame column and frozen column headers.
"""

from __future__ import annotations

import math
import os

from PIL import Image, ImageDraw, ImageFilter

import v3kit as k
from v3kit import (S, ROOT, FONTS, catmull, taper, hatch_rect, hatch_ellipse,
                   ink_paste, paper_clip, font, serif)

OUT = os.path.join(ROOT, "docs", "design", "mockups", "v7")
ART_DIR = os.path.join(OUT, "art")

W, H = 1536, 960
TOPBAR = 42
TOOLS_W = 52            # the tool column, left
GAUGE_W = 92            # size over opacity, beside it
LEFT_W = TOOLS_W + GAUGE_W
RIGHT_W = 56            # the quick strip, right
CX0, CX1 = LEFT_W, W - RIGHT_W
GUTTER = 0

# --- surfaces ---------------------------------------------------------------
SHELL = "#232323"
SHELL2 = "#2B2B2B"
WELL = "#1C1C1C"
HAIR = "#3E3E3E"
HAIR2 = "#4C4C4C"
INK1 = "#EFEDE7"
INK2 = "#C4C1BA"
INK3 = "#8B8882"
INK4 = "#6B6862"
PAPER = "#F5F3EC"
PAPER2 = "#E4DFD2"
ART = "#242220"
PENCIL = "#B9B2A1"
CLAY = "#B0533A"

# v3kit's glyphs cut their counters with BOARD; on this shell that is the same ink.
k.BOARD = SHELL


def blend(a, b, t):
    """Mix two hex colours; t = 0 gives a, 1 gives b."""
    ar, ag, ab = int(a[1:3], 16), int(a[3:5], 16), int(a[5:7], 16)
    br, bg, bb = int(b[1:3], 16), int(b[3:5], 16), int(b[5:7], 16)
    return "#%02X%02X%02X" % (round(ar + (br - ar) * t),
                              round(ag + (bg - ag) * t),
                              round(ab + (bb - ab) * t))


class C(k.C):
    """Logical pixels; defaults follow this study's surfaces."""

    def __init__(self, w=W, h=H, bg=SHELL):
        super().__init__(w, h, bg)

    def text(self, x, y, s, size=12.5, weight="regular", color=INK1, anchor="la"):
        return k.C.text(self, x, y, s, size, weight, color, anchor)

    def save(self, name):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, name)
        out = Image.alpha_composite(self.img.convert("RGBA"), self.ov).convert("RGB")
        out.save(path)
        return path


# --- glyphs -----------------------------------------------------------------
# v3kit draws the tool silhouettes; the sheet needs a few marks of its own.

def glyph(c, kind, x, y, s, color, sw=1.5, bg=None):
    bg = SHELL if bg is None else bg
    kk = s / 20.0

    def L(x0, y0, x1, y1):
        c.line(x + x0 * kk, y + y0 * kk, x + x1 * kk, y + y1 * kk, color, sw)

    if kind == "lock":
        c.rect(x + 5.6 * kk, y + 9.0 * kk, 8.8 * kk, 7.4 * kk, outline=color, width=sw)
        box = [(x + 7.0 * kk) * S, (y + 3.2 * kk) * S,
               (x + 13.0 * kk) * S, (y + 9.2 * kk) * S]
        c.d.arc(box, 180, 360, fill=color, width=max(1, round(sw * S)))
        L(7.0, 6.2, 7.0, 9.0)
        L(13.0, 6.2, 13.0, 9.0)
    elif kind == "unlock":
        c.rect(x + 5.6 * kk, y + 9.0 * kk, 8.8 * kk, 7.4 * kk, outline=color, width=sw)
        box = [(x + 7.0 * kk) * S, (y + 3.2 * kk) * S,
               (x + 13.0 * kk) * S, (y + 9.2 * kk) * S]
        c.d.arc(box, 200, 360, fill=color, width=max(1, round(sw * S)))
        L(13.0, 6.2, 13.0, 9.0)
    elif kind == "onion":
        c.oval(x + 10 * kk, y + 10 * kk, 6.6 * kk, 6.6 * kk, outline=color, w=sw)
        c.oval(x + 10 * kk, y + 10 * kk, 3.0 * kk, 3.0 * kk, outline=color, w=sw * 0.9)
    elif kind == "insert":                    # a cell pushed down
        L(3.4, 6.2, 16.6, 6.2); L(3.4, 13.8, 16.6, 13.8)
        c.poly([(x + 10 * kk, y + 8.2 * kk), (x + 6.4 * kk, y + 11.6 * kk),
                (x + 13.6 * kk, y + 11.6 * kk)], fill=color)
    elif kind == "remove":                    # a cell pulled out
        L(3.4, 6.2, 16.6, 6.2); L(3.4, 13.8, 16.6, 13.8)
        c.poly([(x + 10 * kk, y + 11.6 * kk), (x + 6.4 * kk, y + 8.2 * kk),
                (x + 13.6 * kk, y + 8.2 * kk)], fill=color)
    elif kind == "hold":                      # a bracket over a run of frames
        L(6.4, 3.6, 6.4, 16.4)
        L(6.4, 3.6, 12.4, 3.6); L(6.4, 16.4, 12.4, 16.4)
    elif kind == "repeat":
        L(5.0, 6.2, 13.6, 6.2)
        box = [(x + 11.4 * kk) * S, (y + 3.0 * kk) * S,
               (x + 16.2 * kk) * S, (y + 9.4 * kk) * S]
        c.d.arc(box, 90, 270, fill=color, width=max(1, round(sw * S)))
        L(13.6, 10.4, 6.4, 10.4)
        c.poly([(x + 6.2 * kk, y + 10.4 * kk), (x + 9.4 * kk, y + 7.6 * kk),
                (x + 9.4 * kk, y + 13.2 * kk)], fill=color)
    elif kind == "blank":                     # an empty exposure: a dash
        L(5.4, 10.0, 14.6, 10.0)
    elif kind == "audio":
        for i, hh in enumerate((3.4, 6.6, 8.8, 5.2, 7.4, 4.0)):
            xx = 3.2 + i * 2.6
            L(xx, 10 - hh / 2, xx, 10 + hh / 2)
    elif kind == "grid":
        for i in range(4):
            p = 3.0 + i * 4.6
            L(3.0, p, 17.0, p)
            L(p, 3.0, p, 17.0)
    elif kind == "caret":
        L(8.4, 6.0, 11.6, 10.0); L(11.6, 10.0, 8.4, 14.0)
    elif kind == "loop":
        box = [(x + 4.0 * kk) * S, (y + 5.0 * kk) * S,
               (x + 16.0 * kk) * S, (y + 15.0 * kk) * S]
        c.d.arc(box, 20, 320, fill=color, width=max(1, round(sw * S)))
        c.poly([(x + 14.4 * kk, y + 3.6 * kk), (x + 18.0 * kk, y + 7.4 * kk),
                (x + 13.2 * kk, y + 8.2 * kk)], fill=color)
    elif kind == "step":
        for i in range(3):
            L(4.2 + i * 4.4, 14.6, 8.6 + i * 4.4, 5.4)
    else:
        k.glyph(c, kind, x, y, s, color, sw)


# --- chrome -----------------------------------------------------------------

MENUS = ("File", "Edit", "View", "Brush", "Layer", "Frame")


def menubar(c, title="rooftop-chase", right=None, zoom="74 %", doc=True,
            menus=MENUS):
    """Clip Studio's tablet bar: small menu words at an even pitch, no switcher, no
    decoration. The document's name sits at the far end with the page tools."""
    c.rect(0, 0, W, TOPBAR, fill=SHELL)
    c.line(0, TOPBAR - 0.5, W, TOPBAR - 0.5, HAIR, 1)
    # even pitch: every word gets the same slot, so the row reads as a row
    x = 16
    slot = 58
    for m in menus:
        c.text(x, 12, m, 11.5, "regular", INK2)
        x += slot
    right = W - 18 if right is None else right
    if zoom:
        c.text(right, 13, zoom, 10.5, "regular", INK4, "ra")
        right -= c.tw(zoom, 10.5) + 14
        c.line(right, 11, right, 30, HAIR, 1)
        right -= 12
    if doc:
        c.text(right, 13, title, 11.5, "regular", INK3, "ra")


# --- the instrument column ---------------------------------------------------

def gauge(c, x, y, w, value, numeral, unit, label, held=False, h=120):
    """A vertical control built the way a hand uses it: the whole column width is the
    target, the travel is absolute, and the number never leaves the screen."""
    c.text(x, y, label, 12.5, "regular", INK2 if held else INK3)
    ny = y + 19
    nw = c.text(x - 1, ny, numeral, 28, "semibold", INK1)
    c.text(x - 1 + nw + 5, ny + 17, unit, 11, "regular", INK4)
    if held:
        c.rect(x - 1, ny + 42, c.tw(numeral, 28, "semibold") + 1, 2, fill=PAPER)

    tx = x + 16
    top = y + 76
    bot = top + h
    c.line(tx, top, tx, bot, HAIR2, 2)
    for i in range(5):
        ty = top + h * i / 4
        c.line(tx + 5, ty, tx + (12 if i % 2 == 0 else 9), ty, HAIR2, 1)
    ky = top + h * (1 - value)
    c.line(tx, ky, tx, bot, PAPER if held else INK2, 2)
    kw = 36
    c.rect(tx - kw / 2, ky - 8, kw, 16, fill=PAPER if held else "#3C3C3C",
           outline=None if held else HAIR2, width=1, radius=3)
    if held:
        for dx in (-5, 5):
            c.line(tx + dx, ky - 3.5, tx + dx, ky + 3.5, WELL, 1)
    return ky


TOOLS_ILLUS = [("Ink brush", "brush"), ("Pencil", "pencil"), ("Marker", "marker"),
               ("Eraser", "eraser"), ("Lasso", "lasso"), ("Transform", "transform")]

# in a scene the column also needs what a scene needs
TOOLS_ANIMATE = [("Ink brush", "brush"), ("Pencil", "pencil"), ("Eraser", "eraser"),
                 ("Lasso", "lasso"), ("Transform", "transform"), ("Marker", "marker")]


def tools_left(c, tools=TOOLS_ILLUS, active="Ink brush", top=TOPBAR, pad=62):
    """The palette at the left edge, one column, thumb-high cells — and dropped a
    hand's width below the corner, where a thumb reaches without regripping the
    tablet. Clip Studio and ibisPaint both work this way."""
    y0 = top + pad - 12
    c.rect(0, y0, TOOLS_W, H - y0, fill=SHELL2)
    c.line(TOOLS_W - 0.5, y0, TOOLS_W - 0.5, H, HAIR, 1)
    c.line(0, y0, TOOLS_W, y0, HAIR, 1)
    y = top + pad
    for (name, kind) in tools:
        on = name == active
        if on:
            c.rect(2, y + 3, TOOLS_W - 5, 38, fill="#303030")
            c.rect(TOOLS_W - 3, y + 8, 2.4, 28, fill=CLAY)
        glyph(c, kind, 16, y + 9, 21, INK1 if on else INK3, 1.5)
        y += 44


def vgauge(c, x, y, w, value, numeral, unit, label, held=False, h=96):
    """Procreate's gauge, in Clip Studio's position: the number on top, a thin groove,
    a knob you can take from anywhere on the strip, and the fill below your finger."""
    nw = c.text(x, y, numeral, 21, "semibold", INK1)
    c.text(x + nw + 4, y + 12, unit, 10, "regular", INK4)
    if held:
        c.rect(x, y + 28, nw + 1, 2, fill=PAPER)
    c.text(x, y + 32, label, 10.5, "regular", INK3)
    tx = x + 12
    top = y + 58
    bot = top + h
    c.line(tx, top, tx, bot, HAIR2, 2)
    for i in range(5):
        ty = top + h * i / 4
        c.line(tx + 4, ty, tx + (9 if i % 2 == 0 else 7), ty, HAIR2, 1)
    ky = top + h * (1 - value)
    c.line(tx, ky, tx, bot, PAPER if held else INK2, 2)
    kw = 30
    c.rect(tx - kw / 2, ky - 7, kw, 14, fill=PAPER if held else "#3C3C3C",
           outline=None if held else HAIR2, width=1, radius=3)
    if held:
        for dx in (-4, 4):
            c.line(tx + dx, ky - 3, tx + dx, ky + 3, WELL, 1)
    return ky


def gauges_left(c, size_num="120", size_val=0.47, size_unit="px", op_num="86",
                op_val=0.86, held=None, top=TOPBAR, pad=62,
                brush=("Wash", "Bristle")):
    """Size above opacity, beside the tools, both vertical, both always on screen —
    and level with the tools, not pinned to the corner."""
    x0 = TOOLS_W
    y0 = top + pad - 12
    c.rect(x0, y0, GAUGE_W, H - y0, fill=SHELL)
    c.line(0, y0, x0, y0, HAIR, 1)
    y = top + pad
    vgauge(c, x0 + 12, y, GAUGE_W - 20, size_val, size_num, size_unit, "Size",
           held == "size")
    y += 186
    c.line(x0 + 10, y - 6, x0 + GAUGE_W - 10, y - 6, HAIR, 1)
    vgauge(c, x0 + 12, y + 12, GAUGE_W - 20, op_val, op_num, "%", "Opacity",
           held == "opacity")
    # what the gauges are currently driving
    by = top + pad + 412
    c.line(x0 + 10, by - 12, x0 + GAUGE_W - 10, by - 12, HAIR, 1)
    glyph(c, "brush", x0 + 14, by, 18, INK3, 1.4)
    c.text(x0 + 40, by + 1, brush[0], 11, "regular", INK1)
    c.text(x0 + 40, by + 17, brush[1], 10, "regular", INK4)


def strip_right(c, tools=(), colour=ART, layers="6", top=TOPBAR, sheet=False):
    """The right edge: the file's own verbs, and nothing that changes a stroke."""
    x0 = W - RIGHT_W
    c.rect(x0, top, RIGHT_W, H - top, fill=SHELL)
    c.line(x0 + 0.5, top, x0 + 0.5, H, HAIR, 1)
    cx = x0 + RIGHT_W / 2
    y = top + 54
    glyph(c, "undo", cx - 9, y, 18, INK2, 1.4)
    y += 40
    glyph(c, "redo", cx - 9, y, 18, INK3, 1.4)
    y += 52
    c.line(x0 + 12, y - 12, W - 12, y - 12, HAIR, 1)
    glyph(c, "layers", cx - 10, y, 20, INK3, 1.4)
    c.text(cx, y + 25, layers, 10, "regular", INK4, "ma")
    y += 52
    glyph(c, "colour", cx - 10, y, 20, INK3, 1.4)
    c.ellipse(cx, y + 34, 6, fill=colour, outline=HAIR2, w=1)
    if sheet:
        y += 58
        c.line(x0 + 12, y - 6, W - 12, y - 6, HAIR, 1)
        glyph(c, "sheet", cx - 10, y + 10, 20, INK2, 1.4)
        c.text(cx, y + 36, "Sheet", 10, "regular", INK3, "ma")
    return x0


# --- panels and rows ---------------------------------------------------------

def panel(c, x, y, w, h, edge=HAIR):
    c.rect(x, y, w, h, fill=SHELL)
    c.line(x + 0.5, y, x + 0.5, y + h, edge, 1)


def row_slider(c, x, y, w, label, value, v, live=False, unit=""):
    """A setting: a name, its value, and a rule you can drag. No box around it."""
    c.text(x, y, label, 12.5, "regular", INK2)
    val = f"{value}{unit}"
    c.text(x + w, y, val, 12.5, "medium", INK1, "ra")
    ty = y + 24
    c.line(x, ty, x + w, ty, HAIR, 1)
    c.line(x, ty, x + w * v, ty, PAPER if live else INK2, 1.4)
    kx = x + w * v
    c.rect(kx - 2, ty - 6, 4, 13, fill=PAPER if live else INK2)
    return ty


# --- paper -------------------------------------------------------------------

def paper_fill(c, x, y, w, h, path, crop=None):
    c.rect(x, y, w, h, fill=PAPER)
    ink_paste(c, x, y, w, h, path, color=(36, 34, 32), crop=crop, gain=1.7)


def cover_crop(size, target_ratio, anchor=0.5):
    sw, sh = size
    if sw / sh > target_ratio:
        nw = sh * target_ratio
        x0 = (sw - nw) * anchor
        return (round(x0), 0, round(x0 + nw), sh)
    nh = sw / target_ratio
    y0 = (sh - nh) * anchor
    return (0, round(y0), sw, round(y0 + nh))


def wet_patch(c, pts, colour=(214, 190, 148), alpha=58, edge=True):
    """A laid wash: one boundary, one darker settle line, no seams."""
    c.wash(pts, colour, alpha)
    if edge:
        for i in range(len(pts) - 1):
            c.od.line([(pts[i][0] * S, pts[i][1] * S),
                       (pts[i + 1][0] * S, pts[i + 1][1] * S)],
                      fill=(150, 118, 70, 70), width=max(1, round(1.1 * S)))


def soft_wash(c, shapes, colour=(206, 184, 146), alpha=34, blur=9, edge=None,
              edge_alpha=70):
    """Paint that reads as paint: shapes are drawn into a mask, blurred, and laid on
    at low opacity. No hard polygon edges, no banding, no repeats."""
    mask = Image.new("L", c.img.size, 0)
    md = ImageDraw.Draw(mask)
    for kind, pts in shapes:
        if kind == "poly":
            md.polygon([(x * S, y * S) for x, y in pts], fill=255)
        else:
            x, y, r = pts
            md.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=255)
    if blur:
        mask = mask.filter(ImageFilter.GaussianBlur(blur * S))
    layer = Image.new("RGBA", c.img.size, colour + (0,))
    layer.putalpha(mask.point(lambda v: int(v * alpha / 255)))
    c.ov = Image.alpha_composite(c.ov, layer)
    c.od = ImageDraw.Draw(c.ov)
    if edge:
        emask = Image.new("L", c.img.size, 0)
        ed = ImageDraw.Draw(emask)
        for i in range(len(edge) - 1):
            ed.line([(edge[i][0] * S, edge[i][1] * S),
                     (edge[i + 1][0] * S, edge[i + 1][1] * S)], fill=255,
                    width=max(1, round(2.0 * S)))
        emask = emask.filter(ImageFilter.GaussianBlur(3.6 * S))
        elayer = Image.new("RGBA", c.img.size, (150, 116, 68, 0))
        elayer.putalpha(emask.point(lambda v: int(v * edge_alpha / 255)))
        c.ov = Image.alpha_composite(c.ov, elayer)
        c.od = ImageDraw.Draw(c.ov)


def wash_stroke(c, pts, w=120, alpha=30, colour=(206, 184, 146), blur=8):
    """One stroke of a wash, with a wet edge where the pigment settled."""
    spine = taper(pts, w, w * 0.74, 0.4, 2.4)
    upper, lower = [], []
    for i, (x, y, ww) in enumerate(spine):
        j = min(len(spine) - 1, i + 1)
        dx, dy = spine[j][0] - x, spine[j][1] - y
        n = math.hypot(dx, dy) or 1.0
        nx, ny = -dy / n, dx / n
        upper.append((x + nx * ww / 2, y + ny * ww / 2))
        lower.append((x - nx * ww / 2, y - ny * ww / 2))
    poly = upper + lower[::-1]
    soft_wash(c, [("poly", poly)], colour, alpha, blur, edge=lower,
              edge_alpha=58)


def footprint(c, x, y, r=60, colour="#6E6A62"):
    """The tip at its real size, the way Procreate shows it: one thin ring, no fill."""
    rgb = tuple(int(colour[i:i + 2], 16) for i in (1, 3, 5))
    c.od.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S],
                 outline=rgb + (150,), width=max(1, round(1.1 * S)))
    c.od.ellipse([(x - 1.4) * S, (y - 1.4) * S, (x + 1.4) * S, (y + 1.4) * S],
                 fill=rgb + (150,))


# --- the exposure sheet ------------------------------------------------------

ROW = 26
SRC_FRAMES = 48
SRC_FPS = 12

# (letter, name, file kind, hue)
LEVELS = [
    ("A", "Sky", "png", "#8C93A0"),
    ("B", "Roof", "tlv", "#A08A6C"),
    ("C", "Koma", "tlv", "#B07A62"),
    ("D", "Dial", "tlv", "#9AA86B"),
    ("E", "Shadow", "tlv", "#7F93A6"),
    ("F", "Hands", "tlv", "#AE8397"),
    ("G", "FX", "tlv", "#B3A05F"),
    ("AUDIO", "track", "wav", "#6E6A63"),
    ("H", "Light", "tlv", "#86A69B"),
    ("I", "Eyes", "tlv", "#8E8A82"),
]

# exposures per level: (start frame, length, drawing number or None for a hold-through)
RUNS = {
    "A": [(1, 48, "1")],
    "B": [(1, 12, "1"), (13, 16, "2"), (29, 20, "3")],
    "C": [(1 + 2 * i, 2, str(i + 1)) for i in range(24)],
    "D": [(3, 2, "1"), (5, 2, "2"), (7, 2, "3"), (9, 2, "4"), (11, 9, "5"),
          (20, 2, "6"), (22, 2, "7"), (26, 6, "8"), (32, 4, "9"), (36, 13, "10")],
    "E": [(9 + 4 * i, 4, str(i + 1)) for i in range(10)],
    "F": [(17, 2, "1"), (19, 2, "2"), (23, 2, "3"), (25, 2, "4"), (33, 4, "5")],
    "G": [(13, 1, "1"), (17, 1, "2"), (25, 1, "3"), (26, 2, "4"), (37, 3, "5")],
    "H": [(15, 2, "1"), (21, 2, "2"), (29, 4, "3")],
    "I": [],
}


WIDTHS = {"A": 141, "B": 157, "C": 165, "D": 157, "E": 153, "F": 149,
          "G": 133, "AUDIO": 141, "H": 155, "I": 141}


def _col_widths(widths):
    return widths or {}


FRAME_W = 66


def xsheet(c, x0, y0, w, h, frame_top, rows, current, sel=None, widths=None,
           col_shift=0, scene_end=None, active_col=None):
    """Rows are frames, columns are levels, headers and frame numbers stay put.

    `sel` is (level, first_frame, last_frame) — the exposure selection.
    """
    widths = widths or {}
    head1, head2 = 34, 18
    rows_top = y0 + head1 + head2
    xs = []
    x = x0 + FRAME_W - col_shift
    for letter, name, kind, hue in LEVELS:
        cw = widths.get(letter, WIDTHS.get(letter, 140))
        xs.append((letter, name, kind, hue, x, cw))
        x += cw
    x_end = x
    bottom = y0 + h

    c.rect(x0, y0, w, h, fill=WELL)
    # column tints: identity you can feel without reading a label
    for letter, name, kind, hue, cx, cw in xs:
        c.rect(cx, rows_top, cw, bottom - rows_top,
               fill=blend(WELL, hue, 0.055 if letter != "AUDIO" else 0.035))

    # rows
    for i in range(rows + 1):
        f = frame_top + i
        yy = rows_top + i * ROW
        if yy > bottom + 1:
            break
        big = (f - 1) % 6 == 0
        c.line(x0 + FRAME_W, yy, x_end, yy, HAIR2 if big else HAIR, 1)
    # verticals
    for letter, name, kind, hue, cx, cw in xs:
        c.line(cx, y0, cx, bottom, HAIR, 1)

    # --- the sheet's content ------------------------------------------------
    for letter, name, kind, hue, cx, cw in xs:
        if letter == "AUDIO":
            _wave(c, cx, rows_top, cw, bottom, frame_top, rows, hue)
            continue
        for start, length, num in RUNS.get(letter, []):
            if start + length - 1 < frame_top or start > frame_top + rows:
                continue
            top = rows_top + (start - frame_top) * ROW
            bot = rows_top + (start + length - frame_top) * ROW
            top_c = max(top, rows_top)
            bot_c = min(bot, bottom)
            if bot_c <= top_c:
                continue
            if top + 4 >= bottom:
                continue
            # a run that began above the window still names itself, quietly
            carried = top < rows_top - 1
            c.text(cx + 14, max(rows_top, top) + 5, num, 12.5,
                   "regular" if carried else "medium",
                   INK3 if carried else INK1)

    # --- the frame column ---------------------------------------------------
    c.rect(x0, rows_top, FRAME_W, bottom - rows_top, fill=SHELL2)
    c.line(x0 + FRAME_W, rows_top, x0 + FRAME_W, bottom, HAIR2, 1)
    for i in range(rows + 1):
        f = frame_top + i
        yy = rows_top + i * ROW
        if yy > bottom - 16:
            break
        if f > SRC_FRAMES:
            continue
        on = f == current
        col = INK1 if on else (INK2 if (f - 1) % 6 == 0 else INK4)
        c.text(x0 + 40, yy + 8, str(f), 11.5, "semibold" if on else "regular",
               col, "ra")
        if (f - 1) % 6 == 0:
            c.line(x0 + 4, yy, x0 + 9, yy, HAIR2, 1)

    # --- where the next column would go -------------------------------------
    if x_end < x0 + w - 70:
        gx = x_end + 12
        c.rect(gx, rows_top + 8, 26, 26, outline=HAIR2, width=1, radius=3)
        c.line(gx + 8, rows_top + 21, gx + 18, rows_top + 21, INK4, 1.3)
        c.line(gx + 13, rows_top + 16, gx + 13, rows_top + 26, INK4, 1.3)


    # --- the scene's end ----------------------------------------------------
    if scene_end and frame_top <= scene_end <= frame_top + rows:
        ey = rows_top + (scene_end - frame_top + 1) * ROW
        if ey < bottom - 8:
            c.rect(x0 + FRAME_W, ey, min(x_end, x0 + w) - x0 - FRAME_W,
                   bottom - ey, fill="#151515")
            c.rect(x0, ey, FRAME_W, bottom - ey, fill="#1A1A1A")
            c.line(x0 + FRAME_W, ey, min(x_end, x0 + w), ey, HAIR2, 1)
            bar = min(x_end, x0 + w) - x0 - FRAME_W - 28
            c.rect(x0 + FRAME_W + 14, ey - 6, bar, 12, fill=SHELL2,
                   outline=HAIR2, width=1, radius=5)
            for i in range(-1, 2):
                c.line(x0 + w / 2 + i * 8, ey - 3, x0 + w / 2 + i * 8, ey + 3,
                       INK3, 1.5)
            c.text(x0 + 40, ey + 6, str(scene_end), 11, "medium", INK3, "ra")
            c.text(x0 + FRAME_W + 14, ey + 18, "end of scene · drag to add frames",
                   10.5, "regular", INK4)

    # --- headers (frozen) ---------------------------------------------------
    c.rect(x0, y0, w, head1 + head2, fill=SHELL2)
    for letter, name, kind, hue, cx, cw in xs:
        on = letter == active_col
        c.rect(cx, y0, 4, head1, fill=hue)
        label = letter
        c.text(cx + 14, y0 + 8, label, 12.5, "semibold", INK1)
        c.text(cx + 14 + c.tw(label, 12.5, "semibold") + 8, y0 + 11, name,
               11, "regular", INK2 if on else INK3)
        if on:
            c.rect(cx + 0.5, y0 + 0.5, cw - 1, head1 + head2 - 1,
                   outline=INK2, width=1.4)
            c.rect(cx + 4, y0 + head1 + head2 - 3, min(cw - 8, 34), 2.5, fill=CLAY)
        if letter != "AUDIO":
            glyph(c, "eye", cx + cw - 40, y0 + 9, 16, INK3, 1.3, bg=SHELL2)
            # the column's edge: drag it to change the width
            c.line(cx + cw - 8.5, y0 + 8, cx + cw - 8.5, y0 + 26, HAIR2, 1)
            for dy in (12, 17, 22):
                c.line(cx + cw - 12, y0 + dy, cx + cw - 5, y0 + dy, HAIR2, 1)
        else:
            glyph(c, "audio", cx + cw - 20, y0 + 9, 15, INK3, 1.2, bg=SHELL2)
        c.line(cx, y0 + head1, cx + cw, y0 + head1, HAIR, 1)
        c.text(cx + 14, y0 + head1 + 4, kind, 9.5, "regular", INK4)
    c.rect(x0, y0, FRAME_W, head1 + head2, fill=SHELL)
    c.line(x0 + FRAME_W, y0, x0 + FRAME_W, y0 + head1 + head2, HAIR2, 1)
    c.text(x0 + 14, y0 + 8, "Frame", 10.5, "regular", INK4)
    c.line(x0, y0 + head1 + head2 - 0.5, x_end, y0 + head1 + head2 - 0.5, HAIR2, 1)

    # --- the current frame --------------------------------------------------
    if frame_top <= current <= frame_top + rows:
        cy = rows_top + (current - frame_top) * ROW
        c.od.line([(x0, cy * S), (min(x_end, x0 + w) * S, cy * S)],
                  fill=(239, 237, 231, 46), width=max(1, round(5 * S)))
        c.od.line([(x0 + FRAME_W, cy * S), (min(x_end, x0 + w) * S, cy * S)],
                  fill=(239, 237, 231, 150), width=max(1, round(1.4 * S)))
        c.od.polygon([((x0 + 56) * S, (cy + ROW / 2) * S),
                      ((x0 + 47) * S, (cy + ROW / 2 - 7) * S),
                      ((x0 + 47) * S, (cy + ROW / 2 + 7) * S)],
                     fill=(239, 237, 231, 255))

    # --- the selection ------------------------------------------------------
    if sel:
        letter, f0, f1 = sel
        for l2, name, kind, hue, cx, cw in xs:
            if l2 != letter:
                continue
            top = rows_top + (f0 - frame_top) * ROW
            bot = rows_top + (f1 - frame_top + 1) * ROW
            top, bot = max(top, rows_top), min(bot, bottom)
            # a tint you can still read the sheet through, then the edge
            c.od.rectangle([(cx + 1.5) * S, (top + 1.5) * S,
                            (cx + cw - 1.5) * S, (bot - 1.5) * S],
                           fill=(239, 237, 231, 14))
            c.od.rectangle([(cx + 1.5) * S, (top + 1.5) * S,
                            (cx + cw - 1.5) * S, (bot - 1.5) * S],
                           outline=(239, 237, 231, 255),
                           width=max(2, round(1.8 * S)))
            c.od.rectangle([(cx + cw - 14) * S, (bot - 14) * S,
                            (cx + cw - 4) * S, (bot - 4) * S],
                           fill=(239, 237, 231, 255))
            c.od.line([((cx + cw - 12) * S, (bot - 9) * S),
                       ((cx + cw - 6) * S, (bot - 9) * S)],
                      fill=(28, 28, 28, 255), width=max(1, round(1.2 * S)))
            break
    return dict(x_end=x_end, rows_top=rows_top, xs=xs, bottom=bottom)


def _wave(c, cx, top, cw, bottom, frame_top, rows, hue):
    """The sound column: the scene's own dialogue, read as amplitude."""
    col = blend(hue, WELL, 0.32)
    mid = (top + bottom) / 2
    step = 2.0
    for i in range(int((bottom - top) / step)):
        y = top + i * step
        f = frame_top + (y - top) / ROW
        a = 0.0
        for s0, l, wmax in ((11.0, 7.0, 0.92), (19.0, 9.0, 0.46), (31.0, 5.0, 0.72)):
            if s0 <= f <= s0 + l:
                ph = (f - s0) / l
                a = max(a, wmax * math.sin(math.pi * ph) ** 0.5)
        if a < 0.05:
            continue
        syl = 0.42 + 0.58 * abs(math.sin(f * 2.9) * math.cos(f * 1.1))
        half = (cw * 0.34) * a * syl
        c.line(cx + cw / 2 - half, y, cx + cw / 2 + half, y, col, 1.4)
    c.line(cx + cw / 2, top, cx + cw / 2, bottom, blend(col, WELL, 0.5), 0.8)


def _arrow(c, cx, cy, s, d, col, w=1.7):
    if d == "u":
        c.poly([(cx - s, cy + s * 0.6), (cx + s, cy + s * 0.6), (cx, cy - s * 0.8)],
               fill=col)
    elif d == "d":
        c.poly([(cx - s, cy - s * 0.6), (cx + s, cy - s * 0.6), (cx, cy + s * 0.8)],
               fill=col)
    elif d == "l":
        c.poly([(cx + s * 0.6, cy - s), (cx + s * 0.6, cy + s), (cx - s * 0.8, cy)],
               fill=col)
    else:
        c.poly([(cx - s * 0.6, cy - s), (cx - s * 0.6, cy + s), (cx + s * 0.8, cy)],
               fill=col)


def level_bar(c, x0, x1, y, active="C", label="Levels", pad=40):
    """Which column the next stroke lands in: the sheet's own columns, in the sheet's
    own order, with the sheet's own tints — one tap apart."""
    h = 46
    c.rect(x0, y, x1 - x0, h, fill=SHELL2)
    c.line(x0, y, x1, y, HAIR, 1)
    c.line(x0, y + h - 0.5, x1, y + h - 0.5, HAIR, 1)
    glyph(c, "layers", x0 + 12, y + 14, 17, INK4, 1.3, bg=SHELL2)
    x = x0 + 42
    for letter, name, kind, hue in LEVELS:
        if letter == "AUDIO":
            continue
        on = letter == active
        w = pad + c.tw(name, 11.5)
        if x + w > x1 - 50:
            break
        if on:
            c.rect(x, y + 6, w, h - 12, fill="#313131")
            c.rect(x, y + 6, 3, h - 12, fill=hue)
            c.rect(x, y + 6, w, h - 12, outline=HAIR2, width=1)
        else:
            c.rect(x, y + 12, 3, h - 24, fill=blend(SHELL2, hue, 0.55))
        c.text(x + 12, y + 17, letter, 11, "semibold", INK1 if on else INK4)
        c.text(x + 26, y + 17, name, 11.5, "regular", INK2 if on else INK4)
        x += w + 4
    c.rect(x + 2, y + 14, 26, 18, outline=HAIR2, width=1, radius=3)
    c.line(x + 10, y + 23, x + 20, y + 23, INK4, 1.2)
    c.line(x + 15, y + 18, x + 15, y + 28, INK4, 1.2)
    if x + 96 < x1 - 40:
        c.text(x1 - 14, y + 17, label, 10.5, "regular", INK4, "ra")


def tick_box(c, x, y, on, size=15, colour=None):
    c.rect(x, y, size, size, outline=colour or HAIR2, width=1, radius=3)
    if on:
        c.line(x + 3.4, y + 7.6, x + 6.4, y + 10.8, colour or INK1, 1.6)
        c.line(x + 6.4, y + 10.8, x + 11.6, y + 4.2, colour or INK1, 1.6)


def stepper(c, x, y, value, w=96):
    c.rect(x, y, w, 26, outline=HAIR, width=1, radius=3)
    glyph(c, "minus", x + 7, y + 6, 14, INK3, 1.3, bg=SHELL2)
    c.text(x + w / 2, y + 7, str(value), 12, "medium", INK1, "ma")
    glyph(c, "plus", x + w - 21, y + 6, 14, INK3, 1.3, bg=SHELL2)


def onion_panel(c, x, y, w=318, before=2, after=1, mode="mono",
                start=60, step=20, prev_col=None, next_col="#6E88AE"):
    """CSP's onion skin settings, laid out for a finger: how many cels either side,
    what colour they are, and how fast they fall off."""
    prev_col = CLAY if prev_col is None else prev_col
    h = 348
    c.rect(x, y, w, h, fill=SHELL2, outline=HAIR2, width=1, radius=3)
    c.text(x + 16, y + 14, "Onion skin", 13, "semibold", INK1)
    tick_box(c, x + w - 32, y + 12, True)
    c.line(x + 16, y + 40, x + w - 16, y + 40, HAIR, 1)

    c.text(x + 16, y + 54, "Cels before", 11, "regular", INK3)
    stepper(c, x + w - 112, y + 46, before)
    c.text(x + 16, y + 94, "Cels after", 11, "regular", INK3)
    stepper(c, x + w - 112, y + 86, after)
    c.line(x + 16, y + 126, x + w - 16, y + 126, HAIR, 1)

    c.text(x + 16, y + 140, "Colour", 11, "regular", INK3)
    sx = x + 16
    for name, key in (("Mono", "mono"), ("Half", "half"), ("Colour", "colour")):
        on = key == mode
        sw = c.tw(name, 10.5) + 22
        c.rect(sx, y + 158, sw, 24, fill="#313131" if on else None,
               outline=HAIR2 if on else HAIR, width=1, radius=3)
        c.text(sx + 11, y + 165, name, 10.5, "medium" if on else "regular",
               INK1 if on else INK4)
        sx += sw + 5
    c.text(x + 16, y + 198, "Previous", 10.5, "regular", INK3)
    c.rect(x + 86, y + 194, 34, 14, fill=blend(SHELL2, prev_col, 0.72))
    c.text(x + 132, y + 198, "Next", 10.5, "regular", INK3)
    c.rect(x + 172, y + 194, 34, 14, fill=blend(SHELL2, next_col, 0.72))
    c.line(x + 16, y + 222, x + w - 16, y + 222, HAIR, 1)

    c.text(x + 16, y + 236, "Opacity", 11, "regular", INK3)
    c.text(x + 16, y + 258, "Start", 10.5, "regular", INK4)
    c.text(x + 96, y + 256, "%d %%" % start, 12, "medium", INK1)
    c.text(x + 158, y + 258, "Step", 10.5, "regular", INK4)
    c.text(x + 220, y + 256, "%d %%" % step, 12, "medium", INK1)
    c.line(x + 16, y + 286, x + w - 16, y + 286, HAIR, 1)
    c.text(x + 16, y + 300, "Register these as a light table", 11, "regular", INK2)
    glyph(c, "chevron", x + w - 30, y + 298, 12, INK4, 1.3, bg=SHELL2)
    c.text(x + 16, y + 324, "the registered copy keeps its colour, not its opacity",
           10, "regular", INK4)


# --- colour ----------------------------------------------------------------

def _hsv_rgb(h, s, v):
    h = (h % 1.0) * 6.0
    i = int(h)
    f = h - i
    p = v * (1.0 - s)
    q = v * (1.0 - s * f)
    t = v * (1.0 - s * (1.0 - f))
    r, g, b = ((v, t, p), (q, v, p), (p, v, t),
               (p, q, v), (t, p, v), (v, p, q))[i % 6]
    return int(r * 255), int(g * 255), int(b * 255)


def colour_ring(c, cx, cy, r_out, r_in):
    """The hue ring, drawn once: angle is hue, and the ring is the only place hue lives."""
    d = int(round(2 * r_out * S))
    im = Image.new("RGBA", (d, d), (0, 0, 0, 0))
    px = im.load()
    for j in range(d):
        fy = (j + 0.5) / S - r_out
        for i in range(d):
            fx = (i + 0.5) / S - r_out
            r = math.hypot(fx, fy)
            edge = min(r - r_in, r_out - r)
            if edge < -1.0:
                continue
            a = int(255 * max(0.0, min(1.0, edge + 0.5)))
            h = (math.atan2(-fy, fx) / (2 * math.pi)) % 1.0
            R, G, B = _hsv_rgb(h, 1.0, 1.0)
            px[i, j] = (R, G, B, a)
    c.img.paste(im, (round((cx - r_out) * S), round((cy - r_out) * S)), im)


def colour_square(c, cx, cy, size, hue):
    """Inside the ring: saturation across, value down, at the hue the ring is showing."""
    d = int(round(size * S))
    im = Image.new("RGBA", (d, d), (0, 0, 0, 255))
    px = im.load()
    for j in range(d):
        v = 1.0 - (j + 0.5) / d
        for i in range(d):
            s_ = (i + 0.5) / d
            R, G, B = _hsv_rgb(hue, s_, v)
            px[i, j] = (R, G, B, 255)
    c.img.paste(im, (round((cx - size / 2) * S), round((cy - size / 2) * S)), im)
    c.rect(cx - size / 2 - 1, cy - size / 2 - 1, size + 2, size + 2,
           outline="#141414", width=1)


def colour_panel(c, x, y, hue=0.405, sat=0.62, val=0.50, hexv="#3E7A56",
                 w=380, held=None, recent=None, swatch=True):
    """Clip Studio's colour wheel, laid out for a finger: hue on the ring, the square
    inside it for saturation and value, and one line that says what you picked."""
    r_out, r_in, sq = 152, 118, 156
    r_out = (w - 60) / 2
    r_in = r_out - 34
    sq = (r_in - 10) * 1.414
    h = 46 + int(r_out * 2) + 52 + 44 + 40
    c.rect(x, y, w, h, fill=SHELL2, outline=HAIR2, width=1, radius=3)

    # header: the colour in hand, the one it replaced, and the way out
    c.text(x + 18, y + 15, "Colour", 13, "semibold", INK1)
    c.rect(x + w - 116, y + 13, 26, 20, fill=hexv, outline="#141414", width=1)
    c.rect(x + w - 84, y + 13, 26, 20, fill="#D9D3C4", outline="#141414", width=1)
    c.text(x + w - 18, y + 15, "Done", 12, "medium", INK2, "ra")
    c.line(x + 16, y + 42, x + w - 16, y + 42, HAIR, 1)

    cx = x + w / 2
    cy = y + 46 + r_out + 6
    colour_ring(c, cx, cy, r_out, r_in)
    colour_square(c, cx, cy, sq, hue)

    # the knot on the ring, at the hue
    ang = hue * 2 * math.pi
    kx = cx + math.cos(ang) * (r_in + (r_out - r_in) / 2)
    ky = cy - math.sin(ang) * (r_in + (r_out - r_in) / 2)
    rr = 11 if held == "hue" else 8
    c.od.ellipse([(kx - rr) * S, (ky - rr) * S, (kx + rr) * S, (ky + rr) * S],
                 fill=(0, 0, 0, 0), outline=(255, 255, 255, 255),
                 width=max(1, round((2.6 if held == "hue" else 1.8) * S)))
    c.od.ellipse([(kx - rr - 2) * S, (ky - rr - 2) * S,
                  (kx + rr + 2) * S, (ky + rr + 2) * S],
                 outline=(0, 0, 0, 120), width=max(1, round(1 * S)))

    # the crosshair on the square, at the saturation and value
    sx2 = cx - sq / 2 + sat * sq
    sy2 = cy - sq / 2 + (1 - val) * sq
    cr = 7 if held == "sv" else 5.5
    c.od.ellipse([(sx2 - cr) * S, (sy2 - cr) * S, (sx2 + cr) * S, (sy2 + cr) * S],
                 outline=(255, 255, 255, 255), width=max(1, round(1.7 * S)))
    c.od.ellipse([(sx2 - cr - 2) * S, (sy2 - cr - 2) * S,
                  (sx2 + cr + 2) * S, (sy2 + cr + 2) * S],
                 outline=(0, 0, 0, 130), width=max(1, round(1 * S)))

    # what you picked, in the two ways you might need to say it
    ry = y + 46 + r_out * 2 + 18
    c.rect(x + 16, ry, 74, 24, outline=HAIR, width=1, radius=3)
    c.text(x + 26, ry + 6, hexv.lstrip("#"), 12, "medium", INK1)
    c.text(x + 102, ry + 6, "H %d°  S %d  V %d" % (round(hue * 360),
                                                   round(sat * 100),
                                                   round(val * 100)),
           11, "regular", INK3)
    c.text(x + w - 16, ry + 6, "RGB %d %d %d" % (
        int(hexv[1:3], 16), int(hexv[3:5], 16), int(hexv[5:7], 16)),
        11, "regular", INK4, "ra")

    # the last colours, and the two things you do with one
    sw = recent or ["#2E2A26", "#6B4A32", "#B0533A", "#C9A227", "#3E7A56",
                    "#2F5F7A", "#4A4468", "#8C8577"]
    swy = ry + 40
    for i, col in enumerate(sw):
        c.rect(x + 16 + i * 30, swy, 24, 24, fill=col, outline="#141414", width=1)
        if col == hexv:
            c.rect(x + 14 + i * 30, swy - 2, 28, 28, outline=INK1, width=1.2)
    c.line(x + 16, swy + 38, x + w - 16, swy + 38, HAIR, 1)
    c.text(x + 16, swy + 48, "Add to palette", 11.5, "medium", INK2)
    c.text(x + w - 16, swy + 48, "Sample from canvas", 11.5, "regular", INK3, "ra")
    return dict(x=x, y=y, w=w, h=h, cx=cx, cy=cy, r_out=r_out, r_in=r_in, sq=sq)


def nav_strip(c, frame, total, col, top=TOPBAR):
    """Four arrows and a way into the rest: frames up and down, columns left and right,
    close to the thumb that is already resting on the sheet."""
    x0 = W - RIGHT_W
    c.rect(x0, top, RIGHT_W, H - top, fill=SHELL)
    c.line(x0 + 0.5, top, x0 + 0.5, H, HAIR, 1)
    cx = x0 + RIGHT_W / 2

    def plate(y, h=40):
        c.rect(x0 + 6, y, RIGHT_W - 12, h, fill="#282828", outline=HAIR,
               width=1, radius=3)

    plate(top + 14)
    _arrow(c, cx, top + 34, 6, "u", INK2)
    c.text(cx, top + 62, str(frame), 15, "semibold", INK1, "ma")
    plate(top + 84)
    _arrow(c, cx, top + 104, 6, "d", INK2)
    c.line(x0 + 12, top + 138, W - 12, top + 138, HAIR, 1)
    plate(top + 150)
    _arrow(c, cx, top + 170, 6, "l", INK2)
    c.text(cx, top + 198, col, 13, "medium", INK2, "ma")
    plate(top + 220)
    _arrow(c, cx, top + 240, 6, "r", INK2)
    c.line(x0 + 12, top + 274, W - 12, top + 274, HAIR, 1)
    plate(top + 288)
    for i in range(3):
        c.ellipse(cx - 7 + i * 7, top + 308, 1.7, fill=INK2)
    c.text(cx, top + 334, "more", 10, "regular", INK4, "ma")


def transport(c, y, frame, total, fps=12, step="on twos", right_label=None,
              x0=0, x1=W - RIGHT_W, big=False):
    c.line(x0, y + 0.5, x1, y + 0.5, HAIR, 1)
    glyph(c, "prev", x0 + 24, y + 17, 18, INK2, 1.5)
    glyph(c, "play", x0 + 62, y + 16, 19, INK1, 1.5)
    glyph(c, "next", x0 + 100, y + 17, 18, INK2, 1.5)
    c.text(x0 + 140, y + 14, str(frame), 16, "semibold", INK1)
    c.text(x0 + 140 + c.tw(str(frame), 16, "semibold") + 4, y + 19,
           f"/ {total}", 11.5, "regular", INK3)
    c.text(x0 + 216, y + 18, f"{fps} fps", 11.5, "regular", INK3)
    c.text(x0 + 274, y + 18, step, 11.5, "regular", INK3)
    if right_label:
        c.text(x1 - 22, y + 18, right_label, 11.5, "regular", INK4, "ra")
