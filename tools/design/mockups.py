"""Koma-San design mockups, drawn from the design tokens.

These are specifications, not screenshots: every rectangle, hairline and glyph is
positioned from the numbers in `Theme.js`, at the logical size the Redmi Pad SE
reports (1568 x 972). They exist so the layout can be argued about before it is
built, and so "does the canvas dominate?" has an answer that can be measured on
the image rather than felt in a meeting.

Run:  python3 tools/design/mockups.py
Out:  docs/design/mockups/*.png
"""

from __future__ import annotations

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

W, H = 1568, 972
CHROME_H = 44
RAIL_W = 56
STATUS_H = 32
PANEL_W = 272


def font(weight: str, size: int) -> ImageFont.FreeTypeFont:
    name = {"regular": "Inter-Regular", "medium": "Inter-Medium",
            "semibold": "Inter-SemiBold", "bold": "Inter-Bold"}[weight]
    return ImageFont.truetype(os.path.join(FONTS, name + ".ttf"), size)


class Canvas:
    def __init__(self, w=W, h=H, bg=G850):
        self.img = Image.new("RGB", (w, h), bg)
        self.d = ImageDraw.Draw(self.img)

    # -- primitives ---------------------------------------------------------
    def rect(self, x, y, w, h, fill=None, outline=None, radius=0, width=1):
        box = [x, y, x + w - 1, y + h - 1]
        if radius:
            self.d.rounded_rectangle(box, radius=radius, fill=fill,
                                     outline=outline, width=width)
        else:
            self.d.rectangle(box, fill=fill, outline=outline, width=width)

    def hline(self, x, y, w, color=LINE):
        self.d.line([(x, y), (x + w - 1, y)], fill=color)

    def vline(self, x, y, h, color=LINE):
        self.d.line([(x, y), (x, y + h - 1)], fill=color)

    def text(self, x, y, s, size=13, weight="regular", color=INK100, anchor="la",
             tracking=0):
        f = font(weight, size)
        if tracking:
            # letter-spacing by hand: micro labels read as labels, not as words
            cx = x
            total = sum(self.d.textlength(c, font=f) + tracking for c in s) - tracking
            if anchor == "ma":
                cx = x - total / 2
            elif anchor == "ra":
                cx = x - total
            for c in s:
                self.d.text((cx, y), c, font=f, fill=color, anchor="la")
                cx += self.d.textlength(c, font=f) + tracking
            return
        self.d.text((x, y), s, font=f, fill=color, anchor=anchor)

    def icon(self, name, x, y, size=20, color=INK300, stroke=1.5):
        """A 20 px icon in a 20 px box, 1.5 px stroke: one weight, one grid."""
        s = size
        p = s / 20.0
        w = max(1, round(stroke * p))
        d = self.d

        def L(x1, y1, x2, y2):
            d.line([(x + x1 * p, y + y1 * p), (x + x2 * p, y + y2 * p)],
                   fill=color, width=w)

        def R(x1, y1, x2, y2, r=0):
            d.rounded_rectangle([x + x1 * p, y + y1 * p, x + x2 * p, y + y2 * p],
                                radius=r * p, outline=color, width=w)

        def E(x1, y1, x2, y2, fill=False):
            d.ellipse([x + x1 * p, y + y1 * p, x + x2 * p, y + y2 * p],
                      outline=color if not fill else None, fill=color if fill else None,
                      width=w)

        def A(x1, y1, x2, y2, start, end):
            d.arc([x + x1 * p, y + y1 * p, x + x2 * p, y + y2 * p], start, end,
                  fill=color, width=w)

        if name == "brush":
            L(14, 3, 8, 9)
            d.polygon([(x + 8 * p, y + 9 * p), (x + 11.5 * p, y + 12.5 * p),
                       (x + 5 * p, y + 16 * p), (x + 4 * p, y + 15 * p)], outline=color)
            L(4, 16, 8, 12)
        elif name == "pencil":
            L(4, 16, 14, 6)
            L(12, 4, 16, 8)
            L(4, 16, 7, 15)
        elif name == "eraser":
            d.polygon([(x + 4 * p, y + 14 * p), (x + 11 * p, y + 4 * p),
                       (x + 17 * p, y + 9 * p), (x + 10 * p, y + 17 * p)], outline=color)
            L(7, 11, 13, 15)
        elif name == "lasso":
            E(4, 4, 16, 14)
            L(10, 14, 10, 17)
        elif name == "select":
            for (a, b) in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
                L(10 + a * 5, 10 + b * 5, 10 + a * 7, 10 + b * 5)
                L(10 + a * 5, 10 + b * 5, 10 + a * 5, 10 + b * 7)
            d.rectangle([x + 7 * p, y + 7 * p, x + 13 * p, y + 13 * p], outline=color, width=w)
        elif name == "shape":
            R(4, 5, 16, 15, r=1)
        elif name == "line":
            L(4, 16, 16, 4)
        elif name == "text":
            L(4, 5, 16, 5)
            L(10, 5, 10, 16)
            L(8, 16, 12, 16)
        elif name == "pan":
            L(10, 3, 10, 17)
            L(3, 10, 17, 10)
            for (ax, ay, dx, dy) in ((10, 3, 1, 1), (10, 17, 1, -1), (3, 10, 1, 1), (17, 10, -1, 1)):
                L(ax, ay, ax + dx * 3, ay + dy * 2)
        elif name == "zoom":
            E(4, 4, 14, 14)
            L(13, 13, 17, 17)
        elif name == "fit":
            for (ax, ay, dx, dy) in ((5, 5, 1, 1), (15, 5, -1, 1), (5, 15, 1, -1), (15, 15, -1, -1)):
                L(ax, ay, ax + dx * 3, ay)
                L(ax, ay, ax, ay + dy * 3)
        elif name == "layers":
            d.polygon([(x + 10 * p, y + 3 * p), (x + 17 * p, y + 7 * p),
                       (x + 10 * p, y + 11 * p), (x + 3 * p, y + 7 * p)], outline=color)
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
            d.polygon([(x + 6 * p, y + 4 * p), (x + 16 * p, y + 10 * p),
                       (x + 6 * p, y + 16 * p)], fill=color)
        elif name == "pause":
            d.rectangle([x + 6 * p, y + 4 * p, x + 8 * p, y + 16 * p], fill=color)
            d.rectangle([x + 12 * p, y + 4 * p, x + 14 * p, y + 16 * p], fill=color)
        elif name == "plus":
            L(10, 4, 10, 16)
            L(4, 10, 16, 10)
        elif name == "minus":
            L(4, 10, 16, 10)
        elif name == "menu":
            for yy in (6, 10, 14):
                E(9, yy - 1, 11, yy + 1, fill=True)
        elif name == "grid":
            R(4, 4, 16, 16, r=1)
            L(10, 4, 10, 16)
            L(4, 10, 16, 10)
        elif name == "eye":
            A(3, 6, 17, 16, 0, 180)
            A(3, 4, 17, 14, 180, 360)
            E(8.5, 8.5, 11.5, 11.5, fill=True)
        elif name == "lock":
            R(5, 9, 15, 17, r=1)
            A(7, 3, 13, 11, 180, 360)
        elif name == "gear":
            E(6, 6, 14, 14)
            for ang in range(0, 360, 45):
                import math
                a = math.radians(ang)
                L(10 + 5 * math.cos(a), 10 + 5 * math.sin(a),
                  10 + 7 * math.cos(a), 10 + 7 * math.sin(a))
        elif name == "trash":
            L(4, 6, 16, 6)
            R(6, 6, 14, 17, r=1)
            L(8, 4, 12, 4)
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
        else:
            raise KeyError(name)

    def icon_button(self, x, y, name, size=32, state="rest", icon=20, icon_color=None):
        if state == "active":
            self.rect(x, y, size, size, fill=SLATE700, radius=4)
        elif state == "pressed":
            self.rect(x, y, size, size, fill=G550, radius=4)
        elif state == "hover":
            self.rect(x, y, size, size, fill=G650, radius=4)
        col = icon_color or (SLATE100 if state == "active" else INK300 if state == "rest" else INK100)
        self.icon(name, x + (size - icon) / 2, y + (size - icon) / 2, icon, col)

    def button(self, x, y, w, h, label, variant="secondary", size=12, icon_name=None):
        if variant == "primary":
            self.rect(x, y, w, h, fill=SLATE300, radius=4)
            color = G900
        elif variant == "ghost":
            color = INK300
        else:
            self.rect(x, y, w, h, fill=G700, outline=LINE, radius=4)
            color = INK100
        f = font("medium", size)
        tw = self.d.textlength(label, font=f)
        total = tw + (20 if icon_name else 0)
        tx = x + (w - total) / 2
        if icon_name:
            self.icon(icon_name, tx, y + (h - 16) / 2, 16, color, 1.4)
            tx += 20
        self.d.text((tx, y + h / 2), label, font=f, fill=color, anchor="lm")

    def slider(self, x, y, w, value, label=None, value_text=None):
        """4 px track, accent fill, 14 px knob, value aligned right."""
        self.rect(x, y - 2, w, 4, fill=G600, radius=2)
        self.rect(x, y - 2, max(4, w * value), 4, fill=SLATE300, radius=2)
        kx = x + w * value
        self.d.ellipse([kx - 7, y - 7, kx + 7, y + 7], fill=INK100)
        if label:
            self.text(x, y - 24, label, 11, "medium", INK500, tracking=0.4)
        if value_text:
            self.text(x + w, y - 24, value_text, 12, "semibold", INK100, anchor="ra")

    def save(self, name):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, name)
        self.img.save(path)
        print(path, self.img.size)


