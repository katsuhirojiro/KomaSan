"""Koma-San — the new-project sheet, in the seventh study's language.

04  File — the menu, with *New project* at the top of it
05  New project — Illustration
06  New project — Multi-page
07  New project — Animation

The type is the first decision and the only one that changes the rest of the sheet.
"Storyboard" is gone: the middle type is a **multi-page project** — a stack of pages on
one layout, which is what a board, a comic and a picture book all are.
"""

from __future__ import annotations

import os
import sys

import v7kit as k
from v7kit import (C, W, H, TOPBAR, CX0, CX1, SHELL, SHELL2, WELL, HAIR, HAIR2,
                   INK1, INK2, INK3, INK4, PAPER, PENCIL, ART, CLAY, blend,
                   glyph, menubar, tools_left, gauges_left, strip_right,
                   TOOLS_ILLUS)
import v7 as shell

# --- the sheet ---------------------------------------------------------------

SX, SY, SW = 140, 84, 1256
SH = 792
PAD = 40
IX = SX + PAD                 # 180
IW = SW - 2 * PAD             # 1176
CARD_W = (IW - 32) / 3        # 381.3
COL_W = 640
COL2_X = IX + COL_W + 40      # 860
COL2_W = IW - COL_W - 40      # 496


def sheet(c, title, sub):
    c.rect(SX, SY, SW, SH, fill=SHELL2)
    c.rect(SX, SY, SW, SH, outline=HAIR2, width=1)
    c.text(IX, SY + 32, title, 24, "semibold", INK1)
    c.text(IX, SY + 68, sub, 12, "regular", INK3)
    glyph(c, "close", SX + SW - 54, SY + 36, 17, INK3, 1.4, bg=SHELL2)
    c.line(SX, SY + 100, SX + SW, SY + 100, HAIR, 1)

    c.text(IX, SY + 118, "Type", 11.5, "regular", INK4)
    c.text(IX, SY + 282, "Settings", 11.5, "regular", INK4)

    c.line(SX, SY + SH - 80, SX + SW, SY + SH - 80, HAIR, 1)
    c.text(IX, SY + SH - 54, "Nothing is created until Create is pressed.",
           11.5, "regular", INK4)


def type_card(c, x, y, icon, name, desc, sel):
    fill = "#343434" if sel else SHELL2
    c.rect(x, y, CARD_W, 116, fill=fill,
           outline=CLAY if sel else HAIR, width=1.5 if sel else 1)
    glyph(c, icon, x + 22, y + 24, 22, INK2 if sel else INK3, 1.5, bg=fill)
    c.text(x + 58, y + 27, name, 15, "semibold", INK1 if sel else INK2)
    for i, line in enumerate(desc):
        c.text(x + 22, y + 64 + i * 18, line, 11.5, "regular", INK3)
    if sel:
        glyph(c, "check", x + CARD_W - 30, y + 26, 16, CLAY, 1.6, bg=fill)


def type_row(c, sel):
    cards = [
        ("pen", "Illustration",
         ["One page and one surface: layers,", "brushes, vector and raster."]),
        ("sheet", "Multi-page project",
         ["A stack of pages on one layout —", "a board, a comic, a picture book."]),
        ("play", "Animation",
         ["Drawings on an exposure sheet,", "played back at a frame rate."]),
    ]
    for i, (icon, name, desc) in enumerate(cards):
        type_card(c, IX + i * (CARD_W + 16), SY + 142, icon, name, desc, i == sel)


# --- controls ----------------------------------------------------------------

def field(c, x, y, w, label, value, unit="", chev=False):
    c.text(x, y, label, 11.5, "regular", INK3)
    c.rect(x, y + 20, w, 36, fill=WELL, outline=HAIR, width=1, radius=3)
    c.text(x + 12, y + 31, value, 13.5, "medium", INK1)
    if unit:
        c.text(x + w - (30 if chev else 12), y + 32, unit, 11, "regular", INK4, "ra")
    if chev:
        glyph(c, "caret", x + w - 20, y + 30, 12, INK4, 1.3, bg=WELL)


