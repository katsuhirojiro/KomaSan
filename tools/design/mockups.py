"""Koma-San screen mockups, drawn from the design tokens.

These are complete screen compositions, not component sheets and not wireframes:
every screen is drawn at the Redmi Pad SE's landscape resolution (1920 x 1200) at
the interface scale the device reports, with the real chrome, the real panels and
artwork on the page so the question "does the canvas dominate?" can be answered by
measuring the image.

The drawing is done in logical units (1536 x 960, exactly 16:10) and scaled by 1.25
on the way out, so one number in this file is one number in `Theme.js` multiplied by
the interface scale - nothing is eyeballed.

Run:  python3 tools/design/mockups.py
Out:  docs/design/mockups/*.png
"""

from __future__ import annotations

import math
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONTS = os.path.join(ROOT, "src", "ui", "assets", "fonts")
OUT = os.path.join(ROOT, "docs", "design", "mockups")

# --- tokens: the same values as src/ui/qml/Theme.js --------------------------
G900 = "#0B0D10"
G850 = "#101318"
G800 = "#15181E"
G750 = "#1A1E25"
G700 = "#20252D"
G650 = "#262C35"
G600 = "#2E353F"
G550 = "#39414C"
LINE = "#2A313A"

INK100 = "#EDEFF3"
INK300 = "#B6BDC7"
INK500 = "#8A93A0"
INK700 = "#5E6673"

SLATE100 = "#AAC0DA"
SLATE300 = "#7E9AC0"
SLATE500 = "#5C7796"
SLATE700 = "#2B394A"

EMBER = "#C86A5E"
AMBER = "#C99A4E"
MOSS = "#7FA07F"

PAPER = "#FBFAF7"
PAPER_EDGE = "#3A4149"
INK_ON_PAPER = "#22262C"
PENCIL_ON_PAPER = "#C9C3B6"

# --- geometry ---------------------------------------------------------------
S = 1.25                 # interface scale: 1536 x 960 logical -> 1920 x 1200
W, H = 1536, 960         # logical, exactly 16:10
CHROME_H = 44
RAIL_W = 56
STATUS_H = 32
PANEL_W = 272
STUDIO_W = 344
SHEET_W = 660
FILM_H = 104


def font(weight: str, size: int) -> ImageFont.FreeTypeFont:
    name = {"regular": "Inter-Regular", "medium": "Inter-Medium",
            "semibold": "Inter-SemiBold", "bold": "Inter-Bold"}[weight]
    return ImageFont.truetype(os.path.join(FONTS, name + ".ttf"), max(1, int(round(size))))


