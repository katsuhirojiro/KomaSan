# Pages

A multi-page project, drawn as Clip Studio Paint draws it and saved as nothing that app
has: **a folder**. Five screens, added to the design, **not approved**. No QML.

## Why a folder

A multi-page project is not a document with pages inside it. It is a folder of page files
with one index:

```
rooftop-chase/
  index.koma          order, page size, binding, the template's name
  page-001.png
  page-002.png
  …
  page-024.png
  frame.png           the template
```

That one decision makes three of the things you asked for fall out:

- **It saves in a folder wherever you want** — the tablet's storage, an SD card, a synced
  Drive or OneDrive folder. The folder is the project; nothing else has to exist.
- **It is the same work on a PC** — open the same folder with the same app and every page
  is there, no import, no conversion, no "which copy is newer".
- **It saves live, adds live, deletes live** — there is no dirty document and no Save
  button. A stroke is written to its page file; adding a page writes a file; deleting a
  page erases one. The only progress the app ever shows is *which file it is writing*.

Undo still exists (a delete is a file move into the undo journal), but there is never a
"saved / unsaved" distinction to get wrong.

## The template — any image, on every page

`New project → Template` takes **PNG, JPG, TIFF, PSD or WEBP**, any size, alpha or not.
It is laid under the paper as **one locked layer on each page**, so:

- it is **copied into every page**, including the pages you add afterwards;
- replacing it updates all twenty-four at once;
- it can be hidden, unlocked, faded or drawn over per page, because it is a layer and not
  a page beneath them;
- it is a real file in the project folder (`frame.png`), so the folder alone reproduces
  the work.

This is the one place where the design deliberately beats CSP: on CSP's Android builds a
multi-page work is saved inside the app; here the folder is chosen by you, and the same
folder is opened on a PC.

## The page manager

One grid, every page, the open one edged in clay. Tap a page to open it — that is the only
way between pages, and the reason there is no second navigator.

| Action | What it does, live |
| --- | --- |
| **Add page** | writes a new page file after the selected page, with the template on it |
| **Duplicate** | copies the page file, so both pages stay independent |
| **Delete** | erases the page file and renumbers the rest (Undo puts the file back) |
| **Move…** | drag a page; the index is rewritten, the files keep their names |
| **As spread** | pairs two pages into one spread (and back again) |
| **Align names** | renames the files to match the order CSP has to be told to do |

Screens 09 and 10 show the same grid before and after a delete: twenty-four pages, then
twenty-three, with nothing to confirm and nothing to save.

## The options that were missing

The multi-page sheet now asks for: project name, **the folder it saves into**, page preset
and size, resolution, colour (mono / grey / colour), page count, **the template**, binding
(left or right, and where page 1 falls), facing pages as spreads, and a separate cover at
its own dpi. Export is a `File → Export` verb, not a setup field.

## Screens

| # | Screen | File |
| --- | --- | --- |
| 06 | New project — Multi-page, with the full option set | `docs/design/mockups/v7/06-new-project-multi-page-1920x1200.png` |
| 08 | New project — the template | `docs/design/mockups/v7/08-new-project-template-1920x1200.png` |
| 09 | Pages — the page manager | `docs/design/mockups/v7/09-pages-manager-1920x1200.png` |
| 10 | Pages — a page deleted, live | `docs/design/mockups/v7/10-pages-delete-1920x1200.png` |
| 11 | Where it saves | `docs/design/mockups/v7/11-storage-1920x1200.png` |

Built by `tools/design/v7_project.py` (06) and `tools/design/v7_pages.py` (08–11).
Gallery: `docs/design/mockups/v7/index.html`.

## What is not there

No page settings per page (a page inherits the project's size), no import of pages from
other projects, no batch export dialog, no cover templates. Each is a decision; none of
them was asked for.

## Reference

- Clip Studio Paint, *Page Manager* — thumbnails of every page, tap to open, drag to
  reorder, add / duplicate / delete / replace / import, combine into spreads, "align page
  file names": <https://help.clip-studio.com/en-us/manual_en/570_pages/Page_Manager.htm>
- Clip Studio Paint, *Creating a multi-page file* — a destination folder, a page management
  file and one page file per page: <http://www.clip-studio.com/site/gd_en/csp/userguide/csp_userguide/650_page_management/650_page_management_make.htm>

## Review copy

https://docs.google.com/document/d/1rhEAQkazH2B2w8hEdMxsP_53-91UlsQbhFHnZzz-c-0