def stepper(c, x, y, w, label, value):
    c.text(x, y, label, 11.5, "regular", INK3)
    c.rect(x, y + 20, w, 36, fill=WELL, outline=HAIR, width=1, radius=3)
    glyph(c, "minus", x + 12, y + 31, 14, INK3, 1.3, bg=WELL)
    c.text(x + w / 2, y + 30, str(value), 13.5, "medium", INK1, "ma")
    glyph(c, "plus", x + w - 26, y + 31, 14, INK3, 1.3, bg=WELL)


def chips(c, x, y, w, label, options, sel):
    c.text(x, y, label, 11.5, "regular", INK3)
    n = len(options)
    gap = 8
    cw = (w - gap * (n - 1)) / n
    for i, opt in enumerate(options):
        bx = x + i * (cw + gap)
        on = i == sel
        c.rect(bx, y + 20, cw, 34, fill="#343434" if on else None,
               outline=HAIR2 if on else HAIR, width=1, radius=3)
        c.text(bx + cw / 2, y + 30, opt, 11.5, "medium" if on else "regular",
               INK1 if on else INK3, "ma")


def setting_row(c, x, y, w, label, value, swatch=None, chevron=False):
    c.text(x, y, label, 12, "regular", INK3)
    vx = x + w
    if chevron:
        vx -= 14
        glyph(c, "caret", x + w - 10, y - 1, 13, INK4, 1.3, bg=SHELL2)
    c.text(vx, y, value, 12, "medium", INK1, "ra")
    if swatch:
        tx = x + w - 14 - c.tw(value, 12, "medium") - 26
        c.rect(tx, y - 1, 20, 14, fill=swatch, outline=HAIR2, width=1, radius=2)
    c.line(x, y + 26, x + w, y + 26, HAIR, 1)


def primary(c, label):
    w = 232
    x = SX + SW - PAD - w
    y = SY + SH - 60
    c.rect(x, y, w, 38, fill=CLAY, radius=3)
    c.text(x + w / 2, y + 12, label, 12.5, "medium", "#F8F4EC", "ma")


def secondary(c, label):
    x = SX + SW - PAD - 232 - 30
    c.text(x, SY + SH - 49, label, 12.5, "regular", INK2, "ra")


# --- previews ----------------------------------------------------------------

def preview_page(c, x, y, w, h, inner=None, caption="", cx=None, fill=PAPER):
    x = x if cx is None else cx - w / 2
    if fill:
        c.rect(x, y, w, h, fill=fill, outline=HAIR2, width=1)
    if inner:
        inner(c, x, y, w, h)
    if caption:
        c.text(x, y + h + 14, caption, 11, "regular", INK4)


def _illus_inner(c, x, y, w, h):
    c.text(x + w / 2, y + h / 2 - 6, "3 200 × 2 400 px", 12, "regular",
           "#8A8477", "ma")
    c.rect(x + 26, y + 26, w - 52, h - 52, outline="#DCD5C3", width=1)


def _pages_inner(c, x, y, w, h):
    pw, ph, gap = 140, 87, 18
    for r in range(2):
        for col in range(3):
            px = x + 20 + col * (pw + gap)
            py = y + r * (ph + gap)
            c.rect(px, py, pw, ph, fill=PAPER, outline="#BEB7A6", width=1)
            c.rect(px + 10, py + 9, pw - 20, ph - 32, outline="#C9C2B0", width=1)
            c.line(px + 10, py + ph - 16, px + pw - 10, py + ph - 16, "#C9C2B0", 1)
            c.line(px + 10, py + ph - 10, px + pw - 34, py + ph - 10, "#C9C2B0", 1)
            c.text(px + pw - 8, py + ph - 22, str(r * 3 + col + 1), 8,
                   "regular", "#A79F8C", "ra")


def _anim_inner(c, x, y, w, h):
    rowh, fw, lw = 22, 90, 356
    x0, y0 = x + 26, y + 8
    c.line(x0 + fw, y0 + 16, x0 + fw, y0 + 18 + 12 * rowh, "#C9C2B0", 1)
    c.text(x0 + fw / 2, y0 + 5, "1", 9, "regular", "#8A8477", "ma")
    c.text(x0 + fw + 12, y0 + 5, "C Koma", 9, "regular", "#8A8477")
    c.line(x0, y0 + 16, x0 + fw + lw, y0 + 16, "#C9C2B0", 1)
    for i in range(12):
        ry = y0 + 18 + i * rowh
        c.line(x0, ry + rowh - 1, x0 + fw + lw, ry + rowh - 1, "#DDD6C4", 1)
        c.text(x0 + fw / 2, ry + 6, str(i + 1), 9, "regular", "#8A8477", "ma")
    for i in range(6):
        ry = y0 + 18 + i * 2 * rowh
        c.text(x0 + fw + 12, ry + 6, str(i + 1), 10, "medium", "#57534A")


