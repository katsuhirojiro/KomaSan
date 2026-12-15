"""Koma-San interface, second study: the kit.

Not a token sheet - a way of building screens. What it encodes, taken from looking
at Procreate and Clip Studio Paint rather than at their manuals:

  * Chrome is compact and edge-anchored. Nothing is ever laid over the page; the page
    always sits on a desk with a margin wider than the chrome, so the artwork is never
    occluded. (Procreate's chrome floats *over* the canvas; that is the one decision
    deliberately not copied - a full-bleed page and a covered page are different
    products.)
  * Panels are framed windows with a 22 px title bar: menu glyph, centred 9 px title,
    fold and close glyphs. (CSP.) They stack in a column and share one hairline each.
  * Controls are 1 px bordered rectangles at radius 2, or plain text between
    hairlines. No cards, no shadows, no gradients, no pills - except the switch,
    which is a switch.
  * The palette is warm and neutral: graphite on the dark side, unbleached paper on
    the light side. Hierarchy comes from four ink steps and two hairline strengths.
  * One accent, and only where a state must be unmistakable: the selected palette row,
    the playhead, focus. Every screen must read as finished with the accent absent.

Drawing units are logical (1536 x 960) and scaled 1.25 on the way out, so a number here
is a number on the Redmi Pad SE's 1920 x 1200 panel.
"""

from __future__ import annotations

import math
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import mockups  # noqa: E402  - stroke/portrait/skyline/runner live here, one engine
from mockups import (  # noqa: E402,F401
    S, W, H, catmull, stroke, hatch, portrait, skyline, runner, ball,
    contact_shadow, font,
)

# Ink on paper is warm here, not the cool blue-black of the first study.
mockups.INK_ON_PAPER = "#201E1A"
mockups.PENCIL_ON_PAPER = "#C7BFB0"

ST = 26          # the one status strip every workspace shares

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))), "docs", "design", "mockups", "v2")


# --- two appearances, one structure -----------------------------------------

class Pal:
    """The surfaces. Both appearances share every measurement; only tone changes."""

    def __init__(self, name, **kw):
        self.name = name
        for k, v in kw.items():
            setattr(self, k, v)


DARK = Pal(
    "graphite",
    desk="#262320",        # the table the page lies on
    chrome="#1E1B18",      # top bars
    panel="#2B2823",
    panel2="#343029",      # title bars, rows that need to lift
    field="#1D1B18",       # wells: darker than the panel, not lighter
    hair="#3B362E",
    hair2="#544C3E",
    ink1="#EEE9DF",
    ink2="#C7C0B2",
    ink3="#8C8577",
    ink4="#635D51",
    accent="#3F5A72",
    accent2="#9FB8CC",
    danger="#B05B44",
    on_ink="#221F1C",
    paper="#FBFAF5",
    desk_tint="#312D27",
)

LIGHT = Pal(
    "paper",
    desk="#C8C2B4",
    chrome="#E8E4DA",
    panel="#F3F0E8",
    panel2="#FBF9F3",
    field="#FFFFFF",
    hair="#D3CCBD",
    hair2="#B4AB99",
    ink1="#201E1A",
    ink2="#4A463E",
    ink3="#7A7466",
    ink4="#A29B8B",
    accent="#3E5A72",
    accent2="#2F4658",
    danger="#96432F",
    on_ink="#FDFCF7",
    paper="#FDFCF7",
    desk_tint="#CFC9BB",
)


# --- canvas -----------------------------------------------------------------

class C(mockups.Canvas):
    def save(self, name):
        os.makedirs(OUT, exist_ok=True)
        path = os.path.join(OUT, name)
        self.img.save(path)
        print(path, self.img.size)


def canvas(pal, w=W, h=H):
    c = C(w=w, h=h, bg=pal.desk)
    c.pal = pal
    return c


# --- glyphs: a 20 px grid, 1.4 px stroke, one weight ------------------------