# --- shared chrome ----------------------------------------------------------
WORKSPACES = ["Illustration", "Storyboard", "Animate"]


def chrome(c: Canvas, active: int, doc="Untitled", page="Page 1", dirty=True, right_extra=None):
    c.rect(0, 0, W, CHROME_H, fill=G800)
    c.hline(0, CHROME_H - 1, W)

    # Mark: the app's own glyph, a film frame with a broken corner.
    c.rect(14, 12, 20, 20, fill=None, outline=INK300, radius=2)
    c.d.line([(24, 12), (24, 22)], fill=INK300, width=1)
    c.d.line([(14, 22), (34, 22)], fill=INK300, width=1)

    # Segmented workspace control: a strip, not three pills.
    x = 52
    sw = [104, 100, 88]
    total = sum(sw)
    c.rect(x, 8, total, 28, fill=G700, radius=4)
    seg_x = x
    for i, (label, wdt) in enumerate(zip(WORKSPACES, sw)):
        if i:
            c.vline(seg_x, 12, 20, LINE)
        if i == active:
            c.rect(seg_x + 1, 9, wdt - 2, 26, fill=G650, radius=3)
            c.rect(seg_x + 1, 9, wdt - 2, 26, fill=None, outline=None, radius=3)
            c.d.line([(seg_x + 12, 34), (seg_x + wdt - 12, 34)], fill=SLATE300, width=2)
        c.text(seg_x + wdt / 2, 22, label, 12,
               "semibold" if i == active else "medium",
               INK100 if i == active else INK500, anchor="mm")
        seg_x += wdt

    # Document identity: name, dirty mark, page.
    dx = x + total + 20
    c.text(dx, 22, doc, 13, "medium", INK100, anchor="lm")
    nw = c.d.textlength(doc, font=font("medium", 13))
    if dirty:
        c.d.ellipse([dx + nw + 8, 18, dx + nw + 13, 23], fill=AMBER)
    c.text(dx + nw + (22 if dirty else 12), 22, page, 12, "regular", INK500, anchor="lm")

    # Right cluster: history, brush in hand, layers, menu.
    rx = W - 14
    c.icon_button(rx - 32, 6, "menu", 32)
    rx -= 44
    c.icon_button(rx - 32, 6, "layers", 32)
    rx -= 44
    if right_extra:
        right_extra(rx - 32)
        rx -= 40

    # Brush, size and opacity: three fields that are always in reach and are
    # adjusted by dragging them where they are - no panel, no dialog.
    op_w = 68
    c.rect(rx - op_w, 8, op_w, 28, fill=G700, radius=4)
    c.text(rx - op_w / 2, 22, "100%", 12, "semibold", INK100, anchor="mm")
    rx -= op_w + 6
    sz_w = 82
    c.rect(rx - sz_w, 8, sz_w, 28, fill=G700, radius=4)
    c.text(rx - sz_w / 2, 22, "4.0 px", 12, "semibold", INK100, anchor="mm")
    rx -= sz_w + 6
    name_w = 132
    c.rect(rx - name_w, 8, name_w, 28, fill=G700, radius=4)
    c.icon("brush", rx - name_w + 9, 14, 16, SLATE100, 1.4)
    c.text(rx - name_w + 32, 22, "Ink pen", 12, "medium", INK100, anchor="lm")
    rx -= name_w + 12
    c.icon_button(rx - 32, 6, "redo", 32, icon_color=INK700)
    rx -= 36
    c.icon_button(rx - 32, 6, "undo", 32)


