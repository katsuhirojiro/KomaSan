"""Koma-San — the pages of a multi-page project, in the seventh study's language.

08  New project — Template: any image, copied into every page
09  Pages — the page manager: go to any page, add, delete, duplicate, reorder
10  Pages — a page deleted, live, with its file gone
11  Storage — one folder, written to on every change

The project is a **folder**: an index and one file per page. That is what makes it the
same work whether it is open on the tablet or on a PC, and what makes "saved" mean "the
file is on disk" instead of "the document is dirty".
"""

from __future__ import annotations

import os
import sys

from PIL import Image

import v7kit as k
from v7kit import (C, W, H, TOPBAR, CX0, CX1, LEFT_W, RIGHT_W, SHELL, SHELL2, WELL,
                   HAIR, HAIR2, INK1, INK2, INK3, INK4, PAPER, PAPER2, ART, CLAY,
                   blend, glyph, menubar, tools_left, gauges_left, strip_right,
                   level_bar, paper_fill, cover_crop, TOOLS_ILLUS, S)
from v3kit import ink_paste, paper_clip
import v7_project as pj
from v7_project import (sheet, field, stepper, chips, setting_row, preview_page,
                        primary, secondary, IX, SY, SW, SH, COL_W, COL2_X, COL2_W)

ART_DIR = os.path.join(k.OUT, "art")
ROOFTOP = os.path.join(ART_DIR, "rooftop.png")
FIGURE = os.path.join(k.ROOT, "docs", "design", "mockups", "v3", "art", "figure.png")

# --- a page, drawn as a page -------------------------------------------------

LAYOUTS = {
    0: [(0.00, 0.00, 1.00, 0.54), (0.00, 0.56, 1.00, 1.00)],          # two bands
    1: [(0.00, 0.00, 1.00, 0.34), (0.00, 0.36, 1.00, 0.66),
        (0.00, 0.68, 1.00, 1.00)],                                     # three bands
    2: [(0.00, 0.00, 1.00, 0.56), (0.00, 0.58, 0.49, 1.00),
        (0.51, 0.58, 1.00, 1.00)],                                     # wide + two
    3: [(0.00, 0.00, 0.48, 1.00), (0.50, 0.00, 1.00, 0.48),
        (0.50, 0.50, 1.00, 0.77)],                                     # tall + stack
}


def page_thumb(c, x, y, w, h, seed, notes=True):
    """A page: paper, the template's frame and note lines, and ink in the panels."""
    c.rect(x, y, w, h, fill=PAPER)
    if notes:
        c.rect(x + w * 0.055, y + h * 0.055, w * 0.89, h * 0.80, outline="#D9D2C0", width=1)
        c.line(x + w * 0.055, y + h * 0.905, x + w * 0.945, y + h * 0.905, "#D9D2C0", 1)
        c.line(x + w * 0.055, y + h * 0.945, x + w * 0.70, y + h * 0.945, "#D9D2C0", 1)
    m = w * 0.085
    for i, (x0, y0, x1, y1) in enumerate(LAYOUTS[seed % 4]):
        px, py = x + m + (w - 2 * m) * x0, y + m + (h * 0.78) * y0
        pw, ph = (w - 2 * m) * (x1 - x0) - w * 0.012, (h * 0.78) * (y1 - y0) - h * 0.012
        c.rect(px, py, pw, ph, outline="#CFC7B4", width=1)
        sw, sh = 1408, 768
        cw, ch = sw * 0.45, sh * 0.55
        cx = (seed * 137 + i * 311) % max(1, int(sw - cw))
        cy = (seed * 89 + i * 173) % max(1, int(sh - ch))
        src = ROOFTOP if (seed + i) % 3 else FIGURE
        paper_clip(c, px + 1, py + 1, pw - 2, ph - 2,
                   lambda s, _src=src, _crop=(cx, cy, cx + cw, cy + ch): ink_paste(
                       s, 0, 0, pw - 2, ph - 2, _src, crop=(round(_crop[0]), round(_crop[1]),
                                                            round(_crop[2]), round(_crop[3])),
                       gain=2.6, lo=250.0))


def dim(c, x, y, w, h, amount=0.45):
    """Darken what is already on the canvas — for the sheet that sits on top."""
    box = (round(x * S), round(y * S), round((x + w) * S), round((y + h) * S))
    region = c.img.crop(box)
    dark = Image.new("RGB", region.size, (16, 16, 16))
    c.img.paste(Image.blend(region, dark, amount), box)


# --- chrome shared by the pages screens --------------------------------------