class Canvas:
    def __init__(self, w=W, h=H, bg=G850):
        self.w, self.h = w, h
        self.img = Image.new("RGB", (round(w * S), round(h * S)), bg)
        self.d = ImageDraw.Draw(self.img)

    # -- primitives ---------------------------------------------------------
    def rect(self, x, y, w, h, fill=None, outline=None, radius=0, width=1):
        box = [x * S, y * S, (x + w) * S - 1, (y + h) * S - 1]
        lw = max(1, round(width * S))
        if radius:
            self.d.rounded_rectangle(box, radius=radius * S, fill=fill,
                                     outline=outline, width=lw)
        else:
            self.d.rectangle(box, fill=fill, outline=outline, width=lw)

    def hline(self, x, y, w, color=LINE, width=1):
        self.d.line([(x * S, y * S), ((x + w) * S - 1, y * S)], fill=color,
                    width=max(1, round(width * S)))

    def vline(self, x, y, h, color=LINE, width=1):
        self.d.line([(x * S, y * S), (x * S, (y + h) * S - 1)], fill=color,
                    width=max(1, round(width * S)))

    def line(self, pts, color=INK_ON_PAPER, width=1):
        self.d.line([(x * S, y * S) for x, y in pts], fill=color,
                    width=max(1, round(width * S)), joint="curve")

    def circle(self, cx, cy, r, fill=None, outline=None, width=1):
        self.d.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S],
                       fill=fill, outline=outline, width=max(1, round(width * S)))

    def disc(self, cx, cy, r, fill):
        self.d.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S], fill=fill)

    def arc(self, x, y, w, h, start, end, color=INK_ON_PAPER, width=1):
        self.d.arc([x * S, y * S, (x + w) * S, (y + h) * S], start, end, fill=color,
                   width=max(1, round(width * S)))

    def text(self, x, y, s, size=13, weight="regular", color=INK100, anchor="la",
             tracking=0):
        f = font(weight, size * S)
        if tracking:
            cx = x * S
            step = tracking * S
            total = sum(self.d.textlength(ch, font=f) + step for ch in s) - step
            if anchor[0] == "m":
                cx -= total / 2
            elif anchor[0] == "r":
                cx -= total
            for ch in s:
                self.d.text((cx, y * S), ch, font=f, fill=color, anchor="l" + anchor[1])
                cx += self.d.textlength(ch, font=f) + step
            return
        self.d.text((x * S, y * S), s, font=f, fill=color, anchor=anchor)

    def width_of(self, s, size=13, weight="regular", tracking=0):
        f = font(weight, size * S)
        w = self.d.textlength(s, font=f)
        if tracking:
            w += tracking * S * max(0, len(s) - 1)
        return w / S

    # -- icons: one 20 px grid, one weight ----------------------------------
    def icon(self, name, x, y, size=20, color=INK300, stroke=1.5):
        s = size
        p = s / 20.0
        w = max(1, round(stroke * p * S))
        d = self.d
        ox, oy = x * S, y * S

        def L(x1, y1, x2, y2):
            d.line([(ox + x1 * p * S, oy + y1 * p * S), (ox + x2 * p * S, oy + y2 * p * S)],
                   fill=color, width=w)

        def R(x1, y1, x2, y2, r=0):
            d.rounded_rectangle([ox + x1 * p * S, oy + y1 * p * S,
                                 ox + x2 * p * S, oy + y2 * p * S],
                                radius=r * p * S, outline=color, width=w)

        def E(x1, y1, x2, y2, fill=False):
            d.ellipse([ox + x1 * p * S, oy + y1 * p * S, ox + x2 * p * S, oy + y2 * p * S],
                      outline=None if fill else color, fill=color if fill else None,
                      width=w)

        def A(x1, y1, x2, y2, start, end):
            d.arc([ox + x1 * p * S, oy + y1 * p * S, ox + x2 * p * S, oy + y2 * p * S],
                  start, end, fill=color, width=w)

        if name == "brush":
            L(15, 3, 9, 10)
            L(9, 10, 5, 16)
            L(5, 16, 3, 17)
            L(9, 10, 11, 12)
        elif name == "pencil":
            L(4, 16, 14, 6)
            L(12, 4, 16, 8)
            L(4, 16, 7, 15)
            L(6, 12, 8, 14)
        elif name == "eraser":
            d.polygon([(ox + 4 * p * S, oy + 14 * p * S), (ox + 11 * p * S, oy + 4 * p * S),
                       (ox + 17 * p * S, oy + 9 * p * S), (ox + 10 * p * S, oy + 17 * p * S)],
                      outline=color, width=w)
            L(7, 11, 13, 15)
        elif name == "lasso":
            E(4, 4, 16, 13)
            L(9, 13, 9, 17)
        elif name == "select":
            d.rectangle([ox + 7 * p * S, oy + 7 * p * S, ox + 13 * p * S, oy + 13 * p * S],
                        outline=color, width=w)
            for (a, b) in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
                L(10 + a * 5, 10 + b * 5, 10 + a * 7.5, 10 + b * 5)
                L(10 + a * 5, 10 + b * 5, 10 + a * 5, 10 + b * 7.5)
        elif name == "shape":
            R(4, 5, 16, 15, r=1)
        elif name == "line":
            L(4, 16, 16, 4)
        elif name == "text":
            L(4, 5, 16, 5)
            L(10, 5, 10, 16)
            L(7, 16, 13, 16)
        elif name == "pan":
            L(10, 3, 10, 17)
            L(3, 10, 17, 10)
            L(10, 3, 8, 6)
            L(10, 3, 12, 6)
            L(10, 17, 8, 14)
            L(10, 17, 12, 14)
            L(3, 10, 6, 8)
            L(3, 10, 6, 12)
            L(17, 10, 14, 8)
            L(17, 10, 14, 12)
        elif name == "zoom":
            E(4, 4, 14, 14)
            L(13, 13, 17, 17)
        elif name == "fit":
            for (ax, ay, dx, dy) in ((5, 5, 1, 1), (15, 5, -1, 1), (5, 15, 1, -1), (15, 15, -1, -1)):
                L(ax, ay, ax + dx * 3, ay)
                L(ax, ay, ax, ay + dy * 3)
        elif name == "layers":
            d.polygon([(ox + 10 * p * S, oy + 3 * p * S), (ox + 17 * p * S, oy + 7 * p * S),
                       (ox + 10 * p * S, oy + 11 * p * S), (ox + 3 * p * S, oy + 7 * p * S)],
                      outline=color, width=w)
            L(3, 11, 10, 15)
            L(10, 15, 17, 11)
        elif name == "undo":
            A(4, 5, 16, 17, 200, 360)
            L(4, 6, 4, 11)
            L(4, 11, 9, 11)
        elif name == "redo":
            A(4, 5, 16, 17, 180, 340)
            L(16, 6, 16, 11)
            L(16, 11, 11, 11)
        elif name == "play":
            d.polygon([(ox + 6 * p * S, oy + 4 * p * S), (ox + 16 * p * S, oy + 10 * p * S),
                       (ox + 6 * p * S, oy + 16 * p * S)], fill=color)
        elif name == "pause":
            d.rectangle([ox + 6 * p * S, oy + 4 * p * S, ox + 8.5 * p * S, oy + 16 * p * S], fill=color)
            d.rectangle([ox + 11.5 * p * S, oy + 4 * p * S, ox + 14 * p * S, oy + 16 * p * S], fill=color)
        elif name == "plus":
            L(10, 4, 10, 16)
            L(4, 10, 16, 10)
        elif name == "minus":
            L(4, 10, 16, 10)
        elif name == "menu":
            for yy in (6, 10, 14):
                E(8.5, yy - 1, 11.5, yy + 1, fill=True)
        elif name == "grid":
            R(4, 4, 16, 16, r=1)
            L(10, 4, 10, 16)
            L(4, 10, 16, 10)
        elif name == "eye":
            A(3, 5, 17, 17, 180, 360)
            A(3, 3, 17, 15, 0, 180)
            E(8.5, 8, 11.5, 12, fill=True)
        elif name == "eye-off":
            A(3, 5, 17, 17, 180, 360)
            A(3, 3, 17, 15, 0, 180)
            L(4, 4, 16, 16)
        elif name == "lock":
            R(5, 9, 15, 17, r=1)
            A(7, 3, 13, 11, 180, 360)
        elif name == "gear":
            E(7, 7, 13, 13)
            E(6, 6, 14, 14)
            for ang in range(0, 360, 45):
                a = math.radians(ang)
                L(10 + 5 * math.cos(a), 10 + 5 * math.sin(a),
                  10 + 7.5 * math.cos(a), 10 + 7.5 * math.sin(a))
        elif name == "trash":
            L(4, 6, 16, 6)
            R(6, 6, 14, 17, r=1)
            L(8, 4, 12, 4)
            L(9, 9, 9, 14)
            L(11, 9, 11, 14)
        elif name == "copy":
            R(4, 4, 12, 12, r=1)
            R(8, 8, 16, 16, r=1)
        elif name == "check":
            L(4, 10, 8, 14)
            L(8, 14, 16, 5)
        elif name == "chevron-right":
            L(8, 5, 13, 10)
            L(13, 10, 8, 15)
        elif name == "chevron-left":
            L(12, 5, 7, 10)
            L(7, 10, 12, 15)
        elif name == "chevron-down":
            L(5, 8, 10, 13)
            L(10, 13, 15, 8)
        elif name == "frame":
            R(3, 5, 17, 15, r=1)
            L(3, 9, 17, 9)
        elif name == "onion":
            E(3, 5, 12, 15)
            E(8, 5, 17, 15)
        elif name == "swap":
            L(4, 7, 16, 7)
            L(13, 4, 16, 7)
            L(16, 13, 4, 13)
            L(7, 10, 4, 13)
        elif name == "x":
            L(5, 5, 15, 15)
            L(15, 5, 5, 15)
        elif name == "pages":
            R(3, 6, 12, 16, r=1)
            R(7, 3, 16, 13, r=1)
        elif name == "warn":
            d.polygon([(ox + 10 * p * S, oy + 3 * p * S), (ox + 18 * p * S, oy + 17 * p * S),
                       (ox + 2 * p * S, oy + 17 * p * S)], outline=color, width=w)
            L(10, 8, 10, 12)
            E(9.4, 13.6, 10.6, 14.8, fill=True)
        elif name == "hold":
            L(10, 3, 10, 17)
            L(6, 17, 14, 17)
            L(6, 3, 14, 3)
        elif name == "film":
            R(3, 4, 17, 16, r=1)
            for yy in (6, 10, 14):
                E(4.2, yy - 0.9, 6, yy + 0.9, fill=True)
                E(14, yy - 0.9, 15.8, yy + 0.9, fill=True)
        else:
            raise KeyError(name)

    # -- composed controls --------------------------------------------------
    def icon_button(self, x, y, name, size=32, state="rest", icon=20, icon_color=None,
                    edged=False):
        if state == "active":
            self.rect(x, y, size, size, fill=SLATE700, radius=4)
        elif state == "pressed":
            self.rect(x, y, size, size, fill=G550, radius=4)
        elif state == "hover":
            self.rect(x, y, size, size, fill=G650, radius=4)
        if edged:
            self.rect(x, y, size, size, fill=None, outline=LINE, radius=4)
        col = icon_color or (SLATE100 if state == "active" else INK300 if state == "rest" else INK100)
        self.icon(name, x + (size - icon) / 2, y + (size - icon) / 2, icon, col)

    def button(self, x, y, w, h, label, variant="secondary", size=12, icon_name=None,
               disabled=False):
        if variant == "primary":
            self.rect(x, y, w, h, fill=G600 if disabled else SLATE300, radius=4)
            color = INK700 if disabled else G900
        elif variant == "ghost":
            color = INK300
        elif variant == "danger":
            self.rect(x, y, w, h, fill=G700, outline=EMBER, radius=4)
            color = EMBER
        else:
            self.rect(x, y, w, h, fill=G750 if disabled else G700,
                      outline=LINE if not disabled else "#242A33", radius=4)
            color = INK700 if disabled else INK100
        f = font("medium", size * S)
        tw = self.d.textlength(label, font=f) / S
        total = tw + (18 if icon_name else 0)
        tx = x + (w - total) / 2
        if icon_name:
            self.icon(icon_name, tx, y + (h - 16) / 2, 16, color, 1.4)
            tx += 18
        self.text(tx, y + h / 2, label, size, "medium", color, anchor="lm")

    def slider(self, x, y, w, value, label=None, value_text=None, accent=SLATE300):
        """4 px track, 14 px knob, the number in the row above - never a bubble."""
        if label:
            self.text(x, y - 22, label, 11, "medium", INK300)
        if value_text:
            self.text(x + w, y - 22, value_text, 12, "semibold", INK100, anchor="ra")
        self.rect(x, y - 2, w, 4, fill=G600, radius=2)
        self.rect(x, y - 2, max(3, w * value), 4, fill=accent, radius=2)
        self.circle(x + w * value, y, 7, fill=INK100)

    def chip(self, x, y, w, h, label, value=None, active=False):
        self.rect(x, y, w, h, fill=G700 if not active else SLATE700, radius=4)
        cx = x + 8
        if label:
            self.text(cx, y + h / 2, label, 10, "semibold", INK500 if not active else SLATE100,
                      anchor="lm", tracking=0.4)
            cx += self.width_of(label, 10, "semibold", 0.4) + 6
        if value:
            self.text(cx, y + h / 2, value, 12, "semibold",
                      INK100 if not active else SLATE100, anchor="lm")

    def field(self, x, y, w, h, label, value, suffix=None, focused=False):
        self.text(x, y - 15, label, 11, "medium", INK500, tracking=0.4)
        self.rect(x, y, w, h, fill=G650, outline=SLATE300 if focused else LINE, radius=4)
        self.text(x + 8, y + h / 2, value, 13, "medium", INK100, anchor="lm")
        if suffix:
            self.text(x + w - 8, y + h / 2, suffix, 11, "medium", INK500, anchor="rm")

    def segmented(self, x, y, w, h, items, active):
        self.rect(x, y, w, h, fill=G800, outline=LINE, radius=4)
        seg = (w - 4) / len(items)
        for i, item in enumerate(items):
            sx = x + 2 + i * seg
            if i == active:
                self.rect(sx, y + 2, seg, h - 4, fill=SLATE700, radius=3)
            self.text(sx + seg / 2, y + h / 2, item, 11,
                      "medium" if i == active else "regular",
                      SLATE100 if i == active else INK500, anchor="mm")

    def toggle(self, x, y, on):
        w, h = 34, 18
        self.rect(x, y, w, h, fill=SLATE500 if on else G600, radius=9)
        cx = x + (w - 14 if on else 14)
        self.circle(cx, y + h / 2, 7, fill=INK100 if on else G550)

    def list_row(self, x, y, w, h, text, detail=None, selected=False, glyph=None,
                 disabled=False):
        if selected:
            self.rect(x, y, w, h, fill=SLATE700, radius=2)
            self.rect(x, y, 2, h, fill=SLATE300, radius=1)
        tx = x + 10
        if glyph:
            self.icon(glyph, x + 8, y + (h - 16) / 2, 16, INK500, 1.4)
            tx = x + 30
        self.text(tx, y + h / 2, text, 13, "medium" if selected else "regular",
                  INK700 if disabled else (SLATE100 if selected else INK100), anchor="lm")
        if detail:
            self.text(x + w - 10, y + h / 2, detail, 11, "medium", INK500, anchor="rm")

    def save(self, name):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, name)
        self.img.save(path)
        print(path, self.img.size)


# --- ink: smooth strokes that behave like a pen ------------------------------

def catmull(points, samples=16):
    """Dense samples along a Catmull-Rom spline through `points`."""
    pts = [points[0]] + list(points) + [points[-1]]
    out = []
    for i in range(len(pts) - 3):
        p0, p1, p2, p3 = pts[i], pts[i + 1], pts[i + 2], pts[i + 3]
        for j in range(samples):
            t = j / samples
            t2, t3 = t * t, t * t * t
            x = 0.5 * ((2 * p1[0]) + (-p0[0] + p2[0]) * t +
                       (2 * p0[0] - 5 * p1[0] + 4 * p2[0] - p3[0]) * t2 +
                       (-p0[0] + 3 * p1[0] - 3 * p2[0] + p3[0]) * t3)
            y = 0.5 * ((2 * p1[1]) + (-p0[1] + p2[1]) * t +
                       (2 * p0[1] - 5 * p1[1] + 4 * p2[1] - p3[1]) * t2 +
                       (-p0[1] + 3 * p1[1] - 3 * p2[1] + p3[1]) * t3)
            out.append((x, y))
    return out


def stroke(c: Canvas, points, width=2.0, color=INK_ON_PAPER, taper=0.55):
    """A tapered ink stroke, drawn as a filled ribbon.

    Segment-by-segment lines leave gaps on a diagonal and read as a barcode; a
    ribbon - the spline offset by half its width on both sides - is solid, so thick
    limbs and thin hairlines are the same object at different widths.
    """
    pts = catmull(points)
    n = len(pts)
    if n < 2:
        return
    left, right = [], []
    for i, p in enumerate(pts):
        t = i / (n - 1)
        edge = min(t, 1 - t) * 2                     # 0 at the ends, 1 in the middle
        k = (1 - taper) + taper * min(1.0, edge * 1.6)
        half = max(0.35, width * k) / 2
        if i == 0:
            tx, ty = pts[1][0] - pts[0][0], pts[1][1] - pts[0][1]
        elif i == n - 1:
            tx, ty = pts[-1][0] - pts[-2][0], pts[-1][1] - pts[-2][1]
        else:
            tx, ty = pts[i + 1][0] - pts[i - 1][0], pts[i + 1][1] - pts[i - 1][1]
        length = math.hypot(tx, ty) or 1.0
        nx, ny = -ty / length, tx / length
        left.append((p[0] + nx * half, p[1] + ny * half))
        right.append((p[0] - nx * half, p[1] - ny * half))
    poly = left + right[::-1]
    c.d.polygon([(px * S, py * S) for px, py in poly], fill=color)


