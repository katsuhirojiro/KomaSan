"""Koma-San — third study, the instrument kit.

One appearance: a warm graphite board, a paper page, bone ink, and a single oxide
red for what is happening *now* — a gauge under a finger, the playhead, the rule
under the chosen workspace.

Nothing is a card. Hierarchy comes from hairlines, spacing and type size; the only
filled shapes are the page, the paper sheet, the knob, the swatch, and the one
button in the project dialog.
"""

from __future__ import annotations

import math
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONTS = os.path.join(ROOT, "src", "ui", "assets", "fonts")
OUT = os.path.join(ROOT, "docs", "design", "mockups", "v3")

S = 1.25
W, H = 1536, 960
TOP = 54
RAILW = 126
STATUS = 26

BOARD = "#282521"
BOARD2 = "#312E28"
WELL = "#1E1C18"
HAIR = "#3E392F"
HAIR2 = "#58503F"
INK1 = "#F3EFE4"
INK2 = "#D2CBB9"
INK3 = "#9C9480"
INK4 = "#6E6757"
PAPER = "#F7F4E9"
PAPER2 = "#EDE6D4"
ART = "#2A2721"
ART_MID = "#6C6659"
PENCIL = "#C0B8A4"
ACCENT = "#C4502F"


def font(weight: str, size: float) -> ImageFont.FreeTypeFont:
    name = {"regular": "Inter-Regular", "medium": "Inter-Medium",
            "semibold": "Inter-SemiBold", "bold": "Inter-Bold"}[weight]
    return ImageFont.truetype(os.path.join(FONTS, name + ".ttf"),
                              max(1, int(round(size * S))))


def serif(size: float) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
                              max(1, int(round(size * S))))


class C:
    """A logical-pixel canvas that writes at 1920 x 1200."""

    def __init__(self, w=W, h=H, bg=BOARD):
        self.w, self.h = w, h
        self.img = Image.new("RGB", (round(w * S), round(h * S)), bg)
        self.d = ImageDraw.Draw(self.img)
        # a translucent layer, composited at save: washes and shadows go here
        self.ov = Image.new("RGBA", self.img.size, (0, 0, 0, 0))
        self.od = ImageDraw.Draw(self.ov)

    # --- geometry ---------------------------------------------------------
    def rect(self, x, y, w, h, fill=None, outline=None, width=1, radius=0):
        box = [x * S, y * S, (x + w) * S, (y + h) * S]
        if radius:
            self.d.rounded_rectangle(box, radius=radius * S, fill=fill,
                                     outline=outline, width=max(1, round(width * S)))
        else:
            self.d.rectangle(box, fill=fill, outline=outline,
                             width=max(1, round(width * S)))

    def line(self, x0, y0, x1, y1, color, w=1):
        self.d.line([x0 * S, y0 * S, x1 * S, y1 * S], fill=color,
                    width=max(1, round(w * S)))

    def poly(self, pts, fill=None, outline=None, w=1):
        self.d.polygon([(x * S, y * S) for x, y in pts], fill=fill, outline=outline,
                       width=max(1, round(w * S)))

    def ellipse(self, cx, cy, r, fill=None, outline=None, w=1):
        box = [(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S]
        self.d.ellipse(box, fill=fill, outline=outline, width=max(1, round(w * S)))

    def oval(self, cx, cy, rx, ry, fill=None, outline=None, w=1):
        box = [(cx - rx) * S, (cy - ry) * S, (cx + rx) * S, (cy + ry) * S]
        self.d.ellipse(box, fill=fill, outline=outline, width=max(1, round(w * S)))

    def dot(self, cx, cy, r, color):
        self.ellipse(cx, cy, r, fill=color)

    def clipped(self, x, y, w, h, fn, bg=BOARD):
        pw, ph = max(1, round(w * S)), max(1, round(h * S))
        patch = Image.new("RGB", (pw, ph), bg)
        sub = C.__new__(C)
        sub.w, sub.h = w, h
        sub.img = patch
        sub.d = ImageDraw.Draw(patch)
        sub.ov = Image.new("RGBA", patch.size, (0, 0, 0, 0))
        sub.od = ImageDraw.Draw(sub.ov)
        fn(sub)
        self.img.paste(
            Image.alpha_composite(patch.convert("RGBA"), sub.ov).convert("RGB"),
            (round(x * S), round(y * S)))

    def paste(self, x, y, img):
        self.img.paste(img, (round(x * S), round(y * S)))

    # --- type -------------------------------------------------------------
    def text(self, x, y, s, size=11, weight="regular", color=INK1, anchor="la"):
        self.d.text((x * S, y * S), s, font=font(weight, size), fill=color, anchor=anchor)
        return self.tw(s, size, weight)

    def tw(self, s, size=11, weight="regular"):
        return self.d.textlength(s, font=font(weight, size)) / S

    def caps(self, x, y, s, size=8.2, color=INK3, track=1.4, weight="medium",
             anchor="l"):
        f = font(weight, size)
        widths = [self.d.textlength(ch, font=f) / S for ch in s]
        total = sum(widths) + track * max(0, len(s) - 1)
        if anchor == "r":
            x -= total
        elif anchor == "c":
            x -= total / 2
        cx = x
        for ch, cw in zip(s, widths):
            self.d.text((cx * S, y * S), ch, font=f, fill=color, anchor="la")
            cx += cw + track
        return total

    def caps_w(self, s, size=8.2, track=1.4, weight="medium"):
        f = font(weight, size)
        return sum(self.d.textlength(ch, font=f) / S for ch in s) + track * max(0, len(s) - 1)

    # --- translucent paint ------------------------------------------------
    def wash(self, pts, color, alpha=90):
        self.od.polygon([(x * S, y * S) for x, y in pts], fill=color + (alpha,))

    def damp(self, cx, cy, r, color, alpha=70):
        self.od.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S],
                        fill=color + (alpha,))

    def save(self, name):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, name)
        out = Image.alpha_composite(self.img.convert("RGBA"), self.ov).convert("RGB")
        out.save(path)
        return path