# --- 04 ---------------------------------------------------------------------

def screen_file():
    """Where it lives: the menu, with New project at the top of it."""
    c = C()
    menubar(c, "rooftop-chase", zoom="74 %")
    shell.canvas(c)
    tools_left(c, active="Ink brush")
    gauges_left(c, "120", 0.47, "px", "86", 0.86, brush=("Wash", "Bristle"))
    strip_right(c, colour=ART, layers="6")

    # the word under the finger
    c.rect(8, 4, 52, 34, fill="#313131", radius=3)
    c.text(16, 12, "File", 11.5, "regular", INK1)

    items = [("New project", True), ("Open…", False), ("Open recent", "sub"),
             ("—", False), ("Save", False), ("Export", "sub"), ("—", False),
             ("Settings…", False), ("Close project", False)]
    mx, my, mw = 10, 46, 248
    rowh, seph, pad = 32, 9, 8
    mh = pad * 2 + 32 * 7 + seph * 2
    c.rect(mx, my, mw, mh, fill="#2E2E2E", outline=HAIR2, width=1, radius=4)

    y = my + pad
    for label, on in items:
        if label == "—":
            c.line(mx + 12, y + 4, mx + mw - 12, y + 4, HAIR, 1)
            y += seph
            continue
        if on is True:
            c.rect(mx + 6, y, mw - 12, rowh, fill="#3D3D3D", radius=2)
            c.rect(mx + 6, y + 3, 2, rowh - 6, fill=CLAY)
            c.text(mx + 20, y + 9, label, 12.5, "medium", INK1)
        else:
            c.text(mx + 20, y + 9, label, 12.5, "regular", INK2)
            if on == "sub":
                glyph(c, "caret", mx + mw - 26, y + 10, 12, INK4, 1.3, bg="#2E2E2E")
        y += rowh
    return c, "04-file-menu"


# --- 05 / 06 / 07 ------------------------------------------------------------

R1, R2, R3, R4, R5, R6, RS = 300, 370, 442, 512, 588, 632, 682


def _name_field(c, value):
    field(c, IX, SY + R1, COL_W, "Project name", value)


def screen_illustration():
    c = C()
    menubar(c, doc=False, zoom="")
    sheet(c, "New project",
          "A project is a document. The type decides what the shell opens with.")
    type_row(c, 0)
    _name_field(c, "rooftop-chase")
    chips(c, IX, SY + R2, COL_W, "Canvas",
          ["Screen", "Print", "Square", "Landscape"], 1)
    field(c, IX, SY + R3, 308, "Width", "3 200", "px")
    field(c, IX + 332, SY + R3, 308, "Height", "2 400", "px")
    field(c, IX, SY + R4, 308, "Resolution", "300", "dpi")
    field(c, IX + 332, SY + R4, 308, "Layers", "3", "template")
    setting_row(c, IX, SY + R5, COL_W, "Background", "Paper white",
                swatch=PAPER, chevron=True)
    setting_row(c, IX, SY + R6, COL_W, "Layer template",
                "Line art · Colour · Sketch", chevron=True)
    c.text(IX, SY + RS, "271 × 203 mm at 300 dpi · 4 : 3 · 37.9 MB", 11.5,
           "regular", INK4)

    preview_page(c, COL2_X, SY + R1, 440, 330, _illus_inner,
                 "one page · the sheet fills the screen, not a frame inside it",
                 cx=COL2_X + COL2_W / 2)
    secondary(c, "Cancel")
    primary(c, "Create illustration")
    return c, "05-new-project-illustration"


def _button(c, x, y, w, label, h=36):
    c.rect(x, y, w, h, outline=HAIR2, width=1, radius=3)
    c.text(x + w / 2, y + 11, label, 12, "medium", INK2, "ma")


