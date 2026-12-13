# New project

Four screens, added to the design and **not approved**. No QML.

The top bar is a menu bar, so a project starts in a menu: `File → New project`. That is
the only way in — no workspace tabs, no plus button in a corner, no second door.

## The three types

The type is the first decision and the only one that changes the rest of the sheet. It is
three cards across the top, because on a 1200 pt wide screen the choice is a row, not a
list you have to scroll.

| Type | What it is | What it asks for |
| --- | --- | --- |
| **Illustration** | one page, one surface | canvas, resolution, background, layer template |
| **Multi-page project** | a stack of pages on one layout | pages, page size, one template on every page, export |
| **Animation** | drawings on an exposure sheet, played at a frame rate | canvas, frame rate, frames, exposure, levels |

**"Storyboard" is gone.** It named one use of a multi-page project and left the other two
— comic pages, picture books — with nowhere to go. The middle type is a **multi-page
project**: many pages, one layout, drawn page by page, with an imported template locked on
all of them. A board is what you get when you pick it and set the page to 16:10.

## The sheet

One sheet, 1256 × 792 pt, centred on the shell: title and one line of explanation, the
three types, `Settings` in two columns — the settings that the type has on the left, what
you are about to get on the right — and a footer that says *nothing is created until
Create is pressed*.

- **Only the settings the type has.** Illustration is never shown a frame rate; animation
  is never asked for a dpi.
- **The preview is the page, not a thumbnail in a frame.** Illustration shows the sheet at
  its true proportions with the size on it; multi-page shows six of its pages, each with
  the template's frame and note lines; animation shows the sheet the project will open
  with — the frame column and one level, blank, drawing numbers on twos.
- **One primary button, named for what it makes:** `Create illustration`, `Create 24
  pages`, `Create animation`. The number in the label is the number in the field.

## Screens

| # | Screen | File |
| --- | --- | --- |
| 04 | File — the menu, New project at the top | `docs/design/mockups/v7/04-file-menu-1920x1200.png` |
| 05 | New project — Illustration | `docs/design/mockups/v7/05-new-project-illustration-1920x1200.png` |
| 06 | New project — Multi-page | `docs/design/mockups/v7/06-new-project-multi-page-1920x1200.png` |
| 07 | New project — Animation | `docs/design/mockups/v7/07-new-project-animation-1920x1200.png` |

Built by `tools/design/v7_project.py`; the gallery is `docs/design/mockups/v7/index.html`.

Screens 01–03 of this study are the colour panel (`14-colour-panel.md`).

## What is not there

No recent-projects list (that is `Open recent`), no templates gallery, no page-size maths
beyond the four presets, no custom presets saved between projects. Each is a decision, none
of them was asked for.

## Review copy

https://docs.google.com/document/d/1Ll-FE6k-MB9kcDSMxFn1QqwRd_379RkggSIayO5mryY
