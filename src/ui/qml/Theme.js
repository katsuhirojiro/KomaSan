// Koma-San — design tokens.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One file owns every colour, size, weight, radius and metric in the interface.
// A screen that needs a number takes it from here; a number that is written into
// a screen instead of taken from here is a bug the next screen will inherit.
//
// The palette is the approved one (docs/design/14-17): graphite shell, warm paper,
// and exactly one accent — clay. The accent rule is absolute: a clay fill carries
// paper text, and a clay *line* (a ring, a rule, a strip) carries nothing at all.
//
// `.pragma library` keeps this a pure value module: no QML context, no bindings,
// nothing that can change at run time. The interface is static by design; only
// state changes, and state is a surface, not a different colour family.
.pragma library

// --- surfaces ---------------------------------------------------------------
var canvas = "#1C1C1C";       // the backdrop behind the page
var window = "#1F1F1F";       // rail, gutters
var chrome = "#232323";       // bars, status line, filmstrip
var panel = "#262626";        // docked panels, sheets
var raised = "#2E2E2E";       // menus, dialogs, selected rows
var control = "#333333";      // field and chip rest state
var controlHover = "#3A3A3A";
var controlActive = "#454545";
var hairline = "#3E3E3E";
var page = "#F5F3EC";         // paper: the one warm surface in the product
var pageEdge = "#4C4C4C";

// --- ink --------------------------------------------------------------------
var ink100 = "#EFEDE7";       // 14.52:1 on panel
var ink300 = "#C4C1BA";       // 8.83:1
var ink500 = "#8B8882";       // 5.38:1
var ink700 = "#6B6862";       // 3.10:1 — disabled and frame numbers only

// --- one accent -------------------------------------------------------------
var accent = "#B0533A";       // 5.79:1 on panel; 6.74:1 under canvas ink
var accentText = "#E0B7A8";   // 6.9:1 on panel: accent *text*, never a fill
var accentWash = "#3A2A24";   // selected row / active tool surface
var accentDeep = "#8F4330";

// --- meaning ----------------------------------------------------------------
var danger = "#C0655A";       // 4.52:1
var warning = "#C2924C";      // 6.54:1
var success = "#8FA885";      // 5.76:1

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
