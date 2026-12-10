#!/usr/bin/env python3
"""Koma-San mobile UX - wireframes and interaction diagrams, as code.

    python3 tools/design/make_wireframes.py

Writes PNGs into docs/design/wireframes/. Every image is generated from the
geometry below, so a reviewer can change a number and regenerate rather than
redraw: the design stays editable, and a wireframe cannot drift from the
document that cites it.

Requires Pillow (`pip install pillow`). Nothing here is part of the product
build; it exists so the design deliverables are reproducible.
"""

from __future__ import annotations

import math
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "docs", "design", "wireframes"))

# --- palette (the application's own, docs 23 section 9) --------------------
BG = "#14161a"
BAND = "#101215"
CHROME = "#1c1f24"
CHROME2 = "#23262c"
STROKE = "#3a3f47"
INK = "#e6e6e6"
DIM = "#9aa0aa"
ACCENT = "#57a6ff"
ACCENT2 = "#f0c040"
PAPER = "#f2efe6"
INK_ON_PAPER = "#4a4438"
ZONE_ON_PAPER = "#b3aa97"
HAND_ON_PAPER = "#b08a8f"
WARN = "#c98792"

# device screen (a 16:10 tablet at 2x, shown at 1/1.6 scale) + a notes band
DEV_W, DEV_H = 1600, 860
W, H = DEV_W, 1060


def font(size: int):
    return ImageFont.load_default(size)