def hatch(c: Canvas, x, y, w, h, lines=12, color=PENCIL_ON_PAPER, angle=64, width=0.8,
          length=1.0):
    """Parallel construction hatching inside a box - shading, not decoration."""
    rad = math.radians(angle)
    dx, dy = math.cos(rad), math.sin(rad)
    for i in range(lines):
        t = (i + 0.5) / lines
        cx = x + w * t * 0.9
        cy = y + h * (1 - t) * 0.2
        half = h * length * (0.55 + 0.45 * math.sin(math.pi * t))
        c.line([(cx - dx * half, cy - dy * half), (cx + dx * half, cy + dy * half)],
               color=color, width=width)


# --- artwork on the page -----------------------------------------------------
#
# The page is the subject of every screen, so it has to look like work rather than
# like a placeholder. Everything below is drawn with the same tapered stroke the
# engine draws with: construction in pencil, ink on top.

def portrait(c: Canvas, x, y, w, h):
    """A head drawn the way an illustrator draws one: one line, then tone.

    The profile is a single continuous stroke - brow, nose, lips, chin, jaw - and
    the hair goes down in long sweeps beside it. Nothing is filled: the paper is
    the light, and one side is hatched.
    """
    def P(u, v):
        return (x + u * w, y + v * h)

    # framing circle, in pencil: the construction the drawing was built on
    c.circle(x + 0.46 * w, y + 0.40 * h, 0.36 * h, outline=PENCIL_ON_PAPER, width=1)
    c.line([P(0.20, 0.30), P(0.78, 0.28)], PENCIL_ON_PAPER, 1)
    c.line([P(0.30, 0.06), P(0.44, 0.72)], PENCIL_ON_PAPER, 1)

    # one line: crown, brow, nose, mouth, chin, jaw, back of the skull
    profile = [P(0.60, 0.07), P(0.45, 0.09), P(0.36, 0.17), P(0.33, 0.245),
               P(0.345, 0.305), P(0.245, 0.385), P(0.300, 0.405), P(0.285, 0.435),
               P(0.315, 0.453), P(0.293, 0.474), P(0.315, 0.495), P(0.298, 0.523),
               P(0.335, 0.556), P(0.400, 0.600), P(0.520, 0.616), P(0.600, 0.552),
               P(0.660, 0.450), P(0.720, 0.300), P(0.700, 0.140), P(0.600, 0.07)]
    stroke(c, profile, width=3.0, color=INK_ON_PAPER, taper=0.18)

    # eye: a lid, lashes, an iris that is only a mark
    ex, ey = P(0.372, 0.298)
    c.arc(ex - 0.048 * w, ey - 0.022 * h, 0.096 * w, 0.040 * h, 185, 355, INK_ON_PAPER, 2.0)
    c.circle(ex + 0.006 * w, ey + 0.002 * h, 0.014 * min(w, h), fill=INK_ON_PAPER)
    stroke(c, [P(0.320, 0.252), P(0.380, 0.238), P(0.450, 0.250)], width=3.2)
    # nostril and ear
    c.line([(P(0.268, 0.402)[0], P(0.268, 0.402)[1]),
            (P(0.292, 0.404)[0], P(0.292, 0.404)[1])], INK_ON_PAPER, 1.6)
    stroke(c, [P(0.545, 0.395), P(0.600, 0.420), P(0.592, 0.485), P(0.545, 0.500)],
           width=1.5)

    # hair: long sweeps, thinning as they fall
    sweeps = [(0.560, 0.075, 0.700, 0.200, 0.760, 0.400, 0.740, 0.600),
              (0.520, 0.070, 0.660, 0.220, 0.720, 0.420, 0.700, 0.640),
              (0.480, 0.075, 0.610, 0.230, 0.665, 0.430, 0.650, 0.610),
              (0.610, 0.090, 0.740, 0.230, 0.790, 0.380, 0.770, 0.520),
              (0.630, 0.130, 0.760, 0.280, 0.800, 0.360, 0.780, 0.440)]
    for i, (a, b, cc_, d_, e_, f_, g, hh) in enumerate(sweeps):
        stroke(c, [P(a, b), P(cc_, d_), P(e_, f_), P(g, hh)], width=2.4 - i * 0.25,
               color=INK_ON_PAPER, taper=0.35)

    # neck and shoulder: the drawing arrives at the bottom edge and stops
    stroke(c, [P(0.395, 0.600), P(0.380, 0.700), P(0.235, 0.800)], width=2.6)
    stroke(c, [P(0.560, 0.610), P(0.585, 0.700), P(0.760, 0.790)], width=2.4)
    stroke(c, [P(0.300, 0.760), P(0.480, 0.800), P(0.640, 0.760)], width=1.7)

    # tone: hatching under the jaw, where the light does not reach
    hatch(c, x + 0.30 * w, y + 0.66 * h, 0.20 * w, 0.14 * h, lines=7, angle=74,
          color="#6E7278", width=1.0, length=0.8)


def skyline(c: Canvas, x, y, w, h, seed=0):
    """A city block drawn as line art: the background of a storyboard panel."""
    base = y + h * 0.72
    c.line([(x, base), (x + w, base)], PENCIL_ON_PAPER, 1.2)
    blocks = [(0.00, 0.30, 0.22), (0.16, 0.44, 0.26), (0.34, 0.24, 0.30),
              (0.50, 0.52, 0.22), (0.66, 0.34, 0.26), (0.84, 0.46, 0.16)]
    for i, (u, height, width) in enumerate(blocks):
        bx = x + u * w
        bw = width * w * (0.9 + 0.2 * ((i + seed) % 3))
        bh = height * h
        c.rect(bx, base - bh, bw, bh, fill="#F5F3ED", outline="#8B8880", width=1.2)
        for k in range(3):
            wy = base - bh + 6 + k * (bh / 4)
            if wy < base - 6:
                c.line([(bx + 6, wy), (bx + bw - 6, wy)], PENCIL_ON_PAPER, 0.9)


def runner(c: Canvas, cx, cy, scale=1.0, color=INK_ON_PAPER, lean=0.06):
    """A running figure, standing on `cy`: torso lean, one leg landing, one trailing."""
    def P(u, v):
        return (cx + (u + lean) * scale, cy + v * scale)

    c.disc(*P(0.03, -0.615), 0.088 * scale, color)
    stroke(c, [P(0.00, -0.53), P(0.03, -0.41), P(-0.01, -0.27)], width=0.115 * scale,
           color=color, taper=0.15)
    stroke(c, [P(-0.01, -0.27), P(0.15, -0.16), P(0.28, 0.005)], width=0.085 * scale,
           color=color, taper=0.2)
    stroke(c, [P(-0.01, -0.27), P(-0.17, -0.14), P(-0.30, -0.055)], width=0.085 * scale,
           color=color, taper=0.2)
    stroke(c, [P(0.01, -0.485), P(0.17, -0.44), P(0.28, -0.35)], width=0.075 * scale,
           color=color, taper=0.25)
    stroke(c, [P(0.01, -0.485), P(-0.13, -0.40), P(-0.22, -0.30)], width=0.075 * scale,
           color=color, taper=0.25)


def ball(c: Canvas, cx, cy, r, squash=1.0, color=INK_ON_PAPER):
    """Squash and stretch: the one drawing every animation test needs."""
    c.d.ellipse([(cx - r / squash) * S, (cy - r * squash) * S,
                 (cx + r / squash) * S, (cy + r * squash) * S], fill=color)


def contact_shadow(c: Canvas, cx, cy, r, color=PENCIL_ON_PAPER):
    c.d.ellipse([(cx - r) * S, (cy - r * 0.22) * S, (cx + r) * S, (cy + r * 0.22) * S],
                outline=color, width=max(1, round(1.0 * S)))


# --- shared chrome -----------------------------------------------------------

WORKSPACES = ["Illustration", "Storyboard", "Animate"]


def page_mark(c: Canvas, x, y):
    """The app's mark: a film frame with one corner open."""
    c.rect(x, y, 18, 18, outline=INK300, radius=2)
    c.vline(x + 6, y + 1, 16, INK300)
    c.hline(x + 1, y + 10, 16, INK300)
    c.icon("film", x + 1, y + 1, 16, INK300, 1.2)


def chrome(c: Canvas, active: int, doc: str, page: str, dirty=True,
           size_text="4.0 px", opacity_text="100%", brush="Ink pen", show_workspaces=True):
    c.rect(0, 0, W, CHROME_H, fill=G800)
    c.hline(0, CHROME_H - 1, W)

    page_mark(c, 12, 13)

    x = 44
    if show_workspaces:
        widths = [96, 92, 78]
        total = sum(widths)
        c.rect(x, 8, total, 28, fill=G700, radius=4)
        sx = x
        for i, (label, wdt) in enumerate(zip(WORKSPACES, widths)):
            if i:
                c.vline(sx, 12, 20, LINE)
            if i == active:
                c.rect(sx + 2, 9, wdt - 4, 26, fill=SLATE700, radius=3)
                c.hline(sx + 12, 33, wdt - 24, SLATE300, 1)
            c.text(sx + wdt / 2, 22, label, 11,
                   "medium" if i == active else "regular",
                   INK100 if i == active else INK500, anchor="mm")
            sx += wdt
        x += total + 16

    c.text(x, 22, doc, 13, "medium", INK100, anchor="lm")
    nw = c.width_of(doc, 13, "medium")
    if dirty:
        c.circle(x + nw + 7, 22, 2.2, fill=AMBER)
    c.text(x + nw + (16 if dirty else 10), 22, page, 12, "regular", INK500, anchor="lm")

    # right cluster: history, the brush in hand, its size and opacity, panels, menu
    rx = W - 8
    c.icon_button(rx - 32, 6, "menu", 32)
    rx -= 40
    c.icon_button(rx - 32, 6, "layers", 32)
    rx -= 40
    c.chip(rx - 56, 8, 56, 28, None, opacity_text)
    rx -= 62
    c.chip(rx - 66, 8, 66, 28, None, size_text)
    rx -= 72
    c.chip(rx - 112, 8, 112, 28, None, brush)
    c.icon("brush", rx - 104, 14, 14, SLATE100, 1.3)
    rx -= 122
    c.icon_button(rx - 32, 6, "redo", 32, icon_color=INK700)
    rx -= 36
    c.icon_button(rx - 32, 6, "undo", 32)
    return rx