def rail(c: Canvas, tools, active=0, bottom=True):
    c.rect(0, CHROME_H, RAIL_W, H - CHROME_H - STATUS_H, fill=G850)
    c.vline(RAIL_W - 1, CHROME_H, H - CHROME_H - STATUS_H)
    y = CHROME_H + 8
    for i, name in enumerate(tools):
        if name == "-":
            c.hline(12, y + 6, RAIL_W - 24, LINE)
            y += 13
            continue
        x = 8
        if i == active:
            c.rect(x, y, 40, 40, fill=SLATE700, radius=4)
            c.rect(0, y + 4, 2, 32, fill=SLATE300)
            c.icon(name, x + 10, y + 10, 20, SLATE100, 1.5)
        else:
            c.icon(name, x + 10, y + 10, 20, INK500, 1.5)
        y += 44
    if bottom:
        # Foreground / background colour: two overlapping squares, no gloss.
        by = H - STATUS_H - 56
        c.rect(12, by + 12, 24, 24, fill=G650, outline=LINE, radius=2)
        c.rect(20, by + 4, 24, 24, fill=PAPER, outline=G600, radius=2)



def brush_hud(c: Canvas, x, y, size_value=0.42, size_text="4.0 px",
              opacity_value=1.0, opacity_text="100%"):
    """Size and opacity without a panel: a small, always-there cluster at the foot
    of the canvas. Procreate puts these in a sidebar because a hand is always
    there; we keep the values and give the width back to the page."""
    w, h = 244, 96
    c.rect(x, y, w, h, fill=G700, outline=LINE, radius=6)
    track_w = w - 28
    for i, (label, value, text) in enumerate([("SIZE", size_value, size_text),
                                              ("OPACITY", opacity_value, opacity_text)]):
        ty = y + 26 + i * 40
        c.text(x + 14, ty - 12, label, 10, "semibold", INK500, tracking=1.0)
        c.text(x + w - 14, ty - 12, text, 11, "semibold", INK100, anchor="ra")
        c.rect(x + 14, ty - 2, track_w, 4, fill=G600, radius=2)
        c.rect(x + 14, ty - 2, max(4, track_w * value), 4, fill=SLATE300, radius=2)
        kx = x + 14 + track_w * value
        c.d.ellipse([kx - 6, ty - 6, kx + 6, ty + 6], fill=INK100)


