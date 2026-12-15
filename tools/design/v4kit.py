"""Koma-San — fourth study, the working kit.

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

OUT = os.path.join(ROOT, "docs", "design", "mockups", "v4")
ART_DIR = os.path.join(OUT, "art")

W, H = 1536, 960
TOPBAR = 46
COLW = 112              # the instrument column
PAPER_X1 = W - COLW - 14
GUTTER = 14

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


def topbar(c, workspace="Illustration", title="rooftop-chase", zoom="74 %",
           note=None):
    c.rect(0, 0, W, TOPBAR, fill=SHELL)
    c.line(0, TOPBAR - 0.5, W, TOPBAR - 0.5, HAIR, 1)
    x = 18
    for m in MENUS:
        ti = c.text(x, 15, m, 12.5, "regular", INK2)
        x += ti + 18
    c.line(x + 2, 15, x + 2, 31, HAIR, 1)
    c.text(x + 16, 15, title, 12.5, "regular", INK3)
    c.text(x + 16 + c.tw(title, 12.5), 15, " · page 1 of 8", 12.5, "regular", INK4)

    ws = ("Illustration", "Storyboard", "Animate")
    widths = [c.tw(n, 12.5, "semibold" if n == workspace else "regular") for n in ws]
    total = sum(widths) + 26 * (len(ws) - 1)
    sx = (W - COLW) / 2 - total / 2
    for i, name in enumerate(ws):
        on = name == workspace
        c.text(sx, 15, name, 12.5, "semibold" if on else "regular",
               INK1 if on else INK4)
        if on:
            c.line(sx, 37, sx + widths[i], 37, INK1, 1.6)
        sx += widths[i] + 26

    right = W - 22
    c.text(right, 16, zoom, 11.5, "regular", INK4, "ra")
    right -= 44
    glyph(c, "share", right - 18, 14, 18, INK3, 1.4)
    right -= 34
    glyph(c, "redo", right - 18, 14, 18, INK3, 1.4)
    right -= 26
    glyph(c, "undo", right - 18, 14, 18, INK2, 1.4)
    right -= 40
    c.line(right, 15, right, 31, HAIR, 1)
    right -= 14
    if note:
        nw = c.tw(note, 11.5)
        c.text(right, 16, note, 11.5, "regular", INK4, "ra")
        right -= nw + 16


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


def column(c, tools=TOOLS_ILLUS, active="Ink brush", size_num="120", size_val=0.47,
           size_unit="px", op_num="86", op_val=0.86, held=None, layers=("6", None),
           colour=ART, label_size="Size", label_op="Opacity", top=TOPBAR,
           brush=("Wash", "Bristle")):
    """One surface, divided by hairlines: draw, then size and opacity, then the page."""
    x0 = W - COLW
    c.rect(x0, top, COLW, H - top, fill=SHELL2)
    c.line(x0 + 0.5, top, x0 + 0.5, H, HAIR, 1)

    y = top + 14
    for i, (name, kind) in enumerate(tools):
        on = name == active
        if i == 4:
            c.line(x0 + 18, y + 3, W - 18, y + 3, HAIR, 1)
            y += 12
        if on:
            c.rect(x0 + 6, y + 3, COLW - 12, 38, fill="#313131")
            c.rect(x0, y + 6, 2.6, 32, fill=CLAY)
        glyph(c, kind, x0 + 22, y + 8, 21, INK1 if on else INK3, 1.5)
        y += 44

    c.rect(x0 + 1, 344, COLW - 1, 450, fill=WELL)
    c.line(x0 + 18, 344, W - 18, 344, HAIR, 1)
    c.line(x0 + 18, 794, W - 18, 794, HAIR, 1)
    gy = 372
    gw = COLW - 44
    gauge(c, x0 + 22, gy, gw, size_val, size_num, size_unit, label_size,
          held == "size")
    gy += 216
    c.line(x0 + 18, gy - 12, W - 18, gy - 12, HAIR, 1)
    gauge(c, x0 + 22, gy + 18, gw, op_val, op_num, "%", label_op, held == "opacity")

    # the brush, the page, the ink
    by = H - 152
    c.line(x0 + 18, by - 14, W - 18, by - 14, HAIR, 1)
    glyph(c, "brush", x0 + 22, by, 20, INK3, 1.4)
    c.text(x0 + 56, by + 1, brush[0], 12, "regular", INK1)
    c.text(x0 + 56, by + 19, brush[1], 10.5, "regular", INK4)
    glyph(c, "layers", x0 + 22, by + 50, 20, INK3, 1.4)
    c.text(x0 + 56, by + 52, "Layers", 12, "regular", INK2)
    c.text(x0 + 56, by + 70, layers[0] + " · page 1", 10.5, "regular", INK4)
    glyph(c, "colour", x0 + 22, by + 100, 20, INK3, 1.4)
    c.text(x0 + 56, by + 102, "Ink", 12, "regular", INK2)
    c.ellipse(x0 + 90, by + 110, 7, fill=colour, outline=HAIR2, w=1)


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


def footprint(c, x, y, r=60, colour=None):
    rgb = tuple(int((colour or CLAY)[i:i + 2], 16) for i in (1, 3, 5))
    c.od.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S],
                 outline=rgb + (140,), width=max(1, round(1.2 * S)))
    c.od.ellipse([(x - 1) * S, (y - 1) * S, (x + 1) * S, (y + 1) * S],
                 fill=rgb + (140,))


# --- the exposure sheet ------------------------------------------------------

ROW = 34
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
           col_shift=0):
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
            spine = cx + 17
            ink = blend(hue, WELL, 0.28)
            if length > 1:
                c.line(spine, top_c + 2, spine, bot_c - 2, ink, 1.8)
                for yy in (top_c + 2, bot_c - 2):
                    if top <= yy <= bottom:
                        c.line(spine - 4.5, yy, spine + 5.5, yy, ink, 1.6)
            if top < rows_top - 1:
                continue
            c.text(cx + 28, top + 8, num, 12.5, "medium", INK1)

    # --- the frame column ---------------------------------------------------
    c.rect(x0, rows_top, FRAME_W, bottom - rows_top, fill=SHELL2)
    c.line(x0 + FRAME_W, rows_top, x0 + FRAME_W, bottom, HAIR2, 1)
    for i in range(rows + 1):
        f = frame_top + i
        yy = rows_top + i * ROW
        if yy > bottom - 2:
            break
        if f > SRC_FRAMES:
            continue
        on = f == current
        col = INK1 if on else (INK2 if (f - 1) % 6 == 0 else INK4)
        c.text(x0 + 40, yy + 8, str(f), 11.5, "semibold" if on else "regular",
               col, "ra")
        if (f - 1) % 6 == 0:
            c.line(x0 + 4, yy, x0 + 9, yy, HAIR2, 1)

    # --- headers (frozen) ---------------------------------------------------
    c.rect(x0, y0, w, head1 + head2, fill=SHELL2)
    for letter, name, kind, hue, cx, cw in xs:
        c.rect(cx, y0, 4, head1, fill=hue)
        label = letter
        c.text(cx + 14, y0 + 8, label, 12.5, "semibold", INK1)
        c.text(cx + 14 + c.tw(label, 12.5, "semibold") + 8, y0 + 11, name,
               11, "regular", INK3)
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
        c.od.line([(x0 + FRAME_W, cy * S), (min(x_end, x0 + w) * S, cy * S)],
                  fill=(239, 237, 231, 110), width=max(1, round(1.5 * S)))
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
    col = blend(hue, WELL, 0.15)
    mid = (top + bottom) / 2
    n = int((bottom - top) / 1.6)
    for i in range(n):
        f = frame_top + i * 1.6 / ROW
        a = 0.0
        for s0, l, wmax in ((15.5, 7, 0.95), (23.5, 10, 0.5), (37.0, 6, 0.75)):
            if s0 - 0.4 <= f <= s0 + l + 0.4:
                ph = min(1.0, max(0.0, (f - s0) / l))
                a = max(a, wmax * math.sin(math.pi * ph) ** 0.45)
        if a < 0.05:
            continue
        wobble = 0.62 + 0.38 * abs(math.sin(i * 1.7) * math.cos(i * 0.43))
        half = (cw * 0.36) * a * wobble
        yy = top + i * 1.6
        c.line(cx + cw / 2 - half, yy, cx + cw / 2 + half, yy, col, 1.1)
        c.line(cx + cw / 2 - half * 0.45, yy, cx + cw / 2 + half * 0.45,
               yy - 0.4, blend(col, WELL, 0.35), 0.9)
    c.line(cx, mid, cx + cw, mid, HAIR, 1)


def transport(c, y, frame, total, fps=12, step="on twos", right_label=None,
              x0=0, x1=W - COLW, big=False):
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