def glyph(c, name, x, y, s=18, col="#000", w=1.4):
    """Every icon in the interface comes from here: open strokes, no fills."""
    k = s / 20.0
    ww = max(1, round(w * k * S))

    def L(x1, y1, x2, y2, width=ww):
        c.d.line([(x + x1 * k) * S, (y + y1 * k) * S,
                  (x + x2 * k) * S, (y + y2 * k) * S], fill=col, width=width)

    def R(x1, y1, x2, y2, r=2, width=ww):
        c.d.rounded_rectangle([(x + x1 * k) * S, (y + y1 * k) * S,
                               (x + x2 * k) * S, (y + y2 * k) * S],
                              radius=r * k * S, outline=col, width=width)

    def E(x1, y1, x2, y2, width=ww):
        c.d.ellipse([(x + x1 * k) * S, (y + y1 * k) * S,
                     (x + x2 * k) * S, (y + y2 * k) * S], outline=col, width=width)

    def A(x1, y1, x2, y2, a, b, width=ww):
        c.d.arc([(x + x1 * k) * S, (y + y1 * k) * S,
                 (x + x2 * k) * S, (y + y2 * k) * S], a, b, fill=col, width=width)

    def P(pts, close=False):
        pp = [((x + px * k) * S, (y + py * k) * S) for px, py in pts]
        if close:
            pp.append(pp[0])
        c.d.line(pp, fill=col, width=ww, joint="curve")

    if name == "gallery":                     # a shelf of canvases
        R(2, 4, 18, 16, 1.5)
        L(2, 9, 18, 9)
        L(2, 13, 18, 13)
    elif name == "wrench":
        L(4, 16, 11, 9)
        A(9, 1, 19, 11, 150, 400)
        L(4.5, 15.5, 6.5, 17.5)
    elif name == "wand":
        L(3, 17, 13, 7)
        P([(16, 2), (16, 7)]), P([(13.5, 4.5), (18.5, 4.5)])
        P([(6, 3), (6, 6)]), P([(4.5, 4.5), (7.5, 4.5)])
    elif name == "lasso":
        A(3, 2, 17, 14, 200, 480)
        L(8, 13, 8, 18)
        P([(8, 18), (11, 18), (11, 15)])
    elif name == "transform":
        L(4, 7, 16, 7)
        L(7, 4, 7, 16)
        P([(13, 4), (16, 4), (16, 7)])
        P([(7, 16), (4, 16), (4, 13)])
    elif name == "brush":
        P([(16, 2), (9, 9)])
        L(9, 9, 7, 11)
        P([(3, 17), (7, 13), (9, 15), (5, 18)], close=True)
    elif name == "smudge":
        P([(2, 14), (7, 9), (11, 12), (15, 7), (18, 9)])
        P([(2, 17), (8, 14), (13, 16), (18, 13)])
    elif name == "eraser":
        P([(3, 13), (9, 4), (17, 9), (12, 17), (5, 18)], close=True)
        L(6, 10, 14, 15)
    elif name == "layers":
        P([(10, 3), (18, 7), (10, 11), (2, 7)], close=True)
        P([(3, 11), (10, 15), (17, 11)])
        P([(3, 14.5), (10, 18.5), (17, 14.5)])
    elif name == "colour":
        E(2, 2, 18, 18)
        A(2, 2, 18, 18, 90, 270, ww * 1.6)
    elif name == "fullscreen":
        P([(3, 8), (3, 3), (8, 3)])
        P([(12, 3), (17, 3), (17, 8)])
        P([(17, 12), (17, 17), (12, 17)])
        P([(8, 17), (3, 17), (3, 12)])
    elif name == "plus":
        L(10, 4, 10, 16), L(4, 10, 16, 10)
    elif name == "minus":
        L(4, 10, 16, 10)
    elif name == "eye":
        A(2, 4, 18, 16, 190, 350)
        A(2, 4, 18, 16, 10, 170)
        E(7.5, 7.5, 12.5, 12.5)
    elif name == "lock":
        R(4, 9, 16, 17, 1.5)
        A(6, 3, 14, 12, 180, 360)
    elif name == "undo":
        A(3, 5, 15, 17, 20, 250)
        P([(3, 5), (3, 10), (8, 10)])
    elif name == "redo":
        A(5, 5, 17, 17, 290, 160)
        P([(17, 5), (17, 10), (12, 10)])
    elif name == "play":
        P([(6, 4), (16, 10), (6, 16)], close=True)
    elif name == "pause":
        L(7, 4, 7, 16), L(13, 4, 13, 16)
    elif name == "prev":
        L(6, 4, 6, 16), P([(15, 4), (7, 10), (15, 16)], close=True)
    elif name == "next":
        L(14, 4, 14, 16), P([(5, 4), (13, 10), (5, 16)], close=True)
    elif name == "loop":
        A(3, 5, 17, 15, 30, 330)
        P([(15, 2), (17.5, 5), (14, 6.5)])
    elif name == "onion":
        E(2, 6, 10, 16), E(6, 6, 14, 16), E(10, 6, 18, 16)
    elif name == "grid":
        R(3, 3, 17, 17, 1)
        L(3, 8, 17, 8), L(3, 12, 17, 12)
        L(8, 3, 8, 17), L(12, 3, 12, 17)
    elif name == "more":
        for yy in (6, 10, 14):
            c.d.ellipse([(x + 9 * k) * S, (y + (yy - 1) * k) * S,
                         (x + 11 * k) * S, (y + (yy + 1) * k) * S], fill=col)
    elif name == "close":
        L(5, 5, 15, 15), L(15, 5, 5, 15)
    elif name == "fold":
        L(4, 10, 16, 10)
    elif name == "menu":
        L(4, 6, 16, 6), L(4, 10, 16, 10), L(4, 14, 16, 14)
    elif name == "check":
        P([(4, 10), (8.5, 14.5), (16, 5)])
    elif name == "down":
        P([(5, 8), (10, 13), (15, 8)])
    elif name == "camera":
        R(2, 6, 18, 16, 1.5)
        E(7, 8, 13, 14)
        L(6, 6, 8, 3), L(14, 3, 16, 6)
    elif name == "dial":
        E(3, 3, 17, 17)
        L(10, 10, 10, 4)
    elif name == "hand":
        P([(6, 16), (5, 9), (7, 8), (8, 12), (8, 4), (10, 3.5), (10.5, 12)])
        P([(10.5, 5), (12.5, 5), (12.5, 12)])
        P([(12.5, 6), (14.5, 6.5), (14.5, 13), (12, 17), (7, 17)])
    elif name == "pen":
        P([(3, 17), (5, 11), (14, 2), (18, 6), (9, 15)], close=True)
        L(5, 11, 9, 15)
    elif name == "curve":
        A(2, 4, 18, 20, 200, 340)
        E(1.5, 10, 4.5, 13)
        E(15.5, 10, 18.5, 13)
    elif name == "page":
        R(4, 2, 16, 18, 1)
        L(7, 7, 13, 7), L(7, 11, 13, 11)
    elif name == "film":
        R(2, 4, 18, 16, 1)
        for xx in (4, 8, 12, 16):
            L(xx, 4, xx, 16)
    elif name == "sound":
        P([(4, 8), (7, 8), (11, 4), (11, 16), (7, 12), (4, 12)], close=True)
    elif name == "search":
        E(3, 3, 14, 14)
        L(13, 13, 17.5, 17.5)
    elif name == "knob":
        E(4, 4, 16, 16)
        L(10, 10, 10, 5)
    else:
        raise SystemExit("unknown glyph: " + name)