def rail(c: Canvas, tools, active=0, top=CHROME_H, bottom=STATUS_H, height=None):
    h = height if height is not None else H - top - bottom
    c.rect(0, top, RAIL_W, h, fill=G850)
    c.vline(RAIL_W - 1, top, h)
    y = top + 8
    for i, name in enumerate(tools):
        if name == "-":
            c.hline(12, y + 6, RAIL_W - 24, LINE)
            y += 14
            continue
        if i == active:
            c.rect(8, y, 40, 40, fill=SLATE700, radius=4)
            c.rect(0, y + 6, 2, 28, fill=SLATE300)
            c.icon(name, 18, y + 10, 20, SLATE100, 1.5)
        else:
            c.icon(name, 18, y + 10, 20, INK500, 1.5)
        y += 44
    # foreground / background: two overlapping squares, no gloss
    by = top + h - 56
    c.rect(12, by + 14, 22, 22, fill=G650, outline=LINE, radius=2)
    c.rect(19, by + 6, 22, 22, fill=PAPER, outline=G600, radius=2)


def status(c: Canvas, left_items, right_items, y=None, width=None, x=0):
    w = width if width is not None else W
    y = H - STATUS_H if y is None else y
    c.rect(x, y, w, STATUS_H, fill=G800)
    c.hline(x, y, w)
    tx = x + 14
    for label, value in left_items:
        c.text(tx, y + STATUS_H / 2, label, 10, "medium", INK700, anchor="lm", tracking=0.6)
        tx += c.width_of(label, 10, "medium", 0.6) + 6
        c.text(tx, y + STATUS_H / 2, value, 11, "semibold", INK300, anchor="lm")
        tx += c.width_of(value, 11, "semibold") + 20
    rx = x + w - 14
    for value in reversed(right_items):
        c.text(rx, y + STATUS_H / 2, value, 11, "medium", INK500, anchor="rm")
        rx -= c.width_of(value, 11, "medium") + 20


def artboard(c: Canvas, x, y, w, h):
    """The page: warm paper, one hairline, no shadow theatre."""
    c.rect(x - 1, y - 1, w + 2, h + 2, fill=PAPER_EDGE)
    c.rect(x, y, w, h, fill=PAPER)


def panel_surface(c: Canvas, x, y, w, h, title=None, close=True, glyph=None):
    c.rect(x, y, w, h, fill=G750)
    c.vline(x, y, h)
    ty = y + 14
    if title:
        if glyph:
            c.icon(glyph, x + 14, ty + 1, 16, INK500, 1.4)
            c.text(x + 38, ty + 9, title, 13, "medium", INK100, anchor="lm")
        else:
            c.text(x + 14, ty + 9, title, 13, "medium", INK100, anchor="lm")
        if close:
            c.icon_button(x + w - 40, y + 8, "x", 28, icon=16)
        c.hline(x + 14, ty + 28, w - 28)
    return y + (46 if title else 12)


def page_strip(c: Canvas, y, h, count, current, label_for=None, thumb=None, cell_w=96):
    """A strip of pages or frames: one line of thumbnails, the current one marked."""
    c.rect(0, y, W, h, fill=G800)
    c.hline(0, y, W)
    tw, th = cell_w - 16, h - 40
    x = 12
    for i in range(count):
        if i == current:
            c.rect(x - 4, y + 8, tw + 8, h - 12, fill=SLATE700, radius=4)
        c.rect(x, y + 14, tw, th, fill=PAPER)
        if thumb:
            thumb(c, x, y + 14, tw, th, i)
        if label_for:
            c.text(x + tw / 2, y + 14 + th + 9, label_for(i), 10, "medium",
                   SLATE100 if i == current else INK500, anchor="ma")
        x += cell_w
    return x


# --- 01 Illustrator ---------------------------------------------------------

def illustration():
    c = Canvas(bg=G850)
    chrome(c, 0, "Rooftop chase", "Page 1")
    rail(c, ["brush", "pencil", "eraser", "-", "select", "lasso", "shape", "text",
             "-", "pan", "zoom", "-", "grid"], active=0)

    ax, ay = RAIL_W, CHROME_H
    aw, ah = W - RAIL_W, H - CHROME_H - STATUS_H
    c.rect(ax, ay, aw, ah, fill=G900)

    # The page takes 74 % of the height of the drawing surface: no panel, because
    # the panel is closed until it is asked for.
    ph = ah - 72
    pw = min(ph * 4 / 3, aw - 120)
    ph = pw * 3 / 4
    px = ax + (aw - pw) / 2
    py = ay + (ah - ph) / 2
    artboard(c, px, py, pw, ph)

    portrait(c, px + pw * 0.17, py + ph * 0.13, pw * 0.42, ph * 0.80)

    # A smaller study on the same page: a page in use is not one tidy drawing.
    hx, hy = px + pw * 0.64, py + ph * 0.58
    hw, hh = pw * 0.26, ph * 0.26
    c.rect(hx, hy, hw, hh, outline=PENCIL_ON_PAPER, radius=0)
    skyline(c, hx + 8, hy + 8, hw - 16, hh - 16, seed=1)

    status(c, [("ZOOM", "74%"), ("ROTATION", "0°"), ("PAGE", "1 / 1")],
           ["3200 × 2400  ·  4:3", "RGB", "56 samples / stroke"])
    c.save("01-illustration-1920x1200.png")


# --- 02 Storyboard ----------------------------------------------------------

def storyboard():
    c = Canvas(bg=G850)
    chrome(c, 1, "Rooftop chase", "Board 3 / 24", dirty=False)
    rail(c, ["select", "shape", "line", "text", "-", "pan", "zoom", "-", "grid"], active=0)

    ax, ay = RAIL_W, CHROME_H
    aw, ah = W - RAIL_W, H - CHROME_H - STATUS_H - 96
    c.rect(ax, ay, aw, ah + 96, fill=G900)

    # 16:9 board, four panels, generous gutters: the page is still the subject.
    ph = ah - 88
    pw = ph * 16 / 9
    px = ax + (aw - pw) / 2
    py = ay + 44
    c.text(px, py - 22, "SB-03", 10, "semibold", INK500, tracking=1.0)
    c.text(px + pw, py - 22, "2.0 s  ·  16:9  ·  panel 4", 10, "medium", INK500, anchor="ra")
    artboard(c, px, py, pw, ph)

    margin, gutter = 22, 20
    panel_w = (pw - 2 * margin - gutter) / 2
    panel_h = (ph - 2 * margin - gutter - 26) / 2
    captions = ["1. Wide — the rooftop at dusk, wind pulling at the washing.",
                "2. She breaks into a run; the camera tracks left.",
                "3. Close on the jump — the gap is wider than it looked.",
                "4. Landing, shoulder first; the city keeps going."]
    for i in range(4):
        col, row = i % 2, i // 2
        bx = px + margin + col * (panel_w + gutter)
        by = py + margin + row * (panel_h + gutter + 26)
        c.rect(bx, by, panel_w, panel_h, outline=PENCIL_ON_PAPER, width=1)
        ground = by + panel_h * 0.80
        skyline(c, bx + 4, by + 4, panel_w - 8, panel_h * 0.76, seed=i)
        # the rooftop the figure is running on: a surface, not a blank
        c.rect(bx, ground, panel_w, panel_h - (ground - by), fill="#F3F1EA")
        c.line([(bx, ground), (bx + panel_w, ground)], INK_ON_PAPER, 1.5)
        for k in range(6):
            hx = bx + 10 + k * panel_w * 0.14
            c.line([(hx, ground + 8), (hx + 18, ground + 8)], PENCIL_ON_PAPER, 1.0)
        c.circle(bx + panel_w * 0.78, by + panel_h * 0.16, panel_h * 0.07,
                 outline="#8B8880", width=1.2)
        for k, (cu, cv, cw) in enumerate(((0.18, 0.14, 0.16), (0.52, 0.10, 0.12))):
            c.arc(bx + panel_w * cu, by + panel_h * cv, panel_w * cw, panel_h * 0.05,
                  200, 340, PENCIL_ON_PAPER, 1.2)
        runner(c, bx + panel_w * (0.32 + 0.12 * (i % 3)), ground,
               scale=panel_h * 0.46, lean=0.05 + 0.04 * i)
        # motion lines behind the figure, at the height of the run
        for k in range(3):
            yy = ground - panel_h * (0.18 + 0.06 * k)
            c.line([(bx + panel_w * 0.05, yy), (bx + panel_w * (0.17 - 0.03 * k), yy)],
                   INK_ON_PAPER, 1.6)
        c.text(bx, by + panel_h + 8, captions[i], 9.5, "regular", INK500)

    # Page strip: storyboard navigation, compact, marked on the current board.
    def board_thumb(cc, tx, ty, tw, th, index):
        cc.rect(tx, ty, tw, th, fill=PAPER)
        for k in range(4):
            col, row = k % 2, k // 2
            bx = tx + 4 + col * (tw / 2 - 3)
            by = ty + 4 + row * (th / 2 - 3)
            cc.rect(bx, by, tw / 2 - 8, th / 2 - 8, outline=PENCIL_ON_PAPER, width=1)
            cc.line([(bx + 3, by + th / 4 - 6), (bx + tw / 2 - 12, by + th / 4 - 6)],
                    PENCIL_ON_PAPER, 1)
    page_strip(c, H - STATUS_H - 96, 96, 7, 2,
               label_for=lambda i: "SB-%02d" % (i + 1), thumb=board_thumb, cell_w=104)

    status(c, [("PAGES", "24"), ("DURATION", "0:48"), ("SHOT", "SC 12")],
           ["1600 × 900  ·  16:9", "panel 4 of 4"])
    c.save("02-storyboard-1920x1200.png")