def status(c: Canvas, left_items, right_items):
    y = H - STATUS_H
    c.rect(0, y, W, STATUS_H, fill=G800)
    c.hline(0, y, W)
    x = 14
    for label, value in left_items:
        c.text(x, y + STATUS_H / 2, label, 11, "medium", INK700, anchor="lm", tracking=0.4)
        x += c.d.textlength(label, font=font("medium", 11)) + 8
        c.text(x, y + STATUS_H / 2, value, 11, "semibold", INK300, anchor="lm")
        x += c.d.textlength(value, font=font("semibold", 11)) + 22
    x = W - 14
    for value in reversed(right_items):
        c.text(x, y + STATUS_H / 2, value, 11, "medium", INK500, anchor="rm")
        x -= c.d.textlength(value, font=font("medium", 11)) + 22


def artboard(c: Canvas, x, y, w, h):
    """The page: warm paper, one hairline, no shadow theatre."""
    c.rect(x - 1, y - 1, w + 2, h + 2, fill=PAPER_EDGE)
    c.rect(x, y, w, h, fill=PAPER)


# --- 1. Illustration --------------------------------------------------------

def illustration():
    c = Canvas(bg=G850)
    chrome(c, 0, "Rooftop chase", "Page 1", dirty=True)
    rail(c, ["brush", "pencil", "eraser", "-", "select", "lasso", "shape", "text",
             "-", "pan", "zoom", "-", "grid"], active=0)

    ax, ay = RAIL_W, CHROME_H
    aw, ah = W - RAIL_W, H - CHROME_H - STATUS_H
    c.rect(ax, ay, aw, ah, fill=G900)

    # The page fits the space the panel leaves free: an open panel covers the
    # backdrop, never the artwork.
    pw, ph = 1010, 758
    px = ax + (aw - PANEL_W - pw) / 2
    py = ay + (ah - ph) / 2
    artboard(c, px, py, pw, ph)

    # Artwork in progress: construction lines under ink, the way a drawing is
    # actually built. Nothing decorative, nothing that is not a stroke.
    d = c.d
    d.line([(px + 110, py + 580), (px + 900, py + 566)], fill="#D8D2C6", width=2)
    d.arc([px + 280, py + 110, px + 660, py + 490], 0, 360, fill="#D8D2C6", width=2)
    ink = "#23272E"
    pts = [(px + 235, py + 572), (px + 315, py + 440), (px + 405, py + 392),
           (px + 490, py + 420), (px + 528, py + 306), (px + 604, py + 278),
           (px + 680, py + 316), (px + 718, py + 440), (px + 812, py + 486),
           (px + 888, py + 562)]
    d.line(pts, fill=ink, width=4, joint="curve")
    d.line([(px + 282, py + 572), (px + 234, py + 652)], fill=ink, width=3)
    d.line([(px + 528, py + 306), (px + 442, py + 240)], fill=ink, width=3)
    d.arc([px + 660, py + 560, px + 754, py + 646], 20, 340, fill=ink, width=3)

    # The right panel: brush values and layers, over the canvas, never beside it.
    px0 = W - PANEL_W
    c.rect(px0, ay, PANEL_W, ah, fill=G750)
    c.vline(px0, ay, ah)
    ix, iw = px0 + 16, PANEL_W - 32

    c.text(ix, ay + 18, "BRUSH", 11, "semibold", INK500, tracking=1.0)
    c.rect(ix, ay + 36, iw, 40, fill=G700, radius=4)
    c.rect(ix + 10, ay + 46, 20, 20, fill=None, outline=SLATE300, radius=10)
    c.text(ix + 40, ay + 56, "Ink pen", 12, "semibold", INK100, anchor="lm")
    c.icon("chevron-down", ix + iw - 26, ay + 48, 16, INK500, 1.4)

    c.button(ix, ay + 88, iw, 32, "Brush Studio", "secondary", 12, "gear")

    c.hline(ix, ay + 140, iw)
    c.text(ix, ay + 158, "LAYERS", 11, "semibold", INK500, tracking=1.0)
    c.icon_button(ix + iw - 96, ay + 148, "plus", 28)
    c.icon_button(ix + iw - 64, ay + 148, "copy", 28)
    c.icon_button(ix + iw - 32, ay + 148, "trash", 28)

    rows = [("Line art", True, True), ("Colour", True, False), ("Sketch", False, False)]
    ry = ay + 190
    for i, (name, visible, locked) in enumerate(rows):
        if i == 0:
            c.rect(ix - 8, ry, iw + 16, 40, fill=G700)
            c.rect(ix - 8, ry, 2, 40, fill=SLATE300)
        c.rect(ix, ry + 8, 24, 24, fill=PAPER if i == 0 else (G600 if i == 1 else G650),
               outline=LINE, radius=2)
        c.text(ix + 34, ry + 20, name, 12, "medium" if i == 0 else "regular",
               INK100 if visible else INK700, anchor="lm")
        c.icon("eye", ix + iw - 44, ry + 10, 20, INK500 if visible else INK700, 1.4)
        if locked:
            c.icon("lock", ix + iw - 20, ry + 10, 20, INK500, 1.4)
        ry += 42
    c.text(ix, ry + 14, "\uFF0B  New layer", 12, "medium", INK500)

    status(c, [("ZOOM", "36%"), ("ROTATION", "0°"), ("PAGE", "1 / 1")],
           ["3200 × 2400", "RGB", "56 px / 100%"])
    c.save("01-illustration-1568x972.png")