# --- chrome primitives ------------------------------------------------------

def text(c, x, y, s, size=12, weight="regular", col=None, anchor="la", tracking=0):
    c.text(x, y, s, size, weight, col or c.pal.ink1, anchor, tracking)


def label(c, x, y, s, col=None, anchor="la", size=9):
    """The 9 px letterspaced caption that names every group."""
    c.text(x, y, s.upper(), size, "medium", col or c.pal.ink3, anchor, tracking=0.7)


def bar(c, x, y, w, h, fill=None):
    c.rect(x, y, w, h, fill=fill or c.pal.chrome)
    c.hline(x, y + h - 0.5, w, c.pal.hair)


def icon_btn(c, x, y, name, size=18, btn=30, active=False, disabled=False,
             col=None):
    p = c.pal
    if active:
        col = p.ink1
    elif disabled:
        col = p.ink4
    glyph(c, name, x + (btn - size) / 2, y + (btn - size) / 2, size,
          col or p.ink2, 1.4)
    if active:
        c.rect(x + (btn - size) / 2, y + btn - 3, size, 1.6, fill=p.accent2)


def icon_row(c, x, y, names, gap=30, active=None, btn=30, size=18):
    for i, n in enumerate(names):
        icon_btn(c, x + i * gap, y, n, size=size, btn=btn, active=(i == active))