# --- icons ---------------------------------------------------------------
# One 20-unit grid, 1.4 px open strokes. Every glyph is a single recognisable
# object: a nib, a tip, a wedge, a stack. No filled silhouettes except where a
# direction or a selection needs one.

def glyph(c: C, kind, x, y, s, color, sw=1.4):
    k = s / 20.0

    def L(x0, y0, x1, y1):
        c.line(x + x0 * k, y + y0 * k, x + x1 * k, y + y1 * k, color, sw)

    def P(x0, y0):
        return (x + x0 * k, y + y0 * k)

    def A(cx, cy, rr, a0, a1):
        box = [(x + (cx - rr) * k) * S, (y + (cy - rr) * k) * S,
               (x + (cx + rr) * k) * S, (y + (cy + rr) * k) * S]
        c.d.arc(box, a0, a1, fill=color, width=max(1, round(sw * S)))

    def D(cx, cy, rr):
        c.dot(x + cx * k, y + cy * k, rr * k, color)

    if kind == "brush":                     # a loaded round brush
        c.poly([P(6.6, 3.0), P(13.4, 3.0), P(14.6, 8.6), P(5.4, 8.6)], fill=color)
        c.poly([P(5.4, 9.6), P(14.6, 9.6), P(10.6, 17.6), P(9.4, 17.6)],
               fill=color)
        c.rect(x + 6.2 * k, y + 6.0 * k, 7.6 * k, 1.1 * k, fill=BOARD)
    elif kind == "pen":                     # ink pen: a nib, solid
        c.poly([P(10, 2.2), P(14.8, 9.6), P(10, 16.0), P(5.2, 9.6)], fill=color)
        c.rect(x + 9.5 * k, y + 6.0 * k, 1.0 * k, 10.0 * k, fill=BOARD)
        c.dot(x + 10 * k, y + 8.4 * k, 1.3 * k, BOARD)
    elif kind == "pencil":                  # a pencil, sharpened
        c.poly([P(3.2, 16.8), P(5.4, 11.6), P(12.6, 4.2), P(15.8, 7.4),
                P(8.4, 14.8)], fill=color)
        c.poly([P(3.2, 16.8), P(5.4, 11.6), P(8.0, 14.2)], fill=color)
        c.rect(x + 12.0 * k, y + 3.6 * k, 2.2 * k, 1.0 * k, fill=BOARD)
    elif kind == "marker":                  # a chisel marker
        c.poly([P(3.6, 15.4), P(9.2, 4.6), P(13.4, 6.8), P(7.8, 17.4)], fill=color)
        c.poly([P(13.4, 6.8), P(16.8, 8.6), P(13.0, 15.6), P(9.6, 13.8)],
               fill=color)
    elif kind == "eraser":                  # a rubber, with its cut
        c.poly([P(2.8, 12.4), P(8.8, 5.6), P(16.8, 12.2), P(12.4, 17.4),
                P(5.4, 17.4)], fill=color)
        c.line(x + 8.8 * k, y + 5.6 * k, x + 12.4 * k, y + 9.2 * k, BOARD, 1.2)
        c.line(x + 6.0 * k, y + 9.4 * k, x + 10.0 * k, y + 13.2 * k, BOARD, 1.0)
    elif kind == "lasso":
        A(10, 7.6, 5.6, 290, 250)
        L(6.4, 12.6, 6.4, 16.4)
        L(6.4, 16.4, 9.6, 16.4)
    elif kind == "transform":
        L(4.6, 4.6, 15.4, 4.6); L(4.6, 15.4, 15.4, 15.4)
        L(4.6, 4.6, 4.6, 15.4); L(15.4, 4.6, 15.4, 15.4)
        for px_, py_ in ((4.6, 4.6), (15.4, 4.6), (4.6, 15.4), (15.4, 15.4)):
            c.rect(x + (px_ - 1.7) * k, y + (py_ - 1.7) * k, 3.4 * k, 3.4 * k,
                   fill=BOARD, outline=color, width=0.9)
    elif kind == "text":
        L(4.2, 5.2, 15.8, 5.2)
        L(10, 5.2, 10, 15.4)
        L(7.2, 15.4, 12.8, 15.4)
    elif kind == "line":
        L(4.2, 15.6, 15.4, 5.0)
        c.rect(x + 3.2 * k, y + 14.6 * k, 2 * k, 2 * k, fill=color)
    elif kind == "curve":
        L(4.0, 15.6, 6.8, 6.4)
        c.poly([P(6.8, 6.4), P(13.2, 13.6)], outline=None, fill=None)
        L(6.8, 6.4, 13.2, 13.6)
        L(13.2, 13.6, 16.0, 4.4)
        c.rect(x + 5.8 * k, y + 5.4 * k, 2 * k, 2 * k, fill=color)
        c.rect(x + 12.2 * k, y + 12.6 * k, 2 * k, 2 * k, fill=color)
    elif kind == "layers":
        c.poly([P(10, 2.6), P(17.4, 6.4), P(10, 10.2), P(2.6, 6.4)], fill=color)
        c.poly([P(3.6, 10.0), P(10, 13.4), P(16.4, 10.0), P(16.4, 11.4),
                P(10, 14.8), P(3.6, 11.4)], fill=color)
        c.poly([P(3.6, 13.4), P(10, 16.8), P(16.4, 13.4), P(16.4, 14.8),
                P(10, 18.2), P(3.6, 14.8)], fill=color)
    elif kind == "colour":
        c.ellipse(x + 10 * k, y + 10 * k, 6.9 * k, outline=color, w=sw)
        c.poly([P(10, 3.4), P(16.6, 10), P(10, 16.6)], fill=color)
    elif kind == "sliders":
        L(3, 5.6, 17, 5.6); L(3, 10.4, 17, 10.4); L(3, 15.2, 17, 15.2)
        c.rect(x + 4.4 * k, y + 3.4 * k, 3.0 * k, 4.4 * k, fill=color)
        c.rect(x + 11.4 * k, y + 8.2 * k, 3.0 * k, 4.4 * k, fill=color)
        c.rect(x + 7.4 * k, y + 13.0 * k, 3.0 * k, 4.4 * k, fill=color)
    elif kind == "undo":
        A(10.4, 10.8, 6.2, 200, 15)
        c.poly([P(4.2, 5.4), P(4.2, 11.0), P(9.8, 9.0)], fill=color)
    elif kind == "redo":
        A(9.6, 10.8, 6.2, 165, 340)
        c.poly([P(15.8, 5.4), P(15.8, 11.0), P(10.2, 9.0)], fill=color)
    elif kind == "share":
        L(10, 3.2, 10, 12)
        c.poly([P(6.4, 6.6), P(10, 3.0), P(13.6, 6.6)], fill=color)
        L(4.4, 11.4, 4.4, 16.8); L(4.4, 16.8, 15.6, 16.8); L(15.6, 16.8, 15.6, 11.4)
    elif kind == "plus":
        L(10, 4.2, 10, 15.8); L(4.2, 10, 15.8, 10)
    elif kind == "minus":
        L(4.2, 10, 15.8, 10)
    elif kind == "chevron":
        L(8.0, 4.4, 13.4, 10); L(13.4, 10, 8.0, 15.6)
    elif kind == "chevron_d":
        L(4.4, 8.0, 10, 13.4); L(10, 13.4, 15.6, 8.0)
    elif kind == "play":
        c.poly([P(6.0, 3.4), P(16.2, 10), P(6.0, 16.6)], fill=color)
    elif kind == "pause":
        c.rect(x + 6.0 * k, y + 4.0 * k, 2.6 * k, 12 * k, fill=color)
        c.rect(x + 11.6 * k, y + 4.0 * k, 2.6 * k, 12 * k, fill=color)
    elif kind == "prev":
        c.poly([P(15.2, 3.6), P(6.2, 10), P(15.2, 16.4)], fill=color)
        L(4.6, 4.0, 4.6, 16.0)
    elif kind == "next":
        c.poly([P(4.8, 3.6), P(13.8, 10), P(4.8, 16.4)], fill=color)
        L(15.4, 4.0, 15.4, 16.0)
    elif kind == "sheet":
        L(3.4, 4.0, 16.6, 4.0); L(3.4, 4.0, 3.4, 16.6)
        L(16.6, 4.0, 16.6, 16.6); L(3.4, 16.6, 16.6, 16.6)
        L(3.4, 8.6, 16.6, 8.6); L(3.4, 12.8, 16.6, 12.8)
        L(7.4, 4.0, 7.4, 16.6); L(12.6, 4.0, 12.6, 16.6)
    elif kind == "frame":
        L(4.6, 4.6, 15.4, 4.6); L(4.6, 15.4, 15.4, 15.4)
        L(4.6, 4.6, 4.6, 15.4); L(15.4, 4.6, 15.4, 15.4)
        L(7.4, 7.6, 12.6, 7.6); L(7.4, 7.6, 7.4, 12.4)
    elif kind == "hand":
        L(6.4, 11.6, 6.4, 7.0); L(9.4, 10.6, 9.4, 4.4)
        L(12.4, 10.8, 12.4, 6.2); L(15.4, 12.4, 15.4, 9.0)
        L(6.4, 11.6, 6.4, 14.0); L(12.4, 10.8, 12.4, 14.0)
        A(11.0, 13.4, 4.4, 15, 165)
    elif kind == "zoom":
        A(9.0, 9.0, 5.2, 0, 359); L(12.8, 12.8, 16.8, 16.8)
    elif kind == "eye":
        A(10, 10, 7.2, 200, 340); A(10, 10, 7.2, 20, 160)
        D(10, 10, 1.5)
    elif kind == "dots":
        for i in range(3):
            D(5.0 + i * 5.0, 10, 1.25)
    elif kind == "check":
        L(4.4, 10.6, 8.6, 15.0); L(8.6, 15.0, 16.0, 5.4)
    elif kind == "close":
        L(5.0, 5.0, 15.0, 15.0); L(15.0, 5.0, 5.0, 15.0)
    elif kind == "camera":
        L(3.4, 6.0, 3.4, 3.4); L(3.4, 3.4, 6.0, 3.4)
        L(14.0, 3.4, 16.6, 3.4); L(16.6, 3.4, 16.6, 6.0)
        L(3.4, 14.0, 3.4, 16.6); L(3.4, 16.6, 6.0, 16.6)
        L(14.0, 16.6, 16.6, 16.6); L(16.6, 14.0, 16.6, 16.6)
        D(10, 10, 1.6)
    else:
        raise ValueError(kind)