# --- 2. Storyboard ----------------------------------------------------------

def storyboard():
    c = Canvas(bg=G850)
    chrome(c, 1, "Rooftop chase", "Board 3 of 24", dirty=False)
    rail(c, ["select", "shape", "line", "text", "-", "pan", "zoom", "-", "grid"],
         active=0)

    ax, ay = RAIL_W, CHROME_H
    aw, ah = W - RAIL_W, H - CHROME_H - STATUS_H
    c.rect(ax, ay, aw, ah, fill=G900)

    pw, ph = 1152, 648
    px = ax + (aw - pw) / 2 - 40
    py = ay + 96
    c.text(px, py - 26, "SB-03", 11, "semibold", INK500, tracking=1.0)
    c.text(px + pw, py - 26, "2.0 s  ·  16:9", 11, "medium", INK500, anchor="ra")
    artboard(c, px, py, pw, ph)

    # A board: two panels of rough line work, camera move arrow in the margin.
    ink = "#23272E"
    d = c.d
    d.rectangle([px + 40, py + 40, px + pw / 2 - 20, py + ph - 60], outline="#C9C3B8", width=2)
    d.rectangle([px + pw / 2 + 20, py + 40, px + pw - 40, py + ph - 60], outline="#C9C3B8", width=2)
    d.line([(px + 90, py + 380), (px + 380, py + 360), (px + 470, py + 250)], fill=ink, width=3)
    d.line([(px + 180, py + 380), (px + 180, py + 470)], fill=ink, width=3)
    d.arc([px + 300, py + 180, px + 420, py + 300], 200, 340, fill=ink, width=3)
    d.line([(px + 620, py + 380), (px + 900, py + 370)], fill=ink, width=3)
    d.arc([px + 700, py + 200, px + 820, py + 320], 180, 360, fill=ink, width=3)

    # Page strip: the browser collapsed to what a thumb needs.
    sy = H - STATUS_H - 104
    c.rect(ax, sy, aw, 104, fill=G800)
    c.hline(ax, sy, aw)
    c.text(ax + 16, sy + 52, "PAGES", 11, "semibold", INK500, anchor="lm", tracking=1.0)
    tx = ax + 80
    for i in range(7):
        tw, th = 112, 63
        if i == 2:
            c.rect(tx - 2, sy + 18, tw + 4, th + 4, fill=SLATE300, radius=3)
        c.rect(tx, sy + 20, tw, th, fill=PAPER)
        if i == 2:
            c.rect(tx, sy + 20, tw, th, fill=None, outline=None)
        c.text(tx + 6, sy + 24, "%02d" % (i + 1), 9, "semibold", "#9C968B", anchor="la")
        d.line([(tx + 14, sy + 60), (tx + tw - 16, sy + 58)], fill="#C9C3B8", width=1)
        tx += tw + 14
    c.icon_button(W - 226, sy + 36, "chevron-left", 32)
    c.icon_button(W - 186, sy + 36, "chevron-right", 32)
    c.text(W - 100, sy + 52, "24 pages", 11, "medium", INK500, anchor="rm")
    c.text(W - 16, sy + 52, "2.0 s", 11, "semibold", INK300, anchor="rm")

    status(c, [("SCENE", "3"), ("SHOT", "3B"), ("DURATION", "2.0 s")],
           ["1 board selected", "24 boards", "16:9"])
    c.save("02-storyboard-1568x972.png")


# --- 3. Animate -------------------------------------------------------------