def sep(c, x, y, h):
    c.vline(x, y, h, c.pal.hair)


def palette(c, x, y, w, h, title, tools=("menu", "fold", "close"), body=None):
    """A framed window: 1 px outline, 22 px title bar, body filled by the caller."""
    p = c.pal
    c.rect(x, y, w, h, fill=p.panel, outline=p.hair, radius=2)
    c.rect(x + 0.5, y + 0.5, w - 1, 21, fill=p.panel2, radius=2)
    c.hline(x + 0.5, y + 21.5, w - 1, p.hair)
    gx = x + 6
    if tools:
        glyph(c, tools[0], gx, y + 5, 12, p.ink4, 1.2)
        gx += 14
    c.text(x + w / 2, y + 6, title, 9, "medium", p.ink3, "ma", tracking=0.8)
    rx = x + w - 6
    for t in reversed(tools[1:]):
        glyph(c, t, rx - 12, y + 5, 12, p.ink4, 1.2)
        rx -= 16
    return y + 22


def hline(c, x, y, w, col=None, strength=1):
    c.hline(x, y, w, col or (c.pal.hair if strength == 1 else c.pal.hair2))


def hslider(c, x, y, w, value, name=None, val=None, sub=False, accent=False):
    """Procreate's slider, drawn flat: 3 px track, 2 x 12 handle, value at the right."""
    p = c.pal
    if name:
        label(c, x, y, name)
    if val:
        c.text(x + w, y, val, 10, "medium", p.ink2, "ra")
    ty = y + (21 if name else 11)
    c.rect(x, ty, w, 3, fill=p.hair)
    c.rect(x, ty, max(2, w * value), 3, fill=p.ink3 if not accent else p.accent2)
    hx = x + min(max(0.0, value), 1.0) * (w - 2)
    c.rect(hx, ty - 5, 2.5, 13, fill=p.ink1)
    if sub:
        c.hline(x, ty + 9, w, p.hair)
    return ty + 14


def vslider(c, x, y, h, value, name, readout):
    """The dedicated size / opacity strip at the left edge of a Procreate canvas."""
    p = c.pal
    c.text(x + 6, y + h + 6, readout, 10, "medium", p.ink2, "ma")
    c.text(x + 6, y + h - 2, "", 9)
    c.vline(x + 6, y, h, p.hair)
    fy = y + h * (1 - value)
    c.rect(x + 6, fy, 3, h * value, fill=p.ink3)
    c.rect(x - 2, fy - 3, 13, 7, fill=p.panel2, outline=p.ink3)
    c.rect(x + 2, fy, 5, 1.6, fill=p.ink1)
    # rotated name: letters stacked, the way a sidebar reads
    for i, ch in enumerate(name.upper()):
        c.text(x - 12, y + h / 2 - len(name) * 4 + i * 9, ch, 8, "medium",
               p.ink4, "ma")


def switch(c, x, y, on, w=26, h=13):
    p = c.pal
    c.rect(x, y, w, h, fill=p.accent if on else p.hair, radius=h / 2)
    cx = x + w - h / 2 - 1 if on else x + h / 2 + 1
    c.disc(cx, y + h / 2, h / 2 - 1.6, p.paper if on else p.panel2)


def field(c, x, y, w, name, value, suffix=None, h=26, focus=False):
    p = c.pal
    label(c, x, y, name)
    c.rect(x, y + 12, w, h, fill=p.field,
           outline=p.accent if focus else p.hair, radius=2)
    c.text(x + 8, y + 12 + h / 2, value, 11, "regular", p.ink1, "lm")
    if suffix:
        c.text(x + w - 8, y + 12 + h / 2, suffix, 10, "regular", p.ink4, "rm")