# --- line work ---------------------------------------------------------------

def catmull(pts, steps=18):
    p = [pts[0]] + list(pts) + [pts[-1]]
    out = []
    for i in range(len(p) - 3):
        p0, p1, p2, p3 = p[i], p[i + 1], p[i + 2], p[i + 3]
        for j in range(steps):
            t = j / steps
            t2, t3 = t * t, t * t * t
            out.append((0.5 * ((2 * p1[0]) + (-p0[0] + p2[0]) * t +
                              (2 * p0[0] - 5 * p1[0] + 4 * p2[0] - p3[0]) * t2 +
                              (-p0[0] + 3 * p1[0] - 3 * p2[0] + p3[0]) * t3),
                        0.5 * ((2 * p1[1]) + (-p0[1] + p2[1]) * t +
                              (2 * p0[1] - 5 * p1[1] + 4 * p2[1] - p3[1]) * t2 +
                              (-p0[1] + 3 * p1[1] - 3 * p2[1] + p3[1]) * t3)))
    out.append(pts[-1])
    return out


def taper(pts, wmax, wmin=0.0, ease=0.55, step=0.45):
    """Sample a path by arc length, so a stroke is a stroke and not a bead chain."""
    spine = catmull(pts, 16)
    segs, total = [], 0.0
    for i in range(len(spine) - 1):
        d = math.dist(spine[i], spine[i + 1])
        if d > 0:
            segs.append((spine[i], spine[i + 1], d))
            total += d
    out, acc = [], 0.0
    for a_, b_, d in segs:
        n = max(1, int(d / step))
        for k in range(n):
            t = (acc + d * k / n) / max(1e-6, total)
            x = a_[0] + (b_[0] - a_[0]) * k / n
            y = a_[1] + (b_[1] - a_[1]) * k / n
            w = wmin + (wmax - wmin) * (math.sin(math.pi * min(1.0, t ** ease)) ** 0.7)
            out.append((x, y, max(0.3, w)))
        acc += d
    return out