def project_bar(c, right_note=None, zoom="74 %"):
    menubar(c, "rooftop-chase", zoom=zoom)


def pages_view(c):
    c.rect(0, TOPBAR, W, H - TOPBAR, fill=SHELL2)


def pages_header(c, sub, save_text="saved · 2 s ago", dot=INK4,
                 folder="KomaSan/rooftop-chase"):
    c.text(168, 88, "Pages", 22, "semibold", INK1)
    c.text(168, 124, sub, 11.5, "regular", INK3)

    x = W - 34
    glyph(c, "close", x - 15, 98, 15, INK3, 1.4, bg=SHELL2)
    x -= 44
    tw = c.tw(folder, 10.5)
    glyph(c, "sheet", x - tw - 24, 97, 13, INK4, 1.2, bg=SHELL2)
    c.text(x, 100, folder, 10.5, "regular", INK4, "ra")
    x -= tw + 44
    tsw = c.tw(save_text, 10.5)
    c.text(x, 100, save_text, 10.5, "regular", INK3, "ra")
    c.ellipse(x - tsw - 14, 105, 2.6, fill=dot)


def page_manager(c, frames, current, selected=()):
    """The grid: every page at once, the open one edged, the selection in paper."""
    x0, y0 = 168, 176
    tw, th = 176, 110
    gapx, gapy = 20, 46
    for i in range(frames):
        col, row = i % 6, i // 6
        px, py = x0 + col * (tw + gapx), y0 + row * (th + gapy)
        on = i + 1 == current
        page_thumb(c, px, py, tw, th, seed=i)
        if i + 1 in selected:
            c.rect(px - 6, py - 6, tw + 12, th + 12, outline=PAPER, width=1.5)
        if on:
            c.rect(px - 3, py - 3, tw + 6, th + 6, outline=CLAY, width=2)
        c.text(px + tw / 2, py + th + 9, str(i + 1), 11,
               "medium" if on else "regular", INK1 if on else INK4, "ma")


def action_bar(c, primary_label, acts, note):
    by = 806
    c.line(0, 786, W, 786, HAIR, 1)
    pw = c.tw(primary_label, 12.5) + 40
    c.rect(168, by, pw, 40, fill=CLAY, radius=3)
    c.text(168 + pw / 2, by + 12, primary_label, 12.5, "medium", "#F8F4EC", "ma")
    x = 168 + pw + 22
    for a in acts:
        w = c.tw(a, 12) + 34
        c.rect(x, by, w, 40, outline=HAIR2, width=1, radius=3)
        c.text(x + w / 2, by + 12, a, 12, "medium", INK2, "ma")
        x += w + 10
    c.text(W - 34, by + 13, note, 11, "regular", INK4, "ra")
    c.text(168, 880, "", 10)          # the footer line is drawn by the caller


def screen_manager():
    c = C(bg=SHELL2)
    project_bar(c)
    pages_view(c)
    pages_header(c, "rooftop-chase · 24 pages · one layout · one template")
    page_manager(c, 24, current=7, selected=(7,))
    action_bar(c, "Open page 7",
               ["Add page", "Duplicate", "Delete", "Move…", "As spread",
                "Align names"],
               "select a page, then one of these")
    c.text(168, 876, "24 page files · every change written as it happens · "
                     "nothing held in memory", 11, "regular", INK4)
    c.text(W - 34, 876, "1.4 GB free", 11, "regular", INK4, "ra")
    return c, "09-pages-manager"


def screen_delete():
    c = C(bg=SHELL2)
    project_bar(c)
    pages_view(c)
    pages_header(c, "rooftop-chase · 23 pages · page 7 deleted",
                 save_text="writing 8 of 23…", dot=INK2)
    page_manager(c, 23, current=7, selected=(7,))
    action_bar(c, "Open page 7",
               ["Add page", "Duplicate", "Delete", "Move…", "As spread",
                "Align names"],
               "page-07.png erased · 8–24 renumbered 7–23")

    tw_, th_ = 352, 44
    tx, ty = 168, 860
    c.rect(tx, ty, tw_, th_, fill="#3A3A3A", outline=HAIR2, width=1, radius=4)
    c.text(tx + 18, ty + 14, "Page 7 deleted", 12, "medium", INK1)
    c.text(tx + tw_ - 18, ty + 14, "UNDO", 11, "medium", CLAY, "ra")
    c.line(tx + 12, ty + th_ - 4, tx + tw_ - 12, ty + th_ - 4, HAIR, 1)
    c.line(tx + 12, ty + th_ - 4, tx + 12 + (tw_ - 24) * 0.62, ty + th_ - 4, CLAY, 1.6)
    c.text(548, 872, "no confirmation, no pending state — the file is gone, the grid "
                     "has closed the gap, and Undo puts the file back", 11,
           "regular", INK4)
    return c, "10-pages-delete"