class Sheet:
    """One drawing surface with the primitives a wireframe needs."""

    def __init__(self, w=W, h=H, bg=BG, device=True):
        self.w, self.h = w, h
        self.device = device
        self.image = Image.new("RGB", (w, h), bg)
        self.d = ImageDraw.Draw(self.image)
        if device:
            # the notes band keeps every caption legible over dark chrome
            self.d.rectangle([0, DEV_H, w, h], fill=BAND)
            self.d.line([0, DEV_H, w, DEV_H], fill=STROKE)
            self.d.rectangle([0, 0, DEV_W - 1, DEV_H - 1], outline="#2a2e34")

    # --- primitives --------------------------------------------------------
    def box(self, x, y, w, h, fill=CHROME, stroke=STROKE, r=6):
        if r:
            self.d.rounded_rectangle([x, y, x + w, y + h], radius=r, fill=fill, outline=stroke)
        else:
            self.d.rectangle([x, y, x + w, y + h], fill=fill, outline=stroke)

    def dashed_rect(self, x, y, w, h, color=STROKE, dash=8):
        for i in range(x, x + w, dash * 2):
            self.d.line([i, y, min(i + dash, x + w), y], fill=color)
            self.d.line([i, y + h, min(i + dash, x + w), y + h], fill=color)
        for i in range(y, y + h, dash * 2):
            self.d.line([x, i, x, min(i + dash, y + h)], fill=color)
            self.d.line([x + w, i, x + w, min(i + dash, y + h)], fill=color)

    def text(self, x, y, s, size=13, color=INK, anchor="la"):
        self.d.text((x, y), s, font=font(size), fill=color, anchor=anchor)

    def label(self, x, y, s, size=11, color=DIM):
        self.d.text((x, y), s, font=font(size), fill=color)

    def line(self, x1, y1, x2, y2, color=STROKE, width=1):
        self.d.line([x1, y1, x2, y2], fill=color, width=width)

    def arrow(self, x1, y1, x2, y2, color=ACCENT, width=2, head=9):
        self.d.line([x1, y1, x2, y2], fill=color, width=width)
        ang = math.atan2(y2 - y1, x2 - x1)
        for sign in (+1, -1):
            ax = x2 - head * math.cos(ang - sign * 0.5)
            ay = y2 - head * math.sin(ang - sign * 0.5)
            self.d.line([x2, y2, ax, ay], fill=color, width=width)

    def pill(self, x, y, w, h, s, size=12, fill=CHROME2, stroke=STROKE, color=INK):
        self.d.rounded_rectangle([x, y, x + w, y + h], radius=h // 2, fill=fill, outline=stroke)
        self.text(x + w // 2, y + h // 2, s, size=size, color=color, anchor="mm")

    def callout(self, n, x, y, color=ACCENT2):
        r = 11
        self.d.ellipse([x - r, y - r, x + r, y + r], fill=color)
        self.text(x, y + 1, str(n), size=12, color="#14161a", anchor="mm")

    def paper(self, x, y, w, h, label=None, sub=None):
        self.d.rectangle([x, y, x + w, y + h], fill=PAPER)
        if label:
            self.text(x + w // 2, y + h // 2 - 12, label, size=15, color=INK_ON_PAPER, anchor="mm")
        if sub:
            self.d.text((x + w // 2, y + h // 2 + 12), sub, font=font(11), fill="#8a8272", anchor="mm")

    # --- glyphs ------------------------------------------------------------
    def ictool(self, x, y, s, kind, active=False):
        """A tool button: 56 px target with an abstract glyph."""
        self.d.rounded_rectangle([x, y, x + s, y + s], radius=10,
                                 fill="#2f3a4a" if active else CHROME2,
                                 outline=ACCENT if active else STROKE)
        cx, cy = x + s / 2, y + s / 2
        u = s / 56.0
        col = "#dbe9ff" if active else INK
        if kind == "pencil":
            self.d.line([cx - 9 * u, cy + 9 * u, cx + 9 * u, cy - 9 * u], fill=col, width=3)
            self.d.polygon([(cx + 9 * u, cy - 9 * u), (cx + 4 * u, cy - 3 * u),
                            (cx + 3 * u, cy - 8 * u)], fill=col)
        elif kind == "ink":
            self.d.polygon([(cx - 8 * u, cy - 10 * u), (cx + 8 * u, cy - 10 * u),
                            (cx, cy + 10 * u)], fill=col)
        elif kind == "marker":
            self.d.rounded_rectangle([cx - 8 * u, cy - 10 * u, cx + 8 * u, cy + 5 * u],
                                     radius=3, fill=col)
            self.d.line([cx, cy + 5 * u, cx - 4 * u, cy + 11 * u], fill=col, width=3)
        elif kind == "shade":
            for i in range(-9, 10, 4):
                self.d.line([cx + i * u, cy - 9 * u, cx + (i + 5) * u, cy + 9 * u],
                            fill=col, width=2)
        elif kind == "eraser":
            self.d.polygon([(cx - 9 * u, cy + 2 * u), (cx - 2 * u, cy - 9 * u),
                            (cx + 9 * u, cy - 2 * u), (cx + 2 * u, cy + 9 * u)],
                           outline=col, fill=None, width=2)
        elif kind == "vector":
            self.d.line([cx - 9 * u, cy + 7 * u, cx + 9 * u, cy - 7 * u], fill=col, width=2)
            for px, py in ((cx - 9 * u, cy + 7 * u), (cx + 9 * u, cy - 7 * u)):
                self.d.ellipse([px - 3, py - 3, px + 3, py + 3], fill=col)
        elif kind == "layers":
            for off in (-6, 0, 6):
                self.d.polygon([(cx, cy + (off - 6) * u), (cx + 9 * u, cy + off * u),
                                (cx, cy + (off + 6) * u), (cx - 9 * u, cy + off * u)],
                               outline=col, fill=None, width=2)
        elif kind == "undo":
            self.d.arc([cx - 9 * u, cy - 8 * u, cx + 9 * u, cy + 8 * u], 30, 320, fill=col, width=2)
            self.d.polygon([(cx - 9 * u, cy - 2 * u), (cx - 4 * u, cy - 8 * u),
                            (cx - 2 * u, cy - 1 * u)], fill=col)
        elif kind == "redo":
            self.d.arc([cx - 9 * u, cy - 8 * u, cx + 9 * u, cy + 8 * u], 220, 150, fill=col, width=2)
            self.d.polygon([(cx + 9 * u, cy - 2 * u), (cx + 4 * u, cy - 8 * u),
                            (cx + 2 * u, cy - 1 * u)], fill=col)
        elif kind == "grid":
            for i in range(3):
                for j in range(3):
                    self.d.rectangle([cx - 9 * u + i * 7 * u, cy - 9 * u + j * 7 * u,
                                      cx - 5 * u + i * 7 * u, cy - 5 * u + j * 7 * u], fill=col)
        elif kind == "play":
            self.d.polygon([(cx - 5 * u, cy - 8 * u), (cx + 9 * u, cy), (cx - 5 * u, cy + 8 * u)],
                           fill=col)
        elif kind == "prev":
            self.d.polygon([(cx + 6 * u, cy - 8 * u), (cx - 6 * u, cy), (cx + 6 * u, cy + 8 * u)],
                           fill=col)
        elif kind == "next":
            self.d.polygon([(cx - 6 * u, cy - 8 * u), (cx + 6 * u, cy), (cx - 6 * u, cy + 8 * u)],
                           fill=col)
        elif kind == "dots":
            for off in (-7, 0, 7):
                self.d.ellipse([cx + off * u - 2, cy - 2, cx + off * u + 2, cy + 2], fill=col)
        elif kind == "onion":
            for dx, c in ((-7, "#5c6673"), (0, col), (7, "#5c6673")):
                self.d.ellipse([cx + dx * u - 5, cy - 5, cx + dx * u + 5, cy + 5],
                               outline=c, width=2)
        elif kind == "hand":
            self.d.ellipse([cx - 8 * u, cy - 8 * u, cx + 8 * u, cy + 8 * u], outline=col, width=2)
            self.d.line([cx, cy - 8 * u, cx, cy + 8 * u], fill=col, width=2)
        elif kind == "menu":
            for off in (-7, 0, 7):
                self.d.line([cx - 9 * u, cy + off * u, cx + 9 * u, cy + off * u], fill=col, width=2)
        else:
            self.d.rectangle([cx - 8 * u, cy - 8 * u, cx + 8 * u, cy + 8 * u], outline=col, width=2)

    # --- stock parts -------------------------------------------------------
    def topbar(self, workspace, dirty=False, right_buttons=("undo", "redo", "dots")):
        self.box(0, 0, self.w, 64, fill=CHROME, r=0, stroke=STROKE)
        names = ["Illustration", "Storyboard", "Animate"]
        x = 16
        for i, name in enumerate(names):
            active = i == workspace
            self.pill(x, 12, 148, 40, name, size=13,
                      fill="#2f3a4a" if active else CHROME2,
                      stroke=ACCENT if active else STROKE,
                      color=INK if active else DIM)
            x += 154
        title = "untitled.koma" + ("   * unsaved" if dirty else "")
        self.text(DEV_W // 2, 24, title, size=13, color="#e8d9a8" if dirty else INK, anchor="ma")
        rx = self.w - 16
        for kind in reversed(right_buttons):
            self.ictool(rx - 56, 4, 56, kind)
            rx -= 64

    def thumb(self, x, y, w, h, label="", current=False):
        self.d.rectangle([x, y, x + w, y + h], fill=PAPER,
                         outline=ACCENT if current else STROKE, width=3 if current else 1)
        self.d.line([x + w * 0.2, y + h * 0.62, x + w * 0.45, y + h * 0.34],
                    fill="#a89e88", width=2)
        self.d.line([x + w * 0.45, y + h * 0.34, x + w * 0.82, y + h * 0.58],
                    fill="#a89e88", width=2)
        if label:
            self.d.text((x + 5, y + h - 15), label, font=font(11), fill=INK_ON_PAPER)

    def tool_rail(self, side="left", top=64, active=0):
        x = 0 if side == "left" else self.w - 84
        self.box(x, top, 84, self.h - top, fill=CHROME, r=0)
        for i, kind in enumerate(["pencil", "ink", "marker", "shade", "eraser", "vector"]):
            self.ictool(x + 14, top + 16 + i * 68, 56, kind, active=(i == active))
        return x

    def legend(self, items, y=None, cols=2):
        """Callout key, always inside the notes band so it stays legible."""
        y = DEV_H + 22 if y is None else y
        per = (len(items) + cols - 1) // cols
        for i, (n, text) in enumerate(items):
            c = i // per
            r = i % per
            self.callout(n, 34 + c * 780, y + r * 26 + 8)
            self.label(56 + c * 780, y + r * 26, text, size=12, color=INK)

    def band_text(self, s, size=12, color=DIM):
        self.label(24, DEV_H + 148, s, size=size, color=color)

    def save(self, name):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, name)
        self.image.save(path)
        print("wrote", path)


def zone(s, x, y, w, h, caption, color=ZONE_ON_PAPER, bottom=False):
    s.dashed_rect(x, y, w, h, color=color, dash=10)
    ty = y + h - 22 if bottom else y + 8
    s.d.text((x + 10, ty), caption, font=font(12), fill=color)


# --------------------------------------------------------------------------
# 1. Illustration, right-handed, with the interaction zones called out
# --------------------------------------------------------------------------
def illustration_rh():
    s = Sheet()
    TOP = 64
    s.topbar(0)
    s.paper(0, TOP, DEV_W, DEV_H - TOP)
    # page boundary: what is on screen is not what is exported
    s.dashed_rect(360, 120, 880, 600, color="#cfc7b4", dash=14)
    s.d.text((368, 128), "page boundary (exports this rectangle, not the viewport)",
             font=font(11), fill="#9a9280")
    s.tool_rail("left")
    # contextual chips for the live tool, bottom of the rail
    s.pill(96, 700, 132, 40, "Size  24", size=13)
    s.pill(236, 700, 132, 40, "100%", size=13)
    # panel handle on the trailing edge
    s.box(DEV_W - 18, 260, 18, 190, fill=CHROME2, r=6)
    for i in range(4):
        s.d.ellipse([DEV_W - 12, 288 + i * 42, DEV_W - 6, 294 + i * 42], fill=DIM)
    # colour well and layers, inside the thumb arc
    s.d.ellipse([20, 640, 64, 684], fill="#d94f4f", outline=STROKE)
    s.ictool(14, 760, 56, "layers")
    # zones
    zone(s, 0, 688, 384, 172, "thumb arc: chips, colour, layers, navigation", bottom=True)
    zone(s, DEV_W - 400, 620, 400, 240, "hand zone: nothing permanent, no gestures but palm reject",
         color=HAND_ON_PAPER)
    s.callout(1, 500, 36)
    s.callout(2, DEV_W - 218, 88)
    s.callout(3, 112, 96)
    s.callout(4, 386, 722)
    s.callout(5, DEV_W - 30, 236)
    s.callout(6, 70, 612)
    s.callout(7, DEV_W - 214, 650)
    s.legend([
        (1, "Workspace switch: one place, always visible, never under the hand"),
        (2, "Undo / redo / overflow: 56 px targets in the trailing top corner"),
        (3, "Tool rail: six tools, 56 px targets, no nested tool menus"),
        (4, "Contextual chips for the live tool: size and opacity only"),
        (5, "Panel handle: tap or drag to slide the layers panel in from this edge"),
        (6, "Colour well and layers sit inside the thumb arc"),
        (7, "The zone under the drawing hand is kept empty on purpose"),
    ])
    s.band_text("Illustration, right-handed - rail left, drawer from the right, hand zone "
                "bottom-right kept clear", color=ACCENT2)
    s.save("illustration-rh.png")


# --------------------------------------------------------------------------
# 2. The mirrored arrangement
# --------------------------------------------------------------------------
def illustration_lh():
    s = Sheet()
    TOP = 64
    s.topbar(0)
    s.paper(0, TOP, DEV_W, DEV_H - TOP)
    s.dashed_rect(360, 120, 880, 600, color="#cfc7b4", dash=14)
    s.tool_rail("right")
    s.pill(DEV_W - 368, 700, 132, 40, "Size  24", size=13)
    s.pill(DEV_W - 224, 700, 132, 40, "100%", size=13)
    s.box(0, 260, 18, 190, fill=CHROME2, r=6)
    for i in range(4):
        s.d.ellipse([6, 288 + i * 42, 12, 294 + i * 42], fill=DIM)
    s.d.ellipse([DEV_W - 64, 640, DEV_W - 20, 684], fill="#d94f4f", outline=STROKE)
    s.ictool(DEV_W - 70, 760, 56, "layers")
    zone(s, DEV_W - 384, 688, 384, 172, "thumb arc", bottom=True)
    zone(s, 0, 620, 400, 240, "hand zone kept clear", color=HAND_ON_PAPER)
    s.callout(1, 470, 36)
    s.callout(2, 218, 88)
    s.callout(3, DEV_W - 96, 96)
    s.callout(4, DEV_W - 386, 722)
    s.callout(5, 30, 236)
    s.callout(6, DEV_W - 70, 612)
    s.legend([
        (1, "Workspace switch: unchanged - it stays top-left even for a left hand"),
        (2, "Undo / redo stay in the top bar: they are mirrored, not swapped sides"),
        (3, "Tool rail moves to the trailing edge and the glyphs are unchanged"),
        (4, "Chips follow the rail; size still reads before opacity"),
        (5, "The panel handle moves to the leading edge, and the drawer slides from here"),
        (6, "Colour well mirrors into the left thumb arc"),
    ])
    s.band_text("Illustration, left-handed - only the rail, the chips, the colour well and the "
                "drawer side move; the top bar does not", color=ACCENT2)
    s.save("illustration-lh.png")


# --------------------------------------------------------------------------
# 3. Contextual panels: layers drawer and brush sheet
# --------------------------------------------------------------------------
def illustration_panels():
    s = Sheet()
    TOP = 64
    s.topbar(0)
    s.paper(0, TOP, DEV_W, DEV_H - TOP)
    s.tool_rail("left")
    # the canvas is not re-laid-out when a panel opens: the page stays put
    s.dashed_rect(300, 120, 600, 520, color="#cfc7b4", dash=14)
    # layers drawer, sliding from the trailing edge over the canvas
    dw = int(DEV_W * 0.34)
    s.d.rectangle([DEV_W - dw, TOP, DEV_W, DEV_H], fill=CHROME)
    s.line(DEV_W - dw, TOP, DEV_W - dw, DEV_H, color=ACCENT, width=2)
    s.text(DEV_W - dw + 20, TOP + 16, "Layers", size=16)
    s.pill(DEV_W - dw + 20, TOP + 52, 96, 36, "+ Layer")
    s.pill(DEV_W - dw + 124, TOP + 52, 96, 36, "Duplicate")
    s.pill(DEV_W - dw + 228, TOP + 52, 84, 36, "Delete")
    for i, name in enumerate(["Ink", "Pencil", "Marker", "Template", "Paper"]):
        y = TOP + 108 + i * 62
        active = i == 1
        s.d.rounded_rectangle([DEV_W - dw + 16, y, DEV_W - 24, y + 54], radius=8,
                              fill="#2f3a4a" if active else CHROME2,
                              outline=ACCENT if active else STROKE)
        s.ictool(DEV_W - dw + 24, y + 5, 44, "grid")
        s.text(DEV_W - dw + 80, y + 9, name, size=13, color=INK if active else DIM)
        s.label(DEV_W - dw + 80, y + 29, "100% . visible . unlocked" if active else "visible")
        s.ictool(DEV_W - 70, y + 5, 44, "dots")
    # brush sheet, bottom 34% of the canvas column
    by = 560
    s.d.rectangle([0, by, DEV_W - dw, DEV_H], fill=CHROME)
    s.line(0, by, DEV_W - dw, by, color=ACCENT, width=2)
    s.d.rounded_rectangle([DEV_W - dw - 90, by - 5, DEV_W - dw - 60, by + 5], radius=4, fill=DIM)
    s.text(24, by + 18, "Brush  .  Pencil", size=15)
    s.text(24, by + 54, "Size", size=12, color=DIM)
    s.d.rounded_rectangle([90, by + 56, 520, by + 64], radius=4, fill=CHROME2)
    s.d.ellipse([290, by + 46, 316, by + 74], fill=ACCENT)
    s.text(540, by + 50, "24 px", size=13)
    s.text(24, by + 94, "Opacity", size=12, color=DIM)
    s.d.rounded_rectangle([90, by + 96, 520, by + 104], radius=4, fill=CHROME2)
    s.d.ellipse([470, by + 86, 496, by + 114], fill=ACCENT)
    s.text(540, by + 90, "100%", size=13)
    s.pill(24, by + 130, 160, 40, "Stabiliser  .  on")
    s.pill(196, by + 130, 160, 40, "Prediction  .  off")
    s.pill(DEV_W - dw - 160, by + 126, 120, 44, "Done", fill="#2f3a4a", stroke=ACCENT)
    s.callout(1, DEV_W - dw - 2, TOP + 40)
    s.callout(2, DEV_W - dw + 300, TOP + 250)
    s.callout(3, DEV_W - dw - 60, by - 20)
    s.callout(4, 12, by + 8)
    s.callout(5, 556, by + 58)
    s.callout(6, DEV_W - dw - 206, by + 98)
    s.legend([
        (1, "Drawer edge is a drag handle; tapping outside dismisses it"),
        (2, "One row per layer: name, opacity, visibility, lock, overflow"),
        (3, "The page does not move or rescale when a panel opens or closes"),
        (4, "Sheets open from the edge nearest the caller, never over the drawing area centre"),
        (5, "Size and opacity first; everything else is one row below"),
        (6, "Done and tap-outside both return to exactly where the artist was"),
    ])
    s.band_text("Contextual panels - the layers drawer and the brush sheet cover the canvas "
                "only while they are being used", color=ACCENT2)
    s.save("illustration-panels.png")


# --------------------------------------------------------------------------
# 4. Storyboard
# --------------------------------------------------------------------------
def storyboard():
    s = Sheet()
    TOP = 64
    s.topbar(1, right_buttons=("undo", "redo", "grid", "dots"))
    s.paper(0, TOP, DEV_W, DEV_H - TOP)
    s.tool_rail("left")
    s.dashed_rect(320, 110, 640, 500, color="#cfc7b4", dash=14)
    s.d.text((328, 118), "page frame (shared template image stays locked underneath)",
             font=font(11), fill="#9a9280")
    # compact page strip, inside the thumb arc
    s.box(96, 700, 760, 130, fill=CHROME, stroke=STROKE)
    s.text(112, 708, "Pages", size=12, color=DIM)
    for i in range(5):
        s.thumb(112 + i * 104, 726, 96, 84, label=str(i + 1), current=(i == 2))
    s.ictool(616, 740, 56, "prev")
    s.pill(684, 748, 116, 40, "3 / 24", size=13)
    s.ictool(812, 740, 56, "next")
    # full page manager, an overlay over the canvas
    mw, mh = 520, 420
    mx, my = DEV_W - mw - 40, 110
    s.d.rectangle([mx, my, mx + mw, my + mh], fill=CHROME, outline=ACCENT)
    s.text(mx + 16, my + 12, "Page manager", size=15)
    for i in range(8):
        s.thumb(mx + 16 + (i % 4) * 122, my + 48 + (i // 4) * 156, 108, 96,
                label=str(i + 1), current=(i == 2))
    s.pill(mx + 16, my + mh - 48, 120, 36, "+ Page")
    s.pill(mx + 148, my + mh - 48, 120, 36, "Duplicate")
    s.pill(mx + 280, my + mh - 48, 108, 36, "Delete")
    s.pill(mx + mw - 120, my + mh - 48, 104, 36, "Done", fill="#2f3a4a", stroke=ACCENT)
    s.callout(1, 780, 716)
    s.callout(2, DEV_W - 300, 84)
    s.callout(3, mx - 12, my + 40)
    s.callout(4, mx + 40, my + 336)
    s.legend([
        (1, "Compact strip: five page thumbs, one page count, prev / next"),
        (2, "The strip scrolls; the full manager is the pages button in the top bar"),
        (3, "Manager is a modal overlay - the page underneath keeps its scroll and tool"),
        (4, "Reordering, duplication and deletion live here, never in the strip"),
    ])
    s.band_text("Storyboard - one page at a time, with a strip that stays inside the thumb arc",
                color=ACCENT2)
    s.save("storyboard.png")


# --------------------------------------------------------------------------
# 5. Animate drawing mode
# --------------------------------------------------------------------------
def animate():
    s = Sheet()
    TOP, BAR = 64, 96
    s.topbar(2)
    s.paper(0, TOP, DEV_W, DEV_H - TOP - BAR, sub="canvas - the X-sheet is not here, on purpose")
    s.tool_rail("left")
    s.dashed_rect(300, 120, 700, 560, color="#cfc7b4", dash=14)
    s.d.ellipse([20, 600, 64, 644], fill="#d94f4f", outline=STROKE)
    # compact animation bar
    s.box(0, DEV_H - BAR, DEV_W, BAR, fill=CHROME, r=0)
    s.ictool(88, DEV_H - BAR + 20, 56, "prev")
    s.ictool(152, DEV_H - BAR + 20, 56, "play")
    s.ictool(216, DEV_H - BAR + 20, 56, "next")
    s.text(292, DEV_H - BAR + 22, "Frame 12 / 48", size=14)
    s.label(292, DEV_H - BAR + 46, "drawing 7  .  level 1 of 3  .  hold 2 frames")
    # scrub ribbon: thin, continuous, draggable
    rx0, rx1 = 560, DEV_W - 380
    ry = DEV_H - BAR + 46
    s.d.rounded_rectangle([rx0, ry, rx1, ry + 16], radius=8, fill=CHROME2)
    px = rx0 + (rx1 - rx0) * 12 / 48
    s.d.rectangle([rx0, ry, px, ry + 16], fill="#3d5a7a")
    s.d.ellipse([px - 10, ry - 2, px + 10, ry + 18], fill=ACCENT)
    s.label(rx0, ry + 22, "scrub ribbon: drag to move frames, release to land", size=11)
    # drawing navigation, separate from frame navigation
    s.pill(DEV_W - 344, DEV_H - BAR + 16, 148, 40, "<  drawing 7")
    s.pill(DEV_W - 188, DEV_H - BAR + 16, 140, 40, "drawing 8  >")
    s.ictool(DEV_W - 64, DEV_H - BAR + 20, 48, "onion")
    s.label(DEV_W - 344, DEV_H - BAR + 62, "onion skin", size=11)
    s.ictool(DEV_W - 128, DEV_H - BAR + 62, 48, "dots")
    s.label(DEV_W - 72, DEV_H - BAR + 68, "more", size=11)
    # the more sheet
    mw, mh = 360, 250
    mx, my = DEV_W - mw - 40, DEV_H - BAR - mh - 20
    s.d.rectangle([mx, my, mx + mw, my + mh], fill=CHROME, outline=ACCENT)
    for i, item in enumerate(["Extend exposure...", "Open X-sheet", "Onion skin settings",
                              "Copy drawing", "Assign drawing..."]):
        s.text(mx + 18, my + 16 + i * 44, item, size=13, color=[INK, INK, INK, DIM, DIM][i])
        if i < 4:
            s.line(mx + 12, my + 58 + i * 44, mx + mw - 12, my + 58 + i * 44, color="#262a30")
    s.callout(1, 60, DEV_H - BAR + 48)
    s.callout(2, 500, DEV_H - BAR + 26)
    s.callout(3, rx0 + 404, ry + 34)
    s.callout(4, DEV_W - 190, DEV_H - BAR + 36)
    s.callout(5, mx + 320, my + 30)
    s.legend([
        (1, "Prev / play / next: three 56 px targets, the same place in every workspace"),
        (2, "Frame and drawing identity on one line: frame 12, drawing 7, hold 2"),
        (3, "Scrub ribbon is 16 px tall and reachable - it is not a timeline"),
        (4, "Drawing navigation is separate from frame navigation, never merged"),
        (5, "Exposure, X-sheet, onion settings, copy and assign hide behind the overflow"),
    ])
    s.band_text("Animate, drawing mode - the artist draws here; the sheet is a door, not a "
                "tenant", color=ACCENT2)
    s.save("animate.png")


# --------------------------------------------------------------------------
# 6. X-sheet, compact and expanded densities
# --------------------------------------------------------------------------
def xsheet():
    w, h = 1600, 1160
    s = Sheet(w=w, h=h, device=False)
    s.text(24, 16, "X-sheet - opened on demand, two densities, one engine", size=18)
    s.label(24, 44, "Same document, same controller, same history. Only the cell height and "
                    "what fits change.")

    def one(x0, y0, W0, H0, expanded):
        row = 64 if expanded else 32
        col = 300 if expanded else 170
        s.d.rectangle([x0, y0, x0 + W0, y0 + H0], fill=CHROME, outline=STROKE)
        s.box(x0, y0, W0, 52, fill=CHROME2, r=0)
        bx = x0 + 12
        for kind in ["undo", "redo"]:
            s.ictool(bx, y0 + 6, 40, kind)
            bx += 48
        for name in ["Insert", "Remove", "Copy", "Paste"]:
            s.pill(bx, y0 + 8, 80, 36, name, size=12)
            bx += 88
        s.pill(x0 + W0 - 208, y0 + 8, 100, 36,
               "Compact" if expanded else "Expanded", fill="#2f3a4a", stroke=ACCENT)
        s.pill(x0 + W0 - 100, y0 + 8, 88, 36, "Done", fill="#2f3a4a", stroke=ACCENT)
        hy = y0 + 52
        s.box(x0, hy, W0, 34, fill=CHROME2, r=0)
        s.text(x0 + 12, hy + 10, "Frame", size=11, color=DIM)
        ncols = max(1, (W0 - 90) // col)
        for c in range(ncols):
            s.text(x0 + 90 + c * col + 8, hy + 10, f"Level {c + 1}", size=12,
                   color=INK if c == 0 else DIM)
        rows = (H0 - 86) // row
        for r in range(rows):
            y = hy + 34 + r * row
            s.line(x0, y, x0 + W0, y, color="#262a30")
            s.text(x0 + 12, y + row // 2 - 7, str(r + 1), size=11, color=DIM)
            for c in range(ncols):
                cx = x0 + 90 + c * col
                s.d.rectangle([cx, y, cx + col, y + row], outline="#262a30")
                if (r + c) % 7 == 0:
                    th = min(row - 6, 48 if expanded else 22)
                    tw = int(th * 0.75)
                    s.thumb(cx + 4, y + 3, tw, th)
                    s.text(cx + tw + 12, y + row // 2 - 7, str(r // 7 + 1),
                           size=12 if expanded else 11)
                elif (r + c) % 7 in (1, 2):
                    s.line(cx + 6, y + row // 2, cx + col - 6, y + row // 2, color="#5c6673")
        sy = hy + 34 + 3 * row
        s.d.rectangle([x0 + 90, sy, x0 + 90 + col, sy + row], outline=ACCENT, width=2)
        s.label(x0 + 12, y0 + H0 - 22,
                f"row {row} px . column {col} px . {rows} rows, {ncols} levels - both scroll",
                size=11, color=DIM)

    one(24, 110, 740, 900, expanded=False)
    one(788, 110, 740, 900, expanded=True)
    s.label(24, 88, "Compact - overview, navigation, exposure checks", size=12, color=ACCENT2)
    s.label(788, 88, "Expanded - touch editing, range selection, thumbnails", size=12, color=ACCENT2)
    s.box(24, 1030, 1504, 110, fill=CHROME, stroke=STROKE)
    for i, line in enumerate([
        "Touch rules in both densities: a drag scrolls rows and columns; a long-press starts a range; a drag on the selection edge moves it; a tap selects a cell.",
        "Density is a presentation mode of one view. Switches never touch the document, never clear the selection, never change undo.",
        "The X-sheet is a session: it opens over the drawing, and Done or the back gesture returns to the exact frame and drawing.",
    ]):
        s.label(40, 1046 + i * 26, line, size=12, color=INK)
    s.save("xsheet.png")


# --------------------------------------------------------------------------
# 7. Diagrams
# --------------------------------------------------------------------------
def diagram_auto_drawing():
    s = Sheet(w=1400, h=780, bg=BG, device=False)
    s.text(24, 18, "Enter Animate -> empty frame -> first stroke creates the drawing", size=18)
    s.label(24, 46, "Navigating to an empty frame creates nothing. The first actual stroke does.")

    def state(x, y, title, lines, w=300, h=150, accent=ACCENT):
        s.box(x, y, w, h, fill="#181b20", stroke=accent)
        s.text(x + 14, y + 10, title, size=14, color=accent)
        for i, line in enumerate(lines):
            s.label(x + 14, y + 38 + i * 20, line, size=12, color=INK)

    state(30, 110, "1 . Animate, frame 12", ["frame = 12", "exposure = empty", "drawing = none"])
    state(400, 110, "2 . Artist draws", ["stylus down on the canvas", "no plus button pressed",
                                         "no dialog"])
    state(770, 110, "3 . Drawing exists", ["drawing 7 created", "artwork page created",
                                           "exposure(12) = drawing 7", "one undo step"])
    state(770, 340, "4 . Next frame", ["frame = 13, empty", "nothing created yet"], accent=ACCENT2)
    state(400, 340, "5 . Draw again", ["drawing 8 created", "exposure(13) = drawing 8"],
          accent=ACCENT2)
    state(30, 340, "6 . Back to frame 12", ["frame = 12", "exposure(12) = drawing 7",
                                            "the same artwork as step 3"], accent="#7fbf7f")
    s.arrow(330, 185, 396, 185)
    s.arrow(700, 185, 766, 185)
    s.arrow(920, 262, 920, 336)
    s.text(930, 288, "frame + 1 (navigation only, no drawing)", size=11, color=DIM)
    s.arrow(766, 415, 700, 415)
    s.arrow(396, 415, 330, 415)
    s.text(430, 436, "back to frame 12 - no new drawing, the same artwork returns",
           size=11, color="#7fbf7f")

    s.box(30, 540, 1340, 210, fill="#181b20", stroke=STROKE)
    s.text(46, 552, "What must not happen", size=14, color=WARN)
    for i, line in enumerate([
        "an empty frame silently creating a blank drawing and a new artwork page (storage grows while nothing is drawn)",
        "a hold creating a second drawing instead of pointing at the same one",
        "a drawing created by a gesture meant to pan, zoom or rotate the canvas",
        "frame identity and drawing identity collapsing into one number",
        "an undo step that removes the drawing but leaves the artwork page behind",
    ]):
        s.label(46, 582 + i * 26, "- " + line, size=12, color=INK)
    s.save("flow-auto-drawing.png")


def diagram_exposure():
    s = Sheet(w=1400, h=840, bg=BG, device=False)
    s.text(24, 18, "Extend exposure - two doors, one room", size=18)
    s.label(24, 46, "The compact menu and the X-sheet drag must produce the same exposure edit "
                    "and the same undo step.")

    def node(x, y, w, h, title, lines, accent=ACCENT):
        s.box(x, y, w, h, fill="#181b20", stroke=accent)
        s.text(x + 14, y + 10, title, size=13, color=accent)
        for i, line in enumerate(lines):
            s.label(x + 14, y + 34 + i * 19, line, size=11, color=INK)

    node(30, 110, 290, 110, "A . compact menu", ["overflow -> Extend exposure...",
                                                 "choose 2, 3, 4 or custom frames"])
    node(30, 300, 290, 120, "B . X-sheet", ["select the exposure",
                                            "drag its endpoint",
                                            "release on the target frame"])
    node(430, 190, 330, 140, "Exposure edit (one engine op)",
         ["extendExposure(row, level, frames)", "holds: the same drawing id",
          "no artwork copied, no page created"])
    node(880, 160, 300, 90, "History", ["one step: \"Extend exposure\"",
                                        "undo restores the previous length"])
    node(880, 300, 300, 140, "Conflict: target frames occupied",
         ["refused before anything is written",
          "message names the frame that is taken",
          "nothing to undo; the artist can cancel"])
    s.arrow(320, 165, 426, 225)
    s.arrow(320, 360, 426, 290)
    s.arrow(760, 240, 876, 205)
    s.arrow(760, 290, 876, 350)
    s.text(300, 430, "both doors converge on one op - a divergence here is a bug, not a preference",
           size=11, color=DIM)

    s.box(30, 470, 1340, 140, fill="#181b20", stroke=STROKE)
    s.text(46, 482, "The ball example, as data", size=14, color=ACCENT2)
    for i, line in enumerate([
        "frame 12 |> exposure(12) = drawing 7   (drawn once)",
        "after Extend 2:  exposure(12) = drawing 7, exposure(13) = drawing 7  -> two cells, one drawing, one artwork page",
        "the artist scrubs 12 -> 13 -> 14 and sees the same drawing, which is what a hold means",
    ]):
        s.label(46, 512 + i * 26, line, size=12, color=INK)

    s.box(30, 640, 1340, 150, fill="#181b20", stroke=WARN)
    s.text(46, 652, "Unresolved product decision (D-3)", size=14, color=WARN)
    for i, line in enumerate([
        "When the target frames hold other drawings, this design refuses and explains. The alternative - silently pushing the",
        "other exposures later (a \"ripple\") - is defensible for animators, but it destroys someone else's timing without asking.",
        "This report does not choose between them; see section 8, D-3.",
    ]):
        s.label(46, 684 + i * 26, line, size=12, color=INK)
    s.save("flow-exposure.png")


def diagram_identity():
    s = Sheet(w=1400, h=780, bg=BG, device=False)
    s.text(24, 18, "Four identities that must never collapse", size=18)
    s.label(24, 46, "Frame position, exposure, drawing identity and artwork storage - the model "
                    "the X-sheet engine already has.")

    def node(x, y, w, h, title, lines, accent=ACCENT):
        s.box(x, y, w, h, fill="#181b20", stroke=accent)
        s.text(x + 14, y + 10, title, size=13, color=accent)
        for i, line in enumerate(lines):
            s.label(x + 14, y + 34 + i * 19, line, size=11, color=INK)

    node(30, 110, 300, 130, "Frame", ["a row on the sheet", "12, 13, 14 ...", "owns no artwork"])
    node(380, 110, 320, 130, "Exposure", ["what a cell shows", "ref(level, drawing) | hold | blank",
                                          "owns no copies"])
    node(750, 110, 300, 130, "Drawing", ["registered in a column", "number, id, name",
                                         "owns no pixels"])
    node(1100, 110, 270, 130, "Artwork", ["one page of layers", "the only place pixels live",
                                          "linked 1:1 with a drawing"])
    s.arrow(330, 175, 376, 175)
    s.arrow(700, 175, 746, 175)
    s.arrow(1050, 175, 1096, 175)

    s.box(30, 290, 660, 200, fill="#181b20", stroke=STROKE)
    s.text(46, 302, "Consequences the UI must show", size=14, color=ACCENT2)
    for i, line in enumerate([
        "onion skin compares neighbouring drawings, not neighbouring rows",
        "a 3-frame hold is one drawing on three rows; drawing navigation steps to the next drawing",
        "renumbering changes a drawing's number, never a frame's position",
        "copy makes a new drawing + page; assign points a cell at an existing drawing",
    ]):
        s.label(46, 330 + i * 26, "- " + line, size=12, color=INK)

    s.box(710, 290, 660, 200, fill="#181b20", stroke=STROKE)
    s.text(726, 302, "What the frame navigator must not do", size=14, color=WARN)
    for i, line in enumerate([
        "create a drawing for every frame it passes over",
        "treat a held frame as a different drawing",
        "renumber anything while scrubbing",
        "lose the selected column when the frame changes",
    ]):
        s.label(726, 330 + i * 26, "- " + line, size=12, color=INK)

    s.box(30, 520, 1340, 160, fill="#181b20", stroke=STROKE)
    s.text(46, 532, "Where each identity is edited", size=14, color=ACCENT)
    for i, line in enumerate([
        "frame       -> scrub ribbon, prev/next frame, playback          (never edits the document)",
        "exposure    -> X-sheet cells, extend exposure, insert/remove     (document edit, undoable)",
        "drawing     -> copy, renumber, assign, drawing navigation        (document edit, undoable)",
        "artwork     -> the canvas itself                                (document edit, undoable)",
    ]):
        s.label(46, 560 + i * 26, line, size=12, color=INK)
    s.save("model-identity.png")


if __name__ == "__main__":
    illustration_rh()
    illustration_lh()
    illustration_panels()
    storyboard()
    animate()
    xsheet()
    diagram_auto_drawing()
    diagram_exposure()
    diagram_identity()