def ink_stroke(c: C, pts, wmax=6.0, wmin=0.8, color=ART, ease=0.55):
    for x, y, w in taper(pts, wmax, wmin, ease):
        c.dot(x, y, w / 2, color)


def pencil_stroke(c: C, pts, wmax=2.6, wmin=0.5, color=PENCIL, ease=0.6, jitter=0.45):
    for i, (x, y, w) in enumerate(taper(pts, wmax, wmin, ease)):
        c.dot(x + math.sin(i * 2.7) * jitter, y + math.cos(i * 1.9) * jitter,
              max(0.22, w / 2), color)


def spray_stroke(c: C, pts, radius=4.0, color=ART):
    for i, (x, y, w) in enumerate(taper(catmull(pts, 12), radius * 2, radius, 0.9)):
        for k in range(3):
            a = (i * 1.7 + k * 2.1)
            rr = radius * (0.25 + 0.75 * ((i * 7 + k * 13) % 10) / 10.0)
            c.dot(x + math.cos(a) * rr, y + math.sin(a) * rr, 0.3, color)


def hatch_rect(c: C, x, y, w, h, n=20, slope=1.0, color=ART, sw=0.8):
    for i in range(n):
        t = i / max(1, n - 1)
        x0 = x + w * t
        c.line(x0, y + h, x0 + h * slope, y, color, sw)