# --- 08 · the template -------------------------------------------------------

def screen_template():
    c = C()
    pj.menubar(c, doc=False, zoom="")
    # the project sheet, behind, dimmed by a dark veil
    pj.sheet(c, "New project",
             "A project is a document. The type decides what the shell opens with.")
    pj.type_row(c, 1)
    pj.field(c, IX, SY + 296, COL_W, "Project name", "rooftop-chase")
    pj.field(c, IX, SY + 354, COL_W - 96, "Save in", "KomaSan / rooftop-chase")
    pj._button(c, IX + COL_W - 88, SY + 354 + 20, 88, "Change…")
    pj.chips(c, IX, SY + 412, COL_W, "Page",
             ["Board 16:10", "A4", "A5", "Custom"], 0)
    pj.stepper(c, IX, SY + 586, 308, "Pages", 24)
    pj.field(c, IX + 332, SY + 586, 308, "Template", "frame.png", "PNG · JPG · TIFF")
    dim(c, 0, 0, W, H, 0.45)

    # the template sheet
    tx, ty, tw_, th_ = 300, 168, 936, 624
    c.rect(tx, ty, tw_, th_, fill=SHELL2)
    c.rect(tx, ty, tw_, th_, outline=HAIR2, width=1)
    c.text(tx + 36, ty + 30, "Template", 21, "semibold", INK1)
    c.text(tx + 36, ty + 66, "one image, laid under the paper of every page",
           12, "regular", INK3)
    glyph(c, "close", tx + tw_ - 48, ty + 34, 16, INK3, 1.4, bg=SHELL2)
    c.line(tx, ty + 100, tx + tw_, ty + 100, HAIR, 1)

    # the image, on a page
    px, py, pw, ph = tx + 36, ty + 128, 330, 206
    c.rect(px, py, pw, ph, fill=PAPER)
    ink_paste(c, px + 8, py + 8, pw - 16, ph - 16, FIGURE,
              crop=(330, 70, 1090, 700), gain=2.4, lo=250.0, color=(120, 116, 106))
    c.rect(px + 14, py + 14, pw - 28, ph - 28, outline="#C9C2B0", width=1)
    c.line(px + 14, py + ph - 44, px + pw - 14, py + ph - 44, "#C9C2B0", 1)
    c.line(px + 14, py + ph - 30, px + pw - 96, py + ph - 30, "#C9C2B0", 1)
    c.text(px, py + ph + 12, "frame.png · 2 400 × 1 600 · PNG with alpha",
           11, "regular", INK4)
    c.text(px, py + ph + 32, "shown at 100 %, fitted, locked on the page",
           11, "regular", INK4)

    c.text(px, py + ph + 74, "carried by all 24 pages", 11.5, "medium", INK1)
    for i in range(5):
        mx, my = px + i * 62, py + ph + 96
        c.rect(mx, my, 54, 34, fill=PAPER)
        c.rect(mx + 5, my + 4, 44, 18, fill="#DCD5C3")
        c.rect(mx + 5, my + 4, 44, 26, outline="#B5AD9C", width=1)
        c.line(mx + 5, my + 27, mx + 49, my + 27, "#C9C2B0", 1)
        c.line(mx + 5, my + 31, mx + 34, my + 31, "#C9C2B0", 1)
    c.text(px + 5 * 62 + 6, py + ph + 106, "…", 13, "regular", INK4)
    c.text(px, py + ph + 146, "pages 1–24, and every page you add after this",
           11, "regular", INK4)

    rx = tx + 404
    rows = [
        ("File", "frame.png", True),
        ("Accepts", "PNG · JPG · TIFF · PSD · WEBP", False),
        ("Fit", "Contain · centred", True),
        ("Opacity", "100 %", True),
        ("Locked", "yes · on its own layer", True),
    ]
    y = ty + 128
    for label, value, chev in rows:
        setting_row(c, rx, y, tw_ - 404 - 36, label, value, chevron=chev)
        y += 44

    c.line(rx, y + 6, tx + tw_ - 36, y + 6, HAIR, 1)
    c.text(rx, y + 22, "Copied into every page, including the pages you add later.",
           12, "medium", INK1)
    for i, line in enumerate(("Replace it once and all twenty-four pages follow.",
                              "It is a layer on each page, not a page under them:",
                              "you can hide it, unlock it, or draw over it.")):
        c.text(rx, y + 46 + i * 19, line, 11, "regular", INK3)

    c.line(tx, ty + th_ - 78, tx + tw_, ty + th_ - 78, HAIR, 1)
    bx = tx + 36
    for label in ("Import another image…", "Remove"):
        w = c.tw(label, 12) + 34
        c.rect(bx, ty + th_ - 58, w, 38, outline=HAIR2, width=1, radius=3)
        c.text(bx + w / 2, ty + th_ - 46, label, 12, "medium", INK2, "ma")
        bx += w + 10
    dw = 150
    c.rect(tx + tw_ - 36 - dw, ty + th_ - 58, dw, 38, fill=CLAY, radius=3)
    c.text(tx + tw_ - 36 - dw / 2, ty + th_ - 46, "Done", 12.5, "medium", "#F8F4EC", "ma")
    return c, "08-new-project-template"