def animate():
    c = Canvas(bg=G850)
    chrome(c, 2, "Rooftop chase", "Scene 3 · A", dirty=True)
    rail(c, ["brush", "pencil", "eraser", "-", "onion", "pan", "zoom", "-", "grid"],
         active=0)

    ax, ay = RAIL_W, CHROME_H
    aw, ah = W - RAIL_W, H - CHROME_H - STATUS_H
    c.rect(ax, ay, aw, ah, fill=G900)

    sheet_w = 660
    pw, ph = 620, 465
    px = ax + (aw - sheet_w - pw) / 2
    py = ay + (ah - ph) / 2 - 20
    artboard(c, px, py, pw, ph)
    d = c.d
    ink = "#23272E"
    d.line([(px + 60, py + 372), (px + 560, py + 360)], fill=ink, width=3)
    d.arc([px + 236, py + 96, px + 320, py + 180], 0, 360, fill=ink, width=3)
    d.line([(px + 278, py + 180), (px + 272, py + 292)], fill=ink, width=3)
    d.line([(px + 272, py + 292), (px + 236, py + 360)], fill=ink, width=3)
    d.line([(px + 272, py + 292), (px + 316, py + 360)], fill=ink, width=3)
    d.line([(px + 276, py + 210), (px + 214, py + 246)], fill=ink, width=3)
    d.line([(px + 276, py + 210), (px + 342, py + 184)], fill=ink, width=3)

    c.text(px, py - 24, "DRAWING A-12", 11, "semibold", INK500, tracking=1.0)
    c.text(px + pw, py - 24, "onion skin on", 11, "medium", SLATE100, anchor="ra")

    # The X-sheet: a session over the canvas, columns where columns belong.
    sx = W - sheet_w
    c.rect(sx, ay, sheet_w, ah, fill=G750)
    c.vline(sx, ay, ah)

    c.text(sx + 16, ay + 20, "EXPOSURE SHEET", 11, "semibold", INK500, tracking=1.0)
    c.text(sx + sheet_w - 16, ay + 20, "24 fps", 11, "medium", INK300, anchor="ra")

    head = ay + 44
    c.hline(sx, head, sheet_w)
    c.text(sx + 16, head + 18, "FRAME", 10, "semibold", INK700, tracking=1.0)
    cols = ["A", "B", "C"]
    col_x = [sx + 78, sx + 238, sx + 398]
    col_w = 152
    for name, cx in zip(cols, col_x):
        c.text(cx + col_w / 2, head + 18, name, 11, "semibold", INK300, anchor="mm")
    c.text(sx + sheet_w - 16, head + 18, "", 10, "medium", INK700, anchor="ra")
    c.hline(sx, head + 32, sheet_w)
    for cx0 in (col_x[1] - 18, col_x[2] - 18):
        c.vline(cx0, head + 2, 24 * 30 + 30, "#232A33")

    row_h = 30
    top = head + 33
    for r in range(24):
        y = top + r * row_h
        frame = r + 1
        if frame == 12:
            c.rect(sx, y, sheet_w, row_h, fill=SLATE700)
            c.rect(sx, y, 2, row_h, fill=SLATE300)
        elif r % 2 == 1:
            c.rect(sx, y, sheet_w, row_h, fill="#1C2129")
        c.hline(sx, y + row_h - 1, sheet_w, "#232A33")
        c.text(sx + 16, y + row_h / 2, str(frame), 11, "medium",
               INK300 if frame % 6 == 0 else INK700, anchor="lm")

    # Drawings and holds: a number where a drawing starts, a bracket where it is
    # held. That is the whole visual language of an exposure sheet.
    cells = {
        "A": [(1, 2), (3, 4), (7, 2), (9, 3), (12, 4), (16, 2), (18, 2), (20, 4)],
        "B": [(1, 6), (7, 5), (12, 4), (16, 8)],
        "C": [(12, 4), (16, 8)],
    }
    # A hold is a rule, not a box: the label sits on the frame the drawing starts,
    # and a single vertical line says how long it is exposed for. That is how a
    # paper exposure sheet reads, and it stays readable at a glance.
    for name, cx in zip(cols, col_x):
        for (start, length) in cells[name]:
            y = top + (start - 1) * row_h
            hgt = length * row_h
            live = start == 12
            c.d.line([(cx + 6, y + 4), (cx + 6, y + hgt - 6)],
                     fill=SLATE300 if live else "#39424E", width=2 if live else 1)
            c.text(cx + 14, y + row_h / 2 - 1, "%s-%d" % (name, start), 11, "semibold",
                   SLATE100 if live else INK300, anchor="lm")
            if length > 1:
                c.text(cx + 14, y + hgt - 12, "hold %d" % length, 9, "regular",
                       "#4E6A88" if live else INK700, anchor="lm")

    # Contextual exposure operations: only what the selected cell can do.
    oy = top + 24 * row_h + 14
    c.text(sx + 16, oy, "A-12", 12, "semibold", INK100)
    c.text(sx + 60, oy, "held 4 frames", 11, "regular", INK500)
    c.button(sx + 16, oy + 26, 92, 30, "Extend", "secondary", 12)
    c.button(sx + 114, oy + 26, 108, 30, "Insert", "secondary", 12)
    c.button(sx + 228, oy + 26, 92, 30, "Copy", "secondary", 12)

    # Frame bar: the transport stays small and stays put.
    fy = H - STATUS_H - 48
    c.rect(ax, fy, aw - sheet_w, 48, fill=G800)
    c.hline(ax, fy, aw - sheet_w)
    c.icon_button(ax + 12, fy + 8, "chevron-left", 32)
    c.icon_button(ax + 48, fy + 8, "play", 32)
    c.icon_button(ax + 84, fy + 8, "chevron-right", 32)
    c.text(ax + 130, fy + 24, "12 / 48", 12, "semibold", INK100, anchor="lm")
    c.text(ax + 200, fy + 24, "24 fps", 11, "medium", INK500, anchor="lm")
    c.text(ax + 268, fy + 24, "COLUMN", 10, "semibold", INK700, anchor="lm", tracking=1.0)
    c.text(ax + 330, fy + 24, "A", 12, "semibold", INK300, anchor="lm")

    status(c, [("FRAME", "12"), ("COLUMN", "A"), ("DRAWING", "A-12")],
           ["24 fps", "48 frames", "onion 1 · 1"])
    c.save("03-animate-1568x972.png")


# --- 4. The design system sheet --------------------------------------------