def hatch_ellipse(c: C, cx, cy, rx, ry, n=26, slope=0.55, color=ART, sw=0.7,
                  vertical=False):
    """Hatch a region bounded by an ellipse: every line is clipped to the chord."""
    for i in range(n):
        t = (i + 0.5) / n
        u = (t * 2 - 1)
        chord = math.sqrt(max(0.0, 1 - u * u))
        if vertical:
            x = cx + rx * chord
            y = cy + ry * u
            hh = ry * chord
            c.line(x - hh * slope, y, x + hh * slope, y, color, sw)
        else:
            x0 = cx - rx * chord
            y0 = cy + ry * u
            c.line(x0, y0, x0 + 2 * rx * chord, y0, color, sw)


def ruled_slider(c: C, x, y, w, value, live=False, track=HAIR2):
    col = ACCENT if live else INK2
    c.line(x, y, x + w, y, track, 1)
    c.line(x, y, x + w * value, y, col, 1.2)
    kx = x + w * value
    if live:
        c.rect(kx - 2.5, y - 5, 5, 10, fill=ACCENT)
    else:
        c.rect(kx - 1.1, y - 4.5, 2.2, 9, fill=INK1)


# --- the shell --------------------------------------------------------------

MENUS = ["File", "Edit", "View", "Brush", "Layer", "Frame"]