def screen_multi_page():
    """The type that needed the most options, set out so none of them is buried."""
    c = C()
    menubar(c, doc=False, zoom="")
    sheet(c, "New project",
          "A project is a document. The type decides what the shell opens with.")
    type_row(c, 1)

    n, j = 296, 58                       # first row, row pitch
    field(c, IX, SY + n, COL_W, "Project name", "rooftop-chase")
    field(c, IX, SY + n + j, COL_W - 96, "Save in", "KomaSan / rooftop-chase")
    _button(c, IX + COL_W - 88, SY + n + j + 20, 88, "Change…")

    chips(c, IX, SY + n + 2 * j, COL_W, "Page",
          ["Board 16:10", "A4", "A5", "Custom"], 0)
    field(c, IX, SY + n + 3 * j, 308, "Width", "1 920", "px")
    field(c, IX + 332, SY + n + 3 * j, 308, "Height", "1 200", "px")
    field(c, IX, SY + n + 4 * j, 308, "Resolution", "300", "dpi")
    field(c, IX + 332, SY + n + 4 * j, 308, "Colour", "Monochrome", chev=True)
    stepper(c, IX, SY + n + 5 * j, 308, "Pages", 24)
    field(c, IX + 332, SY + n + 5 * j, 308, "Template", "frame.png", "PNG · JPG · TIFF")

    c.text(IX, SY + n + 5 * j + 64, "the template is copied into every page — "
           "including the pages you add later", 11.5, "regular", INK4)

    preview_page(c, COL2_X, SY + 280, COL2_W, 192, _pages_inner,
                 "one layout, twenty-four pages, the template on all of them",
                 cx=COL2_X + COL2_W / 2, fill=None)
    setting_row(c, COL2_X, SY + 588, COL2_W, "Binding",
                "Left · page 1 on the right", chevron=True)
    setting_row(c, COL2_X, SY + 626, COL2_W, "Facing pages",
                "Combined into spreads", chevron=True)
    setting_row(c, COL2_X, SY + 664, COL2_W, "Cover",
                "Separate · colour, 350 dpi", chevron=True)

    secondary(c, "Cancel")
    primary(c, "Create 24 pages")
    return c, "06-new-project-multi-page"


def screen_animation():
    c = C()
    menubar(c, doc=False, zoom="")
    sheet(c, "New project",
          "A project is a document. The type decides what the shell opens with.")
    type_row(c, 2)
    _name_field(c, "rooftop-chase")
    chips(c, IX, SY + R2, COL_W, "Canvas", ["Screen", "4 : 3", "Square"], 0)
    field(c, IX, SY + R3, 308, "Width", "1 920", "px")
    field(c, IX + 332, SY + R3, 308, "Height", "1 200", "px")
    stepper(c, IX, SY + R4, 308, "Frame rate", "12 fps")
    stepper(c, IX + 332, SY + R4, 308, "Frames", "24")
    setting_row(c, IX, SY + R5, COL_W, "Exposure", "On twos", chevron=True)
    setting_row(c, IX, SY + R6, COL_W, "Levels", "A–D · four", chevron=True)
    c.text(IX, SY + RS, "twenty-four frames at twelve a second · two seconds "
           "· four levels before the first stroke", 11.5, "regular", INK4)

    preview_page(c, COL2_X, SY + R1, COL2_W, 306, _anim_inner,
                 "the sheet the project will open with · blank, until it is drawn",
                 cx=COL2_X + COL2_W / 2)
    secondary(c, "Cancel")
    primary(c, "Create animation")
    return c, "07-new-project-animation"


SCREENS = {"04": ("04-file-menu", screen_file),
           "05": ("05-new-project-illustration", screen_illustration),
           "06": ("06-new-project-multi-page", screen_multi_page),
           "07": ("07-new-project-animation", screen_animation)}


def main(argv):
    want = argv[1:] or list(SCREENS)
    for key in want:
        name, fn = SCREENS[key]
        c, _ = fn()
        path = c.save(name + "-1920x1200.png")
        print("wrote", os.path.relpath(path, k.ROOT))


if __name__ == "__main__":
    main(sys.argv)