# --- 11 · storage ------------------------------------------------------------

def screen_storage():
    c = C()
    pj.menubar(c, doc=False, zoom="")
    pj.sheet(c, "New project",
             "A project is a document. The type decides what the shell opens with.")
    pj.type_row(c, 1)
    pj.field(c, IX, SY + 296, COL_W, "Project name", "rooftop-chase")
    pj.field(c, IX, SY + 354, COL_W - 96, "Save in", "KomaSan / rooftop-chase")
    pj._button(c, IX + COL_W - 88, SY + 354 + 20, 88, "Change…")
    pj.chips(c, IX, SY + 412, COL_W, "Page",
             ["Board 16:10", "A4", "A5", "Custom"], 0)
    pj.stepper(c, IX, SY + 470, 308, "Pages", 24)
    pj.field(c, IX + 332, SY + 470, 308, "Template", "frame.png", "PNG · JPG · TIFF")

    # the storage sheet, on the right half
    tx, ty, tw_, th_ = 852, 352, 504, 468
    c.rect(tx, ty, tw_, th_, fill="#2E2E2E")
    c.rect(tx, ty, tw_, th_, outline=HAIR2, width=1)
    c.text(tx + 28, ty + 24, "Where it saves", 17, "semibold", INK1)
    glyph(c, "close", tx + tw_ - 46, ty + 28, 14, INK3, 1.3, bg="#2E2E2E")
    c.text(tx + 28, ty + 54, "a folder you choose, on this tablet or on a drive "
                             "you already use", 11.5, "regular", INK3)
    c.line(tx, ty + 84, tx + tw_, ty + 84, HAIR, 1)

    # the folder, with its files
    fx, fy = tx + 28, ty + 104
    glyph(c, "sheet", fx, fy, 16, INK3, 1.3, bg="#2E2E2E")
    c.text(fx + 26, fy + 1, "rooftop-chase/", 12.5, "medium", INK1)
    c.text(tx + tw_ - 28, fy + 2, "1.4 GB free", 10.5, "regular", INK4, "ra")
    files = ["index.koma", "page-001.png", "page-002.png", "…", "page-024.png",
             "frame.png  (the template)"]
    for i, f in enumerate(files):
        c.text(fx + 26, fy + 28 + i * 19, f, 11, "regular", INK3)

    ry = ty + 258
    rows = [("Written", "on every change · no Save button"),
            ("Deleted", "the page's file is erased, at once"),
            ("Elsewhere", "open the folder on a PC — same 24 pages"),
            ("Sync", "Google Drive · this folder")]
    for label, value in rows:
        setting_row(c, tx + 28, ry, tw_ - 56, label, value)
        ry += 44

    c.line(tx, ty + th_ - 52, tx + tw_, ty + th_ - 52, HAIR, 1)
    c.text(tx + 28, ty + th_ - 34, "Nothing is buffered, so there is nothing to "
                                   "reconcile when you move between devices.", 11,
           "regular", INK4)
    return c, "11-storage"


SCREENS = {"08": ("08-new-project-template", screen_template),
           "09": ("09-pages-manager", screen_manager),
           "10": ("10-pages-delete", screen_delete),
           "11": ("11-storage", screen_storage)}


def main(argv):
    want = argv[1:] or list(SCREENS)
    for key in want:
        name, fn = SCREENS[key]
        c, _ = fn()
        path = c.save(name + "-1920x1200.png")
        print("wrote", os.path.relpath(path, k.ROOT))


if __name__ == "__main__":
    main(sys.argv)