def button(c, x, y, w, label_, kind="line", h=27, glyph_name=None):
    p = c.pal
    if kind == "solid":
        c.rect(x, y, w, h, fill=p.ink1, radius=2)
        col = p.on_ink
    elif kind == "outline":
        c.rect(x, y, w, h, fill=None, outline=p.ink3, radius=2)
        col = p.ink1
    elif kind == "danger":
        c.rect(x, y, w, h, fill=None, outline=p.danger, radius=2)
        col = p.danger
    elif kind == "line":
        c.rect(x, y, w, h, fill=p.panel2, outline=p.hair, radius=2)
        col = p.ink2
    else:
        col = p.ink2
    tx = x + w / 2
    if glyph_name:
        gw = c.width_of(label_, 11, "medium")
        glyph(c, glyph_name, x + w / 2 - gw / 2 - 14, y + h / 2 - 7, 14, col, 1.3)
        tx = x + w / 2 + 7
    c.text(tx, y + h / 2, label_, 11, "medium", col, "mm")


def tabs(c, x, y, w, names, active, h=26, fill=None):
    p = c.pal
    if fill:
        c.rect(x, y, w, h, fill=fill)
    n = len(names)
    cw = w / n
    for i, nm in enumerate(names):
        col = p.ink1 if i == active else p.ink3
        c.text(x + cw * i + cw / 2, y + h / 2, nm, 10, "medium", col, "mm",
               tracking=0.5)
        if i == active:
            c.hline(x + cw * i + 6, y + h - 1, cw - 12, p.hair2, 2)
    c.hline(x, y + h - 0.5, w, p.hair)


def row(c, x, y, w, h, name, glyph_name=None, selected=False, thumb=None,
        right=None, dim=False, sub=None):
    p = c.pal
    if selected:
        c.rect(x, y, w, h, fill=p.accent)
    tx = x + 8
    if thumb:
        c.rect(tx, y + (h - thumb[1]) / 2, thumb[0], thumb[1], fill=p.paper,
               outline=p.hair)
        tx += thumb[0] + 8
    if glyph_name:
        glyph(c, glyph_name, tx, y + (h - 14) / 2, 14,
              p.ink2 if not selected else p.paper, 1.3)
        tx += 20
    c.text(tx, y + h / 2, name, 11, "regular",
           p.paper if selected else (p.ink4 if dim else p.ink1), "lm")
    if right:
        c.text(x + w - 8, y + h / 2, right, 10, "regular",
               p.ink2 if selected else p.ink4, "rm")
    c.hline(x, y + h - 0.5, w, p.hair)


def page(c, x, y, w, h, pal=None, edge=None):
    """The page on the desk: paper, one hairline, no shadow."""
    c.rect(x, y, w, h, fill=(pal or c.pal).paper,
           outline=edge or c.pal.hair2)


def fit(w_avail, h_avail, ratio):
    pw = min(w_avail, h_avail * ratio)
    return pw, pw / ratio


def save(c, name):
    c.save(name)


def progress(c, x, y, w, value, h=2):
    p = c.pal
    c.rect(x, y, w, h, fill=p.hair)
    c.rect(x, y, max(1, w * value), h, fill=p.ink3)
    c.rect(x + w * value - 2, y - 3, 2.5, h + 6, fill=p.ink1)


def swatch(c, x, y, w, h, fill, outline=None, radius=0):
    c.rect(x, y, w, h, fill=fill, outline=outline or c.pal.hair, radius=radius)


def clipped(c, x, y, w, h, fn, fill=None):
    """Draw `fn` into a box that cannot bleed.

    Skyline and hatch are drawn with a pen that does not know about frames; a page
    that clips them is how a real illustration is cropped to its canvas.
    """
    sub = C(w=max(2, round(w)), h=max(2, round(h)), bg=fill or c.pal.paper)
    sub.pal = c.pal
    fn(sub)
    c.img.paste(sub.img, (round(x * S), round(y * S)))


def status_bar(c, left, right_items, y=None):
    """One strip, one rhythm: the same footer on every workspace."""
    p = c.pal
    y = (H - ST) if y is None else y
    c.rect(0, y, W, ST, fill=p.chrome)
    c.rect(0, y, W, 1, fill=p.hair)
    c.text(12, y + ST / 2, left, 10, "regular", p.ink3, "lm")
    rx = W - 12
    for i, item in enumerate(reversed(right_items)):
        c.text(rx, y + ST / 2, item, 10, "regular", p.ink3, "rm")
        rx -= c.width_of(item, 10) + 18
        if i < len(right_items) - 1:
            c.text(rx + 9, y + ST / 2, "\u00b7", 10, "regular", p.ink4, "rm")