def topbar(c: C, workspace="Illustration", title="rooftop-chase.koma", swatch=ART_MID,
           note=None):
    c.line(0, TOP - 0.5, W, TOP - 0.5, HAIR, 1)
    x = 20
    for m in MENUS:
        tw = c.text(x, 12, m, 11.5, "regular", INK2)
        x += tw + 16

    # the workspace switch: three words, the chosen one carried by a red rule
    ws = ("Illustration", "Storyboard", "Animate")
    widths = [c.tw(n, 10) for n in ws]
    total = sum(widths) + 24 * (len(ws) - 1)
    sx = (W - RAILW) / 2 - total / 2
    for i, name in enumerate(ws):
        active = name == workspace
        c.text(sx, 33, name, 10, "semibold" if active else "regular",
               INK1 if active else INK4)
        if active:
            c.line(sx, 47.5, sx + widths[i], 47.5, ACCENT, 1.4)
        sx += widths[i] + 24

    right = W - 20
    c.ellipse(right - 8, TOP / 2, 8, fill=swatch, outline=HAIR2, w=1)
    right -= 32
    glyph(c, "share", right - 18, (TOP - 18) / 2, 18, INK3, 1.35)
    right -= 34
    glyph(c, "redo", right - 18, (TOP - 18) / 2, 18, INK3, 1.35)
    right -= 26
    glyph(c, "undo", right - 18, (TOP - 18) / 2, 18, INK2, 1.35)
    right -= 36
    c.line(right + 9, 15, right + 9, 39, HAIR, 1)
    right -= 11
    if note:
        nw = c.caps_w(note.upper(), 8, 1.25)
        c.caps(right, 22, note.upper(), 8, INK4, 1.25, "medium", "r")
        right -= nw + 16
    c.caps(right, 22, title.upper(), 8, INK3, 1.25, "medium", "r")


def gauge(c: C, x, y, w, value, number, unit, label, held=False, h=104,
          lo="", hi=""):
    """A vertical gauge: value, name, a ruled track and a knob."""
    col = ACCENT if held else INK1
    c.text(x - 1, y - 2, number, 20, "semibold", col)
    nw = c.tw(number, 20, "semibold")
    c.text(x + nw + 3.5, y + 8.5, unit, 9.5, "medium", INK3)
    c.caps(x - 1, y + 27, label, 7.3, INK2 if held else INK3, 1.35)
    top = y + 46
    c.line(x + 0.5, top, x + 0.5, top + h, HAIR2, 1)
    for i in range(9):
        ty = top + h * (i / 8)
        c.line(x + 0.5, ty, x + (10 if i in (0, 4, 8) else 6), ty,
               HAIR2 if i in (0, 4, 8) else "#4A4437", 1)
    if hi:
        c.caps(x + 15, top - 4.5, hi, 6.4, INK4, 1.0)
    if lo:
        c.caps(x + 15, top + h - 3.0, lo, 6.4, INK4, 1.0)
    ky = top + h * (1 - value)
    c.line(x + 0.5, ky, x + 0.5, top + h, col if held else INK3, 2.4)
    if held:
        c.rect(x - 11, ky - 3.5, 23, 7, fill=ACCENT)
    else:
        c.rect(x - 8.5, ky - 3, 18, 6, fill=INK1)
        c.rect(x - 8.5, ky - 3, 18, 6, outline=HAIR2, width=0.5)
    return ky


