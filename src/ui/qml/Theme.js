// Koma-San — design tokens.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One file owns every colour, size, weight, radius and metric in the interface.
// A screen that needs a number takes it from here; a number that is written into
// a screen instead of taken from here is a bug the next screen will inherit.
//
// The palette was measured, not chosen by taste: every text colour below states
// its contrast against `panel` in docs/design/08-visual-identity.md §2.1, and the
// accent rule that follows from those numbers is absolute — an accent fill always
// carries dark graphite text, never white (6.74:1 against 2.51:1).
//
// `.pragma library` keeps this a pure value module: no QML context, no bindings,
// nothing that can change at run time. The interface is static by design; only
// state changes, and state is a surface, not a different colour family.
.pragma library

// --- surfaces ---------------------------------------------------------------
var canvas = "#0B0D10";       // the backdrop behind the page
var window = "#101318";       // rail, gutters
var chrome = "#15181E";       // bars, status line, filmstrip
var panel = "#1A1E25";        // docked panels, sheets
var raised = "#20252D";       // menus, dialogs, selected rows
var control = "#262C35";      // field and chip rest state
var controlHover = "#2E353F";
var controlActive = "#39414C";
var hairline = "#2A313A";
var page = "#FBFAF7";         // paper: the one warm surface in the product
var pageEdge = "#3A4149";

// --- ink --------------------------------------------------------------------
var ink100 = "#EDEFF3";       // 14.52:1 on panel
var ink300 = "#B6BDC7";       // 8.83:1
var ink500 = "#8A93A0";       // 5.38:1
var ink700 = "#5E6673";       // 3.10:1 — disabled and frame numbers only

// --- one accent -------------------------------------------------------------
var accent = "#7E9AC0";       // 5.79:1 on panel; 6.74:1 under canvas ink
var accentText = "#AAC0DA";   // 8.96:1
var accentWash = "#2B394A";   // selected row / active tool surface
var accentDeep = "#5C7796";

// --- meaning ----------------------------------------------------------------
var danger = "#C86A5E";       // 4.52:1
var warning = "#C99A4E";      // 6.54:1
var success = "#7FA07F";      // 5.76:1

// --- type -------------------------------------------------------------------
// Five sizes, three weights, one family. Inter ships with the application.
var fontFamily = "Inter";
var fontFallback = "Roboto";

var displaySize = 20;
var titleSize = 15;
var bodySize = 13;
var labelSize = 12;
var metaSize = 11;

var weightRegular = 400;      // Font.Normal
var weightMedium = 500;
var weightSemibold = 600;

var trackingMeta = 0.4;       // px, for the uppercase micro labels only

// --- spacing: a 4 px grid with a 2 px half step ------------------------------
var space2 = 2;
var space4 = 4;
var space6 = 6;
var space8 = 8;
var space12 = 12;
var space16 = 16;
var space24 = 24;
var space32 = 32;

// --- radii ------------------------------------------------------------------
var radiusChrome = 0;
var radiusSwatch = 2;
var radiusControl = 4;
var radiusPanel = 6;
var radiusSheet = 8;

// --- metrics ----------------------------------------------------------------
var chromeHeight = 44;
var railWidth = 56;
var railButton = 40;
var statusHeight = 32;
var panelWidth = 272;
var filmstripHeight = 104;
var sheetWidth = 660;

var controlHeight = 32;
var controlHeightCompact = 28;
var touchTarget = 40;         // the minimum a finger may be asked to hit
var iconSize = 20;
var iconStroke = 1.5;
var listRowHeight = 40;
var swatchSize = 24;

// --- helpers ----------------------------------------------------------------

//! A control's fills for one state, so no screen invents its own hover colour.
function surface(state) {
    switch (state) {
    case "hover": return controlHover;
    case "pressed": return controlActive;
    case "selected": return accentWash;
    case "disabled": return raised;
    default: return control;
    }
}

function ink(state) {
    switch (state) {
    case "selected": return accentText;
    case "disabled": return ink700;
    case "quiet": return ink300;
    case "meta": return ink500;
    default: return ink100;
    }
}

//! Panel width for a canvas of `canvasWidth`: a panel covers the page, it never
//! takes the page, and on a narrow window it may not swallow it either.
function panelWidthFor(canvasWidth) {
    return Math.min(340, Math.max(260, canvasWidth * 0.38));
}

//! The rail narrows before anything else does.
function railWidthFor(windowWidth) {
    if (windowWidth < 900) return 44;
    if (windowWidth < 1100) return 48;
    if (windowWidth < 1400) return 56;
    return 56;
}

//! Transport is the one place where 48 px is worth the space.
function transportButton() { return 48; }