# --- 03 Animate -------------------------------------------------------------

def animate():
    c = Canvas(bg=G850)
    chrome(c, 2, "Shot 12 — bounce", "Frame 7 / 24", dirty=True,
           brush="Pencil", size_text="6.0 px")
    rail(c, ["brush", "pencil", "eraser", "lasso", "-", "onion", "pan", "zoom", "-", "grid"],
         active=1)

    ax, ay = RAIL_W, CHROME_H
    aw, ah = W - RAIL_W, H - CHROME_H - STATUS_H - FILM_H
    c.rect(ax, ay, aw, ah + FILM_H, fill=G900)

    ph = ah - 88
    pw = ph * 4 / 3
    px = ax + (aw - pw) / 2
    py = ay + 44
    c.text(px, py - 20, "SHOT 12  ·  BOUNCE  ·  ON TWOS", 10, "semibold", INK500, tracking=1.0)
    c.text(px + pw, py - 20, "24 frames  ·  24 fps  ·  1.0 s", 10, "medium", INK500, anchor="ra")
    artboard(c, px, py, pw, ph)

    floor = py + ph * 0.84
    c.line([(px + 18, floor), (px + pw - 18, floor)], "#8B8880", 1.3)

    # The path of action, in pencil: five drawings across one bounce, the current
    # one in ink. This is what an animator checks before watching the playback.
    keys = [(0.10, 0.78), (0.28, 0.24), (0.46, 0.14), (0.64, 0.40), (0.84, 0.80)]
    radius = ph * 0.062
    pts = [(px + pw * u, py + ph * v) for u, v in keys]
    arc_pts = catmull(pts, 18)
    c.line(arc_pts, "#C9C5BB", 1.3)
    for i, (bx, by) in enumerate(pts):
        current = (i == 2)
        squash = 0.82 if i in (0, 4) else 0.96
        if current:
            ball(c, bx, by, radius, squash=squash)
            c.d.ellipse([(bx - radius * 0.52) * S, (by - radius * 0.55) * S,
                         (bx - radius * 0.16) * S, (by - radius * 0.14) * S], fill=PAPER)
        else:
            c.d.ellipse([(bx - radius / squash * 0.9) * S, (by - radius * squash * 0.9) * S,
                         (bx + radius / squash * 0.9) * S, (by + radius * squash * 0.9) * S],
                        outline="#C9C5BB", width=max(1, round(1.3 * S)))
        # a shadow only where the drawing is actually touching the ground
        if i in (0, 4):
            sw = radius * 0.8
            c.d.ellipse([(bx - sw) * S, (floor - radius * 0.07) * S,
                         (bx + sw) * S, (floor + radius * 0.07) * S],
                        outline="#9C988F", width=max(1, round(1.1 * S)))

    # direction of travel, once, at the start of the path
    c.line([(pts[0][0] - 6, pts[0][1] + 4), (pts[0][0] + 26, pts[0][1] - 10)],
           "#C9C5BB", 1.2)
    c.line([(pts[0][0] + 26, pts[0][1] - 10), (pts[0][0] + 18, pts[0][1] - 8)],
           "#C9C5BB", 1.2)
    c.line([(pts[0][0] + 26, pts[0][1] - 10), (pts[0][0] + 22, pts[0][1] - 2)],
           "#C9C5BB", 1.2)

    def frame_thumb(cc, tx, ty, tw, th, index):
        cc.rect(tx, ty, tw, th, fill=PAPER)
        u, v = keys[min(4, index // 2)]
        cc.disc(tx + 8 + (tw - 16) * u, ty + th * (0.14 + 0.70 * v), 3.6,
                INK_ON_PAPER if index == 6 else "#B8B4AA")
        cc.line([(tx + 4, ty + th * 0.86), (tx + tw - 4, ty + th * 0.86)], PENCIL_ON_PAPER, 1)

    page_strip(c, H - STATUS_H - FILM_H, FILM_H, 9, 6,
               label_for=lambda i: str(i + 1), thumb=frame_thumb, cell_w=76)

    status(c, [("FRAME", "7 / 24"), ("DRAWING", "A4"), ("HOLD", "2")],
           ["1000 × 750  ·  4:3", "on twos", "24 fps"])
    c.save("03-animate-1920x1200.png")


def design_system():
    c = Canvas(bg=G850)
    c.rect(0, 0, W, 64, fill=G800)
    c.hline(0, 63, W)
    c.text(24, 22, "Koma-San", 20, "semibold", INK100)
    c.text(24 + c.width_of("Koma-San", 20, "semibold") + 16, 30,
           "design system  ·  surfaces, one accent, one type scale, one icon weight",
           11, "medium", INK500)
    c.text(W - 24, 30, "1920 × 1200  ·  landscape  ·  Redmi Pad SE", 11, "medium", INK500,
           anchor="ra")

    # --- row 1: colour and type ---------------------------------------------
    x0, y0 = 24, 92
    c.text(x0, y0, "01  SURFACES", 10, "semibold", INK500, tracking=1.0)
    surfaces = [("canvas", G900), ("window", G850), ("chrome", G800), ("panel", G750),
                ("raised", G700), ("control", G650), ("hairline", LINE), ("paper", PAPER)]
    for i, (name, col) in enumerate(surfaces):
        sx = x0 + (i % 4) * 116
        sy = y0 + 22 + (i // 4) * 72
        c.rect(sx, sy, 104, 38, fill=col, outline=LINE, radius=4)
        c.text(sx, sy + 44, name, 10, "medium", INK300)
        c.text(sx, sy + 56, col, 10, "regular", INK500)

    x1 = 512
    c.text(x1, y0, "02  INK AND THE ONE ACCENT", 10, "semibold", INK500, tracking=1.0)
    inks = [("ink100", INK100, "14.5:1"), ("ink300", INK300, "8.8:1"),
            ("ink500", INK500, "5.4:1"), ("ink700", INK700, "3.1:1 disabled"),
            ("accent text", SLATE100, "8.9:1"), ("accent fill", SLATE300, "6.7:1 dark ink"),
            ("accent wash", SLATE700, "selection"), ("danger", EMBER, "4.5:1")]
    for i, (name, col, ratio) in enumerate(inks):
        sx = x1 + (i % 4) * 116
        sy = y0 + 22 + (i // 4) * 72
        c.rect(sx, sy, 104, 38, fill=col, outline=LINE, radius=4)
        c.text(sx, sy + 44, name, 10, "medium", INK300)
        c.text(sx, sy + 56, ratio, 10, "regular", INK500)
    c.text(x1, y0 + 22 + 2 * 72, "One accent, only for: active tool · selection · focus · "
           "essential feedback.", 10, "regular", INK500)

    x2 = 1010
    c.text(x2, y0, "03  TYPE — INTER", 10, "semibold", INK500, tracking=1.0)
    scale = [("Display", 20, "semibold", "Illustration"),
             ("Title", 15, "medium", "Layers"),
             ("Body", 13, "regular", "Ink pen · 4.0 px · 100%"),
             ("Label", 12, "medium", "OPACITY  100%"),
             ("Meta", 11, "medium", "56 samples / stroke")]
    ty = y0 + 24
    for name, size, weight, sample in scale:
        c.text(x2, ty + 2, name, 10, "medium", INK500)
        c.text(x2 + 74, ty - 4, sample, size, weight, INK100)
        c.text(x2 + 470, ty, "%d px" % size, 10, "regular", INK500, anchor="ra")
        c.hline(x2, ty + size + 10, 470)
        ty += size + 26

    # --- row 2: space, radii, components, states ----------------------------
    y1 = 440
    c.text(x0, y1, "04  SPACING — 4 PX GRID", 10, "semibold", INK500, tracking=1.0)
    for i, (label, value) in enumerate((("2", 2), ("4", 4), ("6", 6), ("8", 8), ("12", 12),
                                        ("16", 16), ("24", 24), ("32", 32))):
        bx = x0 + i * 58
        c.rect(bx + 8, y1 + 52 - value, value, value, fill=SLATE500, radius=1)
        c.text(bx + 8, y1 + 62, label, 10, "medium", INK500)

    c.text(x0, y1 + 100, "05  RADII — 0 · 2 · 4 · 6 · 8", 10, "semibold", INK500, tracking=1.0)
    for i, (label, r) in enumerate((("chrome", 0), ("swatch", 2), ("control", 4),
                                    ("panel", 6), ("sheet", 8))):
        bx = x0 + i * 96
        c.rect(bx, y1 + 122, 74, 44, fill=G700, outline=LINE, radius=r)
        c.text(bx, y1 + 174, "%s  ·  %d" % (label, r), 10, "medium", INK500)

    c.text(x0, y1 + 208, "07  STATES — rest · hover · pressed · selected · focused · disabled",
           10, "semibold", INK500, tracking=1.0)
    states = [("rest", G650, INK100), ("hover", G600, INK100), ("pressed", G550, INK100),
              ("selected", SLATE700, SLATE100), ("focused", G650, INK100),
              ("disabled", G700, INK700)]
    for i, (name, fill, ink) in enumerate(states):
        bx = x0 + i * 76
        c.rect(bx, y1 + 230, 68, 32, fill=fill, radius=4,
               outline=SLATE300 if name == "focused" else LINE)
        c.text(bx + 34, y1 + 246, "Aa", 11, "medium", ink, anchor="mm")
        c.text(bx, y1 + 270, name, 10, "medium", INK500)

    c.text(x1, y1, "06  COMPONENTS", 10, "semibold", INK500, tracking=1.0)
    cy = y1 + 24
    c.button(x1, cy, 96, 32, "Export", "primary")
    c.button(x1 + 108, cy, 96, 32, "Cancel")
    c.button(x1 + 216, cy, 84, 32, "Clear", "ghost")
    c.button(x1 + 312, cy, 88, 32, "Delete", "danger")
    cy += 44
    c.button(x1, cy, 96, 32, "Disabled", "primary", disabled=True)
    c.icon_button(x1 + 112, cy, "brush", 32, state="active")
    c.icon_button(x1 + 152, cy, "pencil", 32, state="rest")
    c.icon_button(x1 + 192, cy, "eraser", 32, state="hover")
    c.chip(x1 + 244, cy + 2, 70, 28, None, "4.0 px")
    c.chip(x1 + 322, cy + 2, 62, 28, None, "100%")
    cy += 46
    c.segmented(x1, cy, 300, 32, ["Illustration", "Storyboard", "Animate"], 0)
    c.icon_button(x1 + 320, cy, "layers", 32, state="active")
    c.icon_button(x1 + 358, cy, "menu", 32, state="rest")
    cy += 62
    c.field(x1, cy, 196, 32, "WIDTH", "3200", "px", focused=True)
    c.field(x1 + 208, cy, 196, 32, "HEIGHT", "2400", "px")
    cy += 74
    c.slider(x1, cy, 396, 0.42, "SIZE", "4.0 px")
    cy += 58
    c.list_row(x1, cy, 470, 40, "Line art", selected=True, glyph="layers")
    c.list_row(x1, cy + 42, 470, 40, "Colour", detail="Normal")
    c.text(x1, cy + 96, "One accent. One icon weight, 20 px at 1.5 px stroke. Hairlines "
           "separate; shadows do not.", 10, "regular", INK500)

    c.hline(0, H - 34, W)
    c.text(24, H - 20, "Colour values measured with WCAG 2.1 (sRGB). Every pairing above "
           "was computed, not chosen.", 10, "regular", INK500, anchor="lm")
    c.save("04-design-system-1920x1200.png")


def new_project():
    c = Canvas(bg=G850)
    c.rect(0, 0, W, 64, fill=G800)
    c.hline(0, 63, W)
    c.icon_button(16, 16, "chevron-left", 32)
    c.text(60, 32, "New project", 20, "semibold", INK100, anchor="lm")
    c.icon_button(W - 56, 16, "x", 32)

    c.text(40, 88, "1  CHOOSE A TYPE", 10, "semibold", INK500, tracking=1.0)
    types = [("Illustration", "A page to draw on. Layers, brushes, vector and raster.", True),
             ("Storyboard", "Boards of panels with notes, exported as a sequence.", False),
             ("Animate", "Drawings on an exposure sheet, played back at a frame rate.", False)]
    ty = 112
    for name, description, selected in types:
        h = 104
        if selected:
            c.rect(40, ty, 560, h, fill=SLATE700, radius=6)
            c.rect(40, ty, 3, h, fill=SLATE300, radius=1)
            c.rect(40, ty, 560, h, outline=SLATE500, radius=6)
        else:
            c.rect(40, ty, 560, h, fill=G750, outline=LINE, radius=6)
        c.text(64, ty + 26, name, 15, "medium", INK100 if selected else INK300)
        c.text(64, ty + 50, description, 11, "regular", INK500)
        if selected:
            c.icon_button(552, ty + h / 2 - 14, "check", 28, state="active", icon=16)
        else:
            c.icon("chevron-right", 556, ty + h / 2 - 8, 16, INK500, 1.4)
        ty += h + 14

    # what the numbers mean, drawn: the page at the chosen proportion
    pv_x, pv_y, pv_w, pv_h = 40, 500, 560, 336
    c.rect(pv_x, pv_y, pv_w, pv_h, fill=G800, outline=LINE, radius=6)
    ratio_h = pv_h - 88
    ratio_w = ratio_h * 4 / 3
    ax0 = pv_x + (pv_w - ratio_w) / 2
    ay0 = pv_y + 24
    c.rect(ax0, ay0, ratio_w, ratio_h, fill=PAPER)
    c.text(ax0 + ratio_w / 2, ay0 + ratio_h / 2, "3200 × 2400 px", 12, "medium", "#8E8A82",
           anchor="mm")
    c.text(pv_x + 16, pv_y + pv_h - 26, "271 × 203 mm  ·  at 300 dpi  ·  4:3  ·  37.9 MB",
           11, "medium", INK500)

    c.text(660, 88, "2  SET UP THE PAGE", 10, "semibold", INK500, tracking=1.0)
    c.segmented(660, 112, 420, 32, ["Screen", "Print", "Square", "Landscape"], 1)
    c.text(660, 160, "Preset values only fill the fields below; nothing is locked.",
           10, "regular", INK500)

    c.field(660, 200, 200, 36, "WIDTH", "3200", "px")
    c.field(872, 200, 200, 36, "HEIGHT", "2400", "px")
    c.field(660, 268, 200, 36, "RESOLUTION", "300", "dpi")
    c.field(872, 268, 200, 36, "PAGES", "1", None)
    c.text(660, 322, "271 × 203 mm at 300 dpi  ·  37.9 MB per page, 1 layer",
           11, "medium", INK300)

    c.hline(660, 352, 420)
    rows = [("Background", "Paper white"), ("Colour profile", "sRGB"),
            ("Layer template", "Line art · Colour · Sketch"), ("Grid", "Off")]
    ry = 368
    for label, value in rows:
        c.text(660, ry, label, 12, "regular", INK300)
        c.text(1080, ry, value, 12, "medium", INK100, anchor="ra")
        c.hline(660, ry + 20, 420)
        ry += 34

    c.hline(0, H - 72, W)
    c.rect(0, H - 72, W, 72, fill=G800)
    c.text(40, H - 36, "Nothing is created until Create is pressed.", 11, "regular", INK500,
           anchor="lm")
    c.button(W - 40 - 176, H - 54, 176, 36, "Create illustration", "primary")
    c.button(W - 40 - 176 - 12 - 96, H - 54, 96, 36, "Cancel", "ghost")
    c.save("05-new-project-1920x1200.png")


def brush_studio():
    c = Canvas(bg=G850)
    chrome(c, 0, "Rooftop chase", "Page 1", brush="Ink pen", size_text="4.0 px")

    ax, ay = RAIL_W, CHROME_H
    aw, ah = W - RAIL_W - STUDIO_W, H - CHROME_H - STATUS_H
    c.rect(RAIL_W, ay, W - RAIL_W, ah, fill=G900)
    rail(c, ["brush", "pencil", "eraser", "-", "select", "lasso", "shape", "text",
             "-", "pan", "zoom", "-", "grid"], active=0)

    ph = ah - 64
    pw = min(ph * 4 / 3, aw - 80)
    ph = pw * 3 / 4
    px = ax + (aw - pw) / 2
    py = ay + (ah - ph) / 2
    artboard(c, px, py, pw, ph)
    portrait(c, px + pw * 0.14, py + ph * 0.12, pw * 0.44, ph * 0.82)

    x = W - STUDIO_W
    y = panel_surface(c, x, ay, STUDIO_W, ah, "Brush Studio", glyph="brush")
    ix, iw = x + 16, STUDIO_W - 32

    c.text(ix, y, "BRUSHES", 10, "semibold", INK500, tracking=1.0)
    by = y + 20
    brushes = [("Ink pen", 0.9, True), ("Pencil 2B", 0.55, False),
               ("Brush pen", 0.8, False), ("Soft eraser", 0.35, False)]
    for name, weight, current in brushes:
        if current:
            c.rect(ix - 6, by, iw + 12, 40, fill=SLATE700, radius=4)
            c.rect(ix - 6, by, 2, 40, fill=SLATE300, radius=1)
        stroke(c, [(ix + 8, by + 26), (ix + 26, by + 14), (ix + 44, by + 24)],
               width=1.0 + weight * 4.0, color=INK100 if current else INK300, taper=0.5)
        c.text(ix + 60, by + 20, name, 12, "medium" if current else "regular",
               INK100 if current else INK300, anchor="lm")
        by += 44

    y = by + 10
    c.hline(ix, y, iw)
    y += 16
    c.slider(ix, y + 26, iw, 0.28, "SIZE", "4.0 px")
    y += 62
    c.slider(ix, y + 26, iw, 1.0, "OPACITY", "100%")
    y += 62
    c.slider(ix, y + 26, iw, 0.12, "SPACING", "12%")
    y += 62
    c.slider(ix, y + 26, iw, 0.92, "FLOW", "92%")

    y += 60
    c.hline(ix, y, iw)
    y += 16
    c.text(ix, y, "DYNAMICS  ·  PRESSURE → SIZE", 10, "semibold", INK500, tracking=1.0)
    y += 20
    box_h = 96
    c.rect(ix, y, iw, box_h, fill=G700, outline=LINE, radius=4)
    for k in range(1, 4):
        c.hline(ix + 1, y + box_h * k / 4, iw - 2, "#242A33")
    px0, py0 = ix + 10, y + box_h - 12
    curve = []
    for i in range(0, 21):
        t = i / 20.0
        curve.append((px0 + t * (iw - 20), py0 - (0.25 + 0.7 * (t ** 0.7)) * (box_h - 24)))
    c.line(curve, SLATE300, 2)
    for p in (curve[0], curve[10], curve[-1]):
        c.circle(p[0], p[1], 3.4, fill=INK100)
    c.text(ix + 10, y + 8, "light", 9, "regular", INK500)
    c.text(ix + iw - 10, y + 8, "firm", 9, "regular", INK500, anchor="ra")

    y += box_h + 18
    for label, on in (("Taper the ends", True), ("Airbrush build-up", False),
                      ("Pressure overrides opacity", False)):
        c.text(ix, y + 9, label, 12, "regular", INK300, anchor="lm")
        c.toggle(ix + iw - 34, y, on)
        y += 34

    c.hline(x + 16, ay + ah - 52, STUDIO_W - 32)
    c.button(x + 16, ay + ah - 42, 100, 32, "Reset", "ghost")
    c.button(x + STUDIO_W - 16 - 104, ay + ah - 42, 104, 32, "Done", "primary")

    status(c, [("ZOOM", "68%"), ("ROTATION", "0°"), ("PAGE", "1 / 1")],
           ["brush studio open  ·  page keeps 61% of the surface", "4.0 px / 100%"])
    c.save("06-brush-studio-1920x1200.png")


def page_manager():
    c = Canvas(bg=G850)
    c.rect(0, 0, W, 64, fill=G800)
    c.hline(0, 63, W)
    c.text(24, 32, "Pages", 20, "semibold", INK100, anchor="lm")
    c.text(24 + c.width_of("Pages", 20, "semibold") + 14, 32,
           "Rooftop chase  ·  24 pages", 12, "regular", INK500, anchor="lm")
    c.icon_button(W - 56, 16, "x", 32)

    c.button(24, 84, 128, 32, "New page", "primary", icon_name="plus")
    c.button(164, 84, 116, 32, "Duplicate", "secondary", icon_name="copy")
    c.button(292, 84, 100, 32, "Delete", "danger", icon_name="trash")
    c.text(420, 100, "Page 3 of 24 selected", 11, "medium", SLATE100, anchor="lm")
    c.segmented(W - 24 - 168, 84, 168, 32, ["Grid", "List"], 0)

    cols, rows = 4, 3
    gap = 20
    left, top = 24, 140
    bottom = H - 76
    cw = (W - left * 2 - gap * (cols - 1)) / cols
    ch = (bottom - top - gap * (rows - 1) - rows * 22) / rows
    for i in range(cols * rows - 1):
        cx = left + (i % cols) * (cw + gap)
        cy = top + (i // cols) * (ch + gap + 22)
        selected = (i == 2)
        if selected:
            c.rect(cx - 4, cy - 4, cw + 8, ch + 8, fill=None, outline=SLATE300, radius=4)
        c.rect(cx, cy, cw, ch, fill=PAPER)
        if i % 3 == 0:
            portrait(c, cx + cw * 0.22, cy + ch * 0.10, cw * 0.52, ch * 0.80)
        else:
            skyline(c, cx + 6, cy + ch * 0.30, cw - 12, ch * 0.62, seed=i)
            c.line([(cx, cy + ch * 0.92), (cx + cw, cy + ch * 0.92)], PENCIL_ON_PAPER, 1)
        c.text(cx, cy + ch + 6, "Page %d" % (i + 1), 11,
               "medium" if selected else "regular",
               SLATE100 if selected else INK300)
        c.text(cx + cw, cy + ch + 6, "SB-%02d" % (i + 1), 10, "regular", INK500, anchor="ra")

    # the last tile in the grid is an action, in the place the next page will be
    add_x = left + 3 * (cw + gap)
    add_y = top + 2 * (ch + gap + 22)
    c.rect(add_x, add_y, cw, ch, fill=G800, outline=LINE, radius=4)
    c.icon("plus", add_x + cw / 2 - 10, add_y + ch / 2 - 18, 20, INK500, 1.5)
    c.text(add_x + cw / 2, add_y + ch / 2 + 12, "Add page", 11, "regular", INK500, anchor="ma")

    c.hline(0, H - 56, W)
    c.rect(0, H - 56, W, 56, fill=G800)
    c.text(24, H - 28, "Drag a page to reorder  ·  long-press for page actions", 11,
           "regular", INK500, anchor="lm")
    c.button(W - 24 - 96, H - 44, 96, 32, "Done")
    c.save("07-page-manager-1920x1200.png")


def xsheet():
    c = Canvas(bg=G850)
    chrome(c, 2, "Shot 12 — bounce", "Frame 7 / 24", brush="Pencil", size_text="6.0 px")
    rail(c, ["brush", "pencil", "eraser", "lasso", "-", "onion", "pan", "zoom", "-", "grid"],
         active=1)

    ax, ay = RAIL_W, CHROME_H
    aw, ah = W - RAIL_W - SHEET_W, H - CHROME_H - STATUS_H
    c.rect(RAIL_W, ay, W - RAIL_W, ah, fill=G900)

    pw = min((ah - 56) * 4 / 3, aw - 56)
    ph = pw * 3 / 4
    px = ax + (aw - pw) / 2
    py = ay + (ah - ph) / 2
    artboard(c, px, py, pw, ph)
    floor = py + ph * 0.82
    c.line([(px + 20, floor), (px + pw - 20, floor)], PENCIL_ON_PAPER, 1.2)
    cx0, cy0, r0 = px + pw * 0.50, py + ph * 0.32, ph * 0.095
    ball(c, cx0, cy0, r0, squash=0.94)
    c.d.ellipse([(cx0 - r0 * 0.5) * S, (cy0 - r0 * 0.52) * S,
                 (cx0 - r0 * 0.16) * S, (cy0 - r0 * 0.16) * S], fill=PAPER)
    c.circle(cx0 - ph * 0.26, cy0 + ph * 0.12, r0 * 0.92, outline="#CFCBC1", width=1.2)
    c.circle(cx0 + ph * 0.26, cy0 + ph * 0.10, r0 * 0.92, outline="#CFCBC1", width=1.2)
    contact_shadow(c, cx0, floor, r0 * 0.9)

    sx = W - SHEET_W
    c.rect(sx, ay, SHEET_W, ah, fill=G750)
    c.vline(sx, ay, ah)
    c.text(sx + 16, ay + 20, "X-SHEET", 10, "semibold", INK500, tracking=1.0)
    c.text(sx + 16, ay + 38, "Shot 12 — bounce", 15, "medium", INK100)
    c.text(sx + 16, ay + 58, "24 frames  ·  24 fps  ·  on twos  ·  drawings A1–A7", 10,
           "medium", INK500)
    c.icon_button(sx + SHEET_W - 40, ay + 12, "x", 28, icon=16)

    ty = ay + 76
    c.hline(sx, ty - 6, SHEET_W)
    for i, name in enumerate(("chevron-left", "chevron-right", "plus", "hold", "trash")):
        c.icon_button(sx + 16 + i * 36, ty, name, 28, icon=16)
    c.button(sx + 16 + 5 * 36 + 8, ty, 96, 28, "On twos", "secondary", size=11)
    c.text(sx + SHEET_W - 16, ty + 14, "frame 7", 11, "medium", INK500, anchor="rm")

    col_x = [sx + 12, sx + 66, sx + 176, sx + 288, sx + 400, sx + 500]
    heads = ["FRAME", "SCENE / TIMING", "A  ·  character", "B  ·  fx", "CAMERA", "NOTES"]
    hy = ty + 36
    c.rect(sx, hy, SHEET_W, 26, fill=G800)
    for cx, head in zip(col_x, heads):
        c.text(cx, hy + 13, head, 9, "semibold", INK500, anchor="lm", tracking=0.8)
    for cx in col_x[1:]:
        c.vline(cx - 8, hy + 26, ah - (hy - ay) - 40, "#232931")

    row_h = 26
    first = hy + 26
    rows_fit = int((ah - (first - ay) - 12) / row_h)
    for i in range(rows_fit):
        ry = first + i * row_h
        frame = i + 1
        current = (frame == 7)
        if current:
            c.rect(sx, ry, SHEET_W, row_h, fill=SLATE700)
            c.rect(sx, ry, 2, row_h, fill=SLATE300)
        elif i % 2:
            c.rect(sx, ry, SHEET_W, row_h, fill="#1C2129")
        c.hline(sx, ry + row_h - 1, SHEET_W, "#232931")
        c.text(col_x[0], ry + row_h / 2, str(frame), 10,
               "semibold" if current else "regular",
               INK100 if current else INK500, anchor="lm")

    drawings = [(1, 2, "A1", 0), (3, 2, "A2", 0), (5, 2, "A3", 0), (7, 4, "A4", 1),
                (11, 2, "A5", 0), (13, 2, "A6", 0), (15, 4, "A7", 0)]
    for start, length, label, col in drawings:
        ry = first + (start - 1) * row_h
        cx = col_x[2 + col] + 4
        if length > 1:
            c.rect(cx - 1, ry + 3, 1.6, length * row_h - 6, SLATE500)
        c.text(cx + 8, ry + row_h / 2, label, 10, "semibold",
               SLATE100 if start <= 7 < start + length else INK300, anchor="lm")
    c.text(col_x[3] + 8, first + 6 * row_h + row_h / 2, "dust", 9, "regular", INK500, anchor="lm")
    c.text(col_x[4] + 8, first + row_h / 2, "static", 9, "regular", INK500, anchor="lm")
    c.text(col_x[4] + 8, first + 12 * row_h + row_h / 2, "pan →", 9, "regular", INK500,
           anchor="lm")

    phy = first + 6 * row_h
    c.hline(sx, phy, SHEET_W, SLATE500, 1)

    status(c, [("FRAME", "7 / 24"), ("DRAWING", "A4"), ("HOLD", "4")],
           ["1000 × 750  ·  4:3", "on twos", "24 fps"])
    c.save("08-xsheet-1920x1200.png")


def settings():
    c = Canvas(bg=G850)
    c.rect(0, 0, W, 64, fill=G800)
    c.hline(0, 63, W)
    c.text(24, 32, "Settings", 20, "semibold", INK100, anchor="lm")
    c.icon_button(W - 56, 16, "x", 32)

    c.rect(0, 64, 300, H - 64, fill=G800)
    c.vline(299, 64, H - 64)
    sections = ["Interface", "Input", "Canvas", "Files", "About"]
    sy = 92
    for i, name in enumerate(sections):
        current = i == 0
        if current:
            c.rect(0, sy - 6, 300, 40, fill=SLATE700)
            c.rect(0, sy - 6, 2, 40, fill=SLATE300)
        c.text(28, sy + 14, name, 13, "medium" if current else "regular",
               SLATE100 if current else INK300, anchor="lm")
        sy += 44

    x = 336
    y = 96
    c.text(x, y, "INTERFACE", 10, "semibold", INK500, tracking=1.0)
    y += 26
    c.text(x, y, "Handedness", 14, "medium", INK100)
    c.text(x, y + 20, "Moves the tool rail and the size sliders to the other edge.", 11,
           "regular", INK500)
    c.segmented(x + 720, y - 4, 200, 32, ["Left", "Right"], 1)
    y += 56
    c.hline(x, y, 920)
    y += 18

    rows = [("Show size and opacity in the bar",
             "The two values an artist changes most, always in reach.", True),
            ("Full-screen gestures", "Pinch to fit, two-finger tap to undo.", False),
            ("Reduce animation", "Panels and sheets appear without easing.", False),
            ("Show frame numbers", "Numbers on the sheet and on the filmstrip.", True)]
    for label, detail, on in rows:
        c.text(x, y, label, 13, "medium", INK100)
        c.text(x, y + 18, detail, 11, "regular", INK500)
        c.toggle(x + 894, y + 4, on)
        y += 56
        c.hline(x, y - 10, 920)

    y += 14
    c.text(x, y, "INPUT", 10, "semibold", INK500, tracking=1.0)
    y += 26
    c.text(x, y, "Palm rejection delay", 13, "medium", INK100)
    c.slider(x, y + 34, 480, 0.5, None, "500 ms")
    c.text(x, y + 54, "Touch and hover are refused for this long after the stylus "
           "leaves the glass.", 11, "regular", INK500)
    c.text(x + 560, y, "Pressure curve", 13, "medium", INK100)
    c.rect(x + 560, y + 26, 360, 56, fill=G700, outline=LINE, radius=4)
    for k in range(1, 4):
        c.hline(x + 561, y + 26 + 56 * k / 4, 358, "#242A33")
    curve = [(x + 570 + i * 17, y + 74 - 40 * (i / 20.0) ** 0.8) for i in range(21)]
    c.line(curve, SLATE300, 2)
    for i in (0, 10, 20):
        c.circle(curve[i][0], curve[i][1], 3.2, fill=INK100)
    y += 96
    c.hline(x, y, 920)

    y += 18
    c.text(x, y, "CANVAS", 10, "semibold", INK500, tracking=1.0)
    y += 26
    c.text(x, y, "Default page", 13, "medium", INK100)
    c.text(x, y + 20, "Used when a new illustration is created without a preset.", 11,
           "regular", INK500)
    c.field(x + 620, y - 6, 140, 32, "", "3200 × 2400")
    c.field(x + 776, y - 6, 140, 32, "", "300 dpi")
    y += 54
    c.text(x, y, "Paper colour", 13, "medium", INK100)
    c.rect(x + 620, y - 6, 32, 32, fill=PAPER, outline=LINE, radius=2)
    c.text(x + 664, y + 10, "Paper white  #FBFAF7", 12, "regular", INK300)
    y += 44
    c.text(x, y, "Undo depth", 13, "medium", INK100)
    c.slider(x + 620, y + 8, 296, 0.5, None, "250 steps")
    y += 44
    c.hline(x, y, 920)

    c.hline(0, H - 64, W)
    c.rect(0, H - 64, W, 64, fill=G800)
    c.text(24, H - 32, "Settings are stored on the device; nothing leaves it.", 11,
           "regular", INK500, anchor="lm")
    c.button(W - 24 - 96, H - 50, 96, 32, "Done", "primary")
    c.save("09-settings-1920x1200.png")


def browser_shell(c: Canvas, subtitle="illustration · storyboard · animation"):
    c.rect(0, 0, W, 84, fill=G800)
    c.hline(0, 83, W)
    page_mark(c, 24, 32)
    c.text(56, 30, "Koma-San", 20, "semibold", INK100)
    c.text(56 + c.width_of("Koma-San", 20, "semibold") + 12, 38, subtitle, 11, "medium",
           INK500, tracking=0.4)
    return 84


def empty_state():
    c = Canvas(bg=G850)
    browser_shell(c)
    c.button(W - 24 - 168, 26, 168, 32, "New project", "primary")
    c.button(W - 24 - 168 - 12 - 148, 26, 148, 32, "Open project")

    # the invitation, in the upper half - the eye lands above the fold
    cx, cy = W / 2, 300
    c.rect(cx - 27, cy - 104, 54, 54, outline=INK700, radius=4)
    c.vline(cx - 9, cy - 102, 50, INK700)
    c.hline(cx - 25, cy - 78, 50, INK700)
    c.text(cx, cy - 16, "No projects yet", 20, "semibold", INK100, anchor="ma")
    c.text(cx, cy + 16, "Start an illustration, lay out a storyboard, or open a sheet and "
           "animate.", 12, "regular", INK500, anchor="ma")
    c.button(cx - 176, cy + 46, 172, 36, "New project", "primary")
    c.button(cx + 4, cy + 46, 168, 36, "Open project")

    # the recent region, present but empty: a place the list will be, not a void
    c.text(24, 470, "RECENT PROJECTS", 10, "semibold", INK500, tracking=1.0)
    rx, ry, rw, rh = 24, 492, W - 48, H - 492 - 72
    c.rect(rx, ry, rw, rh, fill=G800, outline=LINE, radius=6)
    c.text(rx + rw / 2, ry + rh / 2 - 10, "Nothing here yet", 13, "medium", INK300, anchor="ma")
    c.text(rx + rw / 2, ry + rh / 2 + 14,
           "A project appears here as soon as it is saved. Nothing is uploaded anywhere.",
           11, "regular", INK500, anchor="ma")
    c.save("10-empty-state-1920x1200.png")


def loading_state():
    c = Canvas(bg=G850)
    browser_shell(c)
    c.button(W - 24 - 168, 26, 168, 32, "New project", disabled=True)
    c.button(W - 24 - 168 - 12 - 148, 26, 148, 32, "Open project", disabled=True)
    c.text(48, 128, "RECENT PROJECTS", 10, "semibold", INK500, tracking=1.0)

    y = 156
    widths = [0.42, 0.30, 0.36]
    for i in range(4):
        c.rect(48, y, W - 96, 48, fill=G750, radius=4)
        c.rect(64, y + 14, 22, 22, fill=G700, radius=2)
        c.rect(96, y + 12, (W - 96) * widths[i % 3], 10, fill=G700, radius=2)
        c.rect(96, y + 28, (W - 96) * 0.22, 8, fill="#232830", radius=2)
        y += 58

    cy = 430
    c.rect(48, cy, W - 96, 96, fill=G800, outline=LINE, radius=6)
    c.text(72, cy + 28, "Opening  “Rooftop chase.koma”", 13, "medium", INK100)
    c.text(72, cy + 50, "Reading 12 pages  ·  3 layers each  ·  37.9 MB", 11, "regular", INK500)
    c.text(W - 72, cy + 30, "62%", 12, "semibold", SLATE100, anchor="ra")
    c.rect(72, cy + 70, W - 144, 2, fill=G600)
    c.rect(72, cy + 70, (W - 144) * 0.62, 2, fill=SLATE300)

    c.text(W / 2, cy + 130, "The window stays usable while this finishes; the canvas "
           "appears when the pages are ready.", 11, "regular", INK500, anchor="ma")
    c.save("11-loading-state-1920x1200.png")


def error_state():
    c = Canvas(bg=G850)
    browser_shell(c)
    c.button(W - 24 - 168, 26, 168, 32, "New project", "primary")
    c.button(W - 24 - 168 - 12 - 148, 26, 148, 32, "Open project")

    cy = 116
    c.rect(48, cy, W - 96, 132, fill=G800, outline=EMBER, radius=6)
    c.rect(48, cy, 3, 132, fill=EMBER, radius=1)
    c.icon("warn", 72, cy + 22, 20, EMBER, 1.5)
    c.text(104, cy + 30, "This file could not be opened", 15, "medium", INK100)
    c.text(104, cy + 56, "/storage/emulated/0/Documents/Rooftop chase.koma", 11, "regular",
           INK300)
    c.text(104, cy + 76, "It was written by a newer version of Koma-San (format 7). "
           "This build reads format 6.", 11, "regular", INK500)
    c.button(W - 96 - 148, cy + 84, 148, 32, "Choose another file")
    c.button(W - 96 - 148 - 10 - 84, cy + 84, 84, 32, "Retry", "primary")

    c.text(48, cy + 168, "RECENT PROJECTS", 10, "semibold", INK500, tracking=1.0)
    y = cy + 192
    recents = [("Rooftop chase", "/Documents/Rooftop chase.koma", "illustration", True),
               ("Bounce test", "/Documents/Bounce test.koma", "animation", False),
               ("SB — night bus", "/Documents/SB — night bus.koma", "storyboard", False)]
    for title, path, kind, broken in recents:
        if broken:
            c.rect(48, y, W - 96, 52, fill=G800, outline=EMBER, radius=2)
        c.rect(64, y + 14, 24, 24, fill=PAPER if not broken else G700,
               outline=LINE, radius=2)
        c.text(104, y + 22, title, 13, "medium", INK100)
        c.text(104 + c.width_of(title, 13, "medium") + 12, y + 22, path, 11, "regular",
               INK500)
        c.text(W - 64, y + 22, kind, 11, "regular", INK500, anchor="ra")
        if broken:
            c.text(W - 64, y + 38, "format not supported", 10, "medium", EMBER, anchor="ra")
        c.hline(48, y + 56, W - 96)
        y += 60

    c.text(W / 2, H - 64, "Nothing was changed and nothing was lost; the file was not "
           "opened.", 11, "regular", INK500, anchor="ma")
    c.save("12-error-state-1920x1200.png")


if __name__ == "__main__":
    import sys
    screens = {
        "01": illustration, "02": storyboard, "03": animate, "04": design_system,
        "05": new_project, "06": brush_studio, "07": page_manager, "08": xsheet,
        "09": settings, "10": empty_state, "11": loading_state, "12": error_state,
    }
    only = sys.argv[1:] or None
    for key, fn in screens.items():
        if only and key not in only:
            continue
        fn()