def rail(c: "C", tools, active, size_px=120, size_max=256, op=0.86, held=None,
         size_label=None, bottom=(), x0=W - RAILW):
    """The side interface: tools, opacity over size, then layer access."""
    c.line(x0 + 0.5, TOP, x0 + 0.5, H - STATUS + 0.5, HAIR, 1)
    cell = 42
    y = TOP + 18
    for name, kind in tools:
        on = name == active
        if on:
            c.rect(x0 + 3, y + 10, 2.2, 22, fill=ACCENT)
        glyph(c, kind, x0 + 20, y, 21, INK1 if on else INK3, 1.4)
        y += cell

    gx = x0 + 30
    gy = H - STATUS - 40 - 3 * 40 - 2 * 180
    c.line(x0 + 10, gy - 12, W - 10, gy - 12, HAIR, 1)
    op_ky = gauge(c, gx, gy, RAILW - 46, op, f"{round(op*100)}", "%", "OPACITY",
                  held == "opacity", 104)
    gy2 = gy + 180
    c.line(x0 + 10, gy2 - 22, W - 10, gy2 - 22, HAIR, 1)
    size_ky = gauge(c, gx, gy2, RAILW - 46, min(1.0, size_px / size_max),
                    str(size_px), "px", size_label or "SIZE", held == "size", 104)

    if bottom:
        bx = x0 + 52
        for i, (kind, label, badge) in enumerate(bottom):
            yy = H - STATUS - 40 - i * 40
            glyph(c, kind, x0 + 20, yy, 21, INK3, 1.4)
            if label:
                c.caps(x0 + 51, yy + 7, label.upper(), 7.2, INK4, 1.1)
    return op_ky, size_ky


def status(c: C, left, right_items):
    y = H - STATUS
    c.line(0, y + 0.5, W, y + 0.5, HAIR, 1)
    c.caps(20, y + 8, left.upper(), 7.8, INK4, 1.2)
    x = W - 20
    for s in reversed(right_items):
        w = c.caps_w(s.upper(), 7.8, 1.2)
        c.caps(x - w, y + 8, s.upper(), 7.8, INK4, 1.2)
        x -= w + 20


def chip(c: C, x, y, w, h, label, value, unit="", note=None):
    """The readout that appears while a gauge is under a finger."""
    c.rect(x, y, w, h, fill=PAPER)
    c.caps(x + 14, y + 11, label, 7.2, "#8B8370", 1.3)
    base = y + 48
    c.d.text(((x + 13) * S, base * S), value, font=font("semibold", 25),
             fill=ART, anchor="ls")
    vw = c.tw(value, 25, "semibold")
    c.d.text(((x + 16 + vw) * S, base * S), unit, font=font("medium", 10),
             fill="#6B6455", anchor="ls")
    if note:
        c.line(x + 14, y + h - 19, x + w - 14, y + h - 19, "#DAD2BC", 1)
        c.caps(x + 14, y + h - 15, note, 6.8, "#8B8370", 1.15)


def panel(c: C, x, y, w, h, title=None, note=None, edge=HAIR):
    c.line(x + 0.5, y, x + 0.5, y + h, edge, 1)
    if title:
        c.caps(x + 20, y + 20, title.upper(), 7.8, INK3, 1.4)
        if note:
            c.caps(x + w - 20, y + 20, note.upper(), 7.8, INK4, 1.2, "medium", "r")
        c.line(x + 20, y + 38, x + w - 20, y + 38, HAIR, 1)


# --- paper -------------------------------------------------------------------

def page(c: C, x, y, w, h):
    c.rect(x, y, w, h, fill=PAPER)
    return x, y, w, h


def paper_clip(c: C, x, y, w, h, fn):
    pw, ph = max(1, round(w * S)), max(1, round(h * S))
    patch = Image.new("RGB", (pw, ph), PAPER)
    sub = C.__new__(C)
    sub.w, sub.h = w, h
    sub.img = patch
    sub.d = ImageDraw.Draw(patch)
    sub.ov = Image.new("RGBA", patch.size, (0, 0, 0, 0))
    sub.od = ImageDraw.Draw(sub.ov)
    fn(sub)
    c.img.paste(Image.alpha_composite(patch.convert("RGBA"), sub.ov).convert("RGB"),
                (round(x * S), round(y * S)))


def ink_paste(c: C, x, y, w, h, path, color=(43, 40, 34), crop=None, gain=1.7,
              lo=246.0, alpha=1.0):
    """Put ink on paper: luminance becomes alpha, so the artwork has no border."""
    im = Image.open(path).convert("L")
    if crop:
        im = im.crop(crop)
    im = im.resize((max(1, round(w * S)), max(1, round(h * S))), Image.LANCZOS)
    a = im.point(lambda v: max(0, min(255, int((lo - v) * gain * alpha))))
    ink = Image.new("RGB", im.size, color)
    px, py = round(x * S), round(y * S)
    region = c.img.crop((px, py, px + im.size[0], py + im.size[1]))
    c.img.paste(Image.composite(ink, region, a), (px, py))