def design_system():
    """A spec sheet, not a screen: tokens, type, components and states in one
    place so the build can be checked against the design instead of recalled."""
    c = Canvas(1568, 1010, bg=G850)

    c.rect(0, 0, 1568, 56, fill=G800)
    c.hline(0, 55, 1568)
    c.text(32, 28, "Koma-San  ·  design system", 15, "semibold", INK100, anchor="lm")
    c.text(1536, 28, "graphite surfaces  ·  one slate accent  ·  Inter  ·  4 px grid", 11,
           "medium", INK500, anchor="rm")

    def section(x, y, label, rule=True):
        c.text(x, y, label.upper(), 10, "semibold", INK700, tracking=1.2)
        if rule:
            c.hline(x, y + 16, 456, "#20252D")
        return y + 34

    # ---- column A: colour and type ----------------------------------------
    y = section(32, 88, "surfaces  ·  8 steps of one graphite")
    surfaces = [("g900", G900, "canvas backdrop"), ("g850", G850, "window"),
                ("g800", G800, "chrome bar"), ("g750", G750, "panel"),
                ("g700", G700, "raised"), ("g650", G650, "control"),
                ("g600", G600, "control hover"), ("line", LINE, "hairline")]
    for i, (name, col, note) in enumerate(surfaces):
        x = 32 + (i % 4) * 108
        yy = y + (i // 4) * 92
        c.rect(x, yy, 96, 44, fill=col, outline=LINE)
        c.text(x, yy + 52, name, 10, "medium", INK300)
        c.text(x, yy + 66, col, 10, "regular", INK700)

    y = section(32, y + 196, "ink and accent  ·  contrast on g750")
    inks = [("ink100", INK100, "14.5:1  body"), ("ink300", INK300, "8.8:1  secondary"),
            ("ink500", INK500, "5.4:1  tertiary"), ("ink700", INK700, "3.1:1  disabled"),
            ("slate100", SLATE100, "9.0:1  on wash"), ("slate300", SLATE300, "5.8:1  accent"),
            ("slate700", SLATE700, "selection wash"), ("ember", EMBER, "4.5:1  destructive"),
            ("amber", AMBER, "6.5:1  unsaved"), ("moss", MOSS, "5.8:1  confirmed")]
    for i, (name, col, note) in enumerate(inks):
        x = 32 + (i % 5) * 92
        yy = y + (i // 5) * 92
        c.rect(x, yy, 80, 44, fill=col, outline=LINE)
        c.text(x, yy + 52, name, 10, "medium", INK300)
        c.text(x, yy + 66, note.split()[0], 10, "regular", INK700)

    y = section(32, y + 196, "type  ·  inter, five sizes, three weights")
    types = [("20", "600", "Workspace title", 20, "semibold", INK100),
             ("15", "600", "Section heading", 15, "semibold", INK100),
             ("13", "400", "Body and layer names", 13, "regular", INK300),
             ("12", "500", "Buttons and tabs", 12, "medium", INK300),
             ("11", "500", "Micro labels, values", 11, "medium", INK500)]
    for size, weight, sample, px, wt, col in types:
        c.text(32, y + 10, f"{size} / {weight}", 10, "medium", INK700, anchor="lm")
        c.text(120, y + 10, sample, px, wt, col, anchor="lm",
               tracking=0.5 if px == 11 else 0)
        c.hline(32, y + 26, 456, "#1C2129")
        y += 34

    section(32, y + 6, "icons  ·  20 px box, 1.5 px stroke, one weight")
    names = ["brush", "pencil", "eraser", "lasso", "select", "shape", "text", "line",
             "pan", "zoom", "fit", "grid", "layers", "frame", "onion", "swap", "undo",
             "redo", "play", "pause", "plus", "minus", "menu", "eye", "lock", "gear",
             "trash", "copy", "check", "chevron-left", "chevron-right", "chevron-down"]
    for i, name in enumerate(names):
        c.icon(name, 32 + (i % 16) * 30, y + 50 + (i // 16) * 36, 20, INK500, 1.5)

    # ---- column B: components --------------------------------------------
    bx = 552
    y = section(bx, 88, "buttons  ·  32 px, 4 px radius, no capsules")
    c.button(bx, y, 104, 32, "Primary", "primary")
    c.button(bx + 116, y, 116, 32, "Secondary", "secondary")
    c.button(bx + 244, y, 88, 32, "Ghost", "ghost")
    c.rect(bx + 344, y, 104, 32, fill=G700, outline=LINE, radius=4)
    c.text(bx + 396, y + 16, "Disabled", 12, "medium", INK700, anchor="mm")

    y = section(bx, y + 66, "icon buttons  ·  32 px square, 20 px icon")
    for i, state in enumerate(["rest", "hover", "active", "pressed"]):
        c.icon_button(bx + i * 44, y, "brush", 32, state)
        c.text(bx + i * 44 + 16, y + 44, state, 10, "regular", INK700, anchor="ma")

    y = section(bx, y + 84, "segmented workspace control  ·  28 px")
    c.rect(bx, y, 292, 28, fill=G700, radius=4)
    for i, label in enumerate(["Illustration", "Storyboard", "Animate"]):
        widths = [104, 100, 88]
        sx = bx + sum(widths[:i])
        if i:
            c.vline(sx, y + 4, 20, LINE)
        if i == 0:
            c.rect(sx + 1, y + 1, widths[i] - 2, 26, fill=G650, radius=3)
            c.d.line([(sx + 12, y + 26), (sx + widths[i] - 12, y + 26)],
                     fill=SLATE300, width=2)
        c.text(sx + widths[i] / 2, y + 14, label, 12,
               "semibold" if i == 0 else "medium",
               INK100 if i == 0 else INK500, anchor="mm")

    y = section(bx, y + 68, "sliders  ·  4 px track, 14 px knob")
    c.slider(bx + 8, y + 34, 260, 0.35, "SIZE", "4.0 px")
    c.slider(bx + 8, y + 96, 260, 0.8, "OPACITY", "80%")

    y = section(bx, y + 142, "fields  ·  32 px, hairline, accent focus ring")
    c.rect(bx, y, 220, 32, fill=G800, outline=LINE, radius=4)
    c.text(bx + 10, y + 16, "/Projects/rooftop.koma", 12, "regular", INK300, anchor="lm")
    c.rect(bx + 236, y, 220, 32, fill=G800, outline=SLATE300, radius=4)
    c.text(bx + 246, y + 16, "focused field", 12, "regular", INK100, anchor="lm")

    y = section(bx, y + 66, "list rows  ·  40 px, 2 px accent edge, 24 px thumbnail")
    c.rect(bx, y, 456, 40, fill=G700)
    c.rect(bx, y, 2, 40, fill=SLATE300)
    c.rect(bx + 14, y + 8, 24, 24, fill=PAPER, outline=LINE, radius=2)
    c.text(bx + 48, y + 20, "Line art", 12, "medium", INK100, anchor="lm")
    c.icon("eye", bx + 396, y + 10, 20, INK500, 1.4)
    c.icon("lock", bx + 424, y + 10, 20, INK500, 1.4)
    c.rect(bx, y + 42, 456, 40, fill=None)
    c.rect(bx + 14, y + 50, 24, 24, fill=G600, outline=LINE, radius=2)
    c.text(bx + 48, y + 62, "Colour", 12, "regular", INK300, anchor="lm")
    c.icon("eye", bx + 396, y + 52, 20, INK500, 1.4)

    # ---- column C: states, dialog, rules ---------------------------------
    cx = 1044
    y = section(cx, 88, "states  ·  rest / hover / selected / disabled")
    rows = [("Selected tool", SLATE700, SLATE100, SLATE300),
            ("Active layer row", G700, INK100, SLATE300),
            ("Hovered control", G650, INK100, None),
            ("Pressed control", G550, INK100, None),
            ("Disabled", G700, INK700, None)]
    for i, (label, fill, ink, edge) in enumerate(rows):
        yy = y + i * 36
        c.rect(cx, yy, 456, 30, fill=fill, radius=4)
        if edge:
            c.rect(cx, yy + 4, 2, 22, fill=edge)
        c.text(cx + 12, yy + 15, label, 12, "medium", ink, anchor="lm")

    y = section(cx, y + 216, "dialog  ·  8 px radius, raised surface")
    c.rect(cx, y, 456, 176, fill=G700, outline=LINE, radius=8)
    c.text(cx + 20, y + 22, "Save your changes?", 15, "semibold", INK100)
    c.text(cx + 20, y + 46, "This project has changes that are not saved.", 12,
           "regular", INK300)
    c.hline(cx, y + 116, 456, LINE)
    c.button(cx + 212, y + 128, 84, 32, "Cancel", "ghost")
    c.button(cx + 300, y + 128, 92, 32, "Discard", "secondary")
    c.button(cx + 396, y + 128, 60, 32, "Save", "primary")

    y = section(cx, y + 208, "spacing  ·  2 · 4 · 6 · 8 · 12 · 16 · 24 · 32")
    x = cx
    for sp in [2, 4, 6, 8, 12, 16, 24, 32]:
        c.rect(x, y, sp, 20, fill=SLATE700, outline=SLATE300)
        c.text(x, y + 26, str(sp), 10, "medium", INK700)
        x += sp + 24

    y = section(cx, y + 60, "radii  ·  0 chrome · 2 swatch · 4 control · 6 panel · 8 sheet")
    x = cx
    for r in [0, 2, 4, 6, 8]:
        c.rect(x, y, 48, 26, fill=G700, outline=LINE, radius=r)
        c.text(x + 24, y + 32, str(r), 10, "medium", INK700, anchor="ma")
        x += 60

    y = section(cx, y + 66, "layout rules")
    rules = ["Canvas is the subject: chrome never exceeds 44 px, rail 56 px.",
             "A panel covers the canvas; it never takes its width.",
             "One accent, used for the active tool, the selection and focus.",
             "Touch targets are 40 px minimum, 48 px for primary transport.",
             "Numbers are semibold and tabular; labels are medium and quiet.",
             "No shadow: separation is a hairline and one step of surface."]
    yy = y
    for rule in rules:
        c.d.ellipse([cx, yy + 6, cx + 4, yy + 10], fill=SLATE500)
        c.text(cx + 14, yy, rule, 11, "regular", INK300)
        yy += 22

    c.save("04-design-system.png")


if __name__ == "__main__":
    illustration()
    storyboard()
    animate()
    design_system()

