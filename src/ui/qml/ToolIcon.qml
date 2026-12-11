// Koma-San — the glyphs on the tool rail.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Drawn with the 2D canvas rather than shipped as images: the rail has to stay
// legible at 32 px and at 48 px, on a 240 dpi tablet and on a 96 dpi desktop, and
// a bitmap would be resampled into mush on one of them. One `kind` per tool, and
// the glyph says what the tool *does* (a nib, a chisel, a dotted shading mark),
// not what it is called.
import QtQuick

Canvas {
    id: icon

    //! 0 pencil, 1 sketching pencil, 2 ink pen, 3 marker, 4 eraser, 5 vector pen,
    //! 6 technical pen, 7 shading, 8 freehand, 9 line, 10 curve, 11 select.
    property int kind: 0
    property color ink: "#dbe0e8"
    property color accent: "#7fb0ff"

    implicitWidth: 30
    implicitHeight: 30
    antialiasing: true

    onKindChanged: requestPaint()
    onInkChanged: requestPaint()
    onAccentChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Component.onCompleted: requestPaint()

    function dab(ctx, x, y, r) {
        ctx.beginPath();
        ctx.arc(x, y, r, 0, Math.PI * 2);
        ctx.fill();
    }

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        ctx.clearRect(0, 0, width, height);
        const w = width;
        const h = height;
        const cx = w / 2;
        const cy = h / 2;
        const s = Math.min(w, h) / 30;   // design is drawn on a 30-unit grid

        ctx.lineWidth = 1.6 * s;
        ctx.lineCap = "round";
        ctx.lineJoin = "round";
        ctx.strokeStyle = ink;
        ctx.fillStyle = ink;

        switch (kind) {
        case 0:  // pencil: hexagon body, sharp point
        case 1: {
            ctx.save();
            ctx.translate(cx, cy);
            ctx.rotate(-Math.PI / 4);
            ctx.beginPath();
            ctx.moveTo(-4 * s, -3 * s);
            ctx.lineTo(7 * s, -3 * s);
            ctx.lineTo(11 * s, 0);
            ctx.lineTo(7 * s, 3 * s);
            ctx.lineTo(-4 * s, 3 * s);
            ctx.closePath();
            ctx.fill();
            // the graphite tip
            ctx.fillStyle = kind === 0 ? accent : ink;
            ctx.beginPath();
            ctx.moveTo(7 * s, -3 * s);
            ctx.lineTo(11 * s, 0);
            ctx.lineTo(7 * s, 3 * s);
            ctx.closePath();
            ctx.fill();
            // the band that marks a sketching (soft) pencil
            if (kind === 1) {
                ctx.fillStyle = accent;
                ctx.fillRect(-1 * s, -3 * s, 2 * s, 6 * s);
            }
            ctx.restore();
            break;
        }
        case 2: {  // ink pen: nib and feed
            ctx.save();
            ctx.translate(cx, cy);
            ctx.rotate(-Math.PI / 4);
            ctx.beginPath();
            ctx.moveTo(-9 * s, -3.5 * s);
            ctx.lineTo(4 * s, -3.5 * s);
            ctx.lineTo(9 * s, 0);
            ctx.lineTo(4 * s, 3.5 * s);
            ctx.lineTo(-9 * s, 3.5 * s);
            ctx.closePath();
            ctx.fill();
            ctx.strokeStyle = "#14161a";
            ctx.lineWidth = 1.1 * s;
            ctx.beginPath();
            ctx.moveTo(4 * s, 0);
            ctx.lineTo(8 * s, 0);
            ctx.stroke();
            ctx.restore();
            break;
        }
        case 3: {  // marker: broad chisel on a short barrel
            ctx.save();
            ctx.translate(cx, cy);
            ctx.rotate(-Math.PI / 4);
            ctx.fillRect(-9 * s, -2 * s, 12 * s, 4 * s);
            ctx.beginPath();
            ctx.moveTo(3 * s, -4.5 * s);
            ctx.lineTo(10 * s, -4.5 * s);
            ctx.lineTo(10 * s, 4.5 * s);
            ctx.lineTo(3 * s, 4.5 * s);
            ctx.closePath();
            ctx.fill();
            ctx.restore();
            break;
        }
        case 4: {  // eraser: a block with a softer end
            ctx.save();
            ctx.translate(cx, cy);
            ctx.rotate(Math.PI / 4);
            ctx.fillRect(-9 * s, -4 * s, 18 * s, 8 * s);
            ctx.globalAlpha = 0.45;
            ctx.fillStyle = "#14161a";
            ctx.fillRect(1 * s, -4 * s, 8 * s, 8 * s);
            ctx.restore();
            break;
        }
        case 5: {  // vector pen: a curve with its two control points
            ctx.beginPath();
            ctx.moveTo(4 * s, 24 * s);
            ctx.bezierCurveTo(6 * s, 10 * s, 22 * s, 20 * s, 26 * s, 6 * s);
            ctx.stroke();
            ctx.fillStyle = accent;
            icon.dab(ctx, 4 * s, 24 * s, 2.2 * s);
            icon.dab(ctx, 26 * s, 6 * s, 2.2 * s);
            ctx.globalAlpha = 0.6;
            icon.dab(ctx, 9 * s, 12 * s, 1.4 * s);
            icon.dab(ctx, 21 * s, 18 * s, 1.4 * s);
            ctx.globalAlpha = 1;
            break;
        }
        case 6: {  // technical pen: constant width, ruling
            ctx.save();
            ctx.translate(cx, cy);
            ctx.rotate(-Math.PI / 4);
            ctx.fillRect(-8 * s, -1.1 * s, 12 * s, 2.2 * s);
            ctx.beginPath();
            ctx.moveTo(4 * s, -3 * s);
            ctx.lineTo(11 * s, 0);
            ctx.lineTo(4 * s, 3 * s);
            ctx.closePath();
            ctx.fill();
            ctx.restore();
            break;
        }
        case 7: {  // shading: a build-up of low-density dabs
            ctx.globalAlpha = 0.35;
            icon.dab(ctx, 10 * s, 12 * s, 5 * s);
            icon.dab(ctx, 18 * s, 15 * s, 5 * s);
            icon.dab(ctx, 13 * s, 20 * s, 5 * s);
            ctx.globalAlpha = 0.85;
            icon.dab(ctx, 15 * s, 15 * s, 2.6 * s);
            ctx.globalAlpha = 1;
            break;
        }
        case 8: {  // freehand: a squiggle
            ctx.beginPath();
            ctx.moveTo(5 * s, 20 * s);
            ctx.bezierCurveTo(10 * s, 6 * s, 14 * s, 24 * s, 19 * s, 12 * s);
            ctx.bezierCurveTo(22 * s, 5 * s, 24 * s, 18 * s, 26 * s, 14 * s);
            ctx.stroke();
            break;
        }
        case 9: {  // line: a straight edge between two handles
            ctx.beginPath();
            ctx.moveTo(6 * s, 24 * s);
            ctx.lineTo(24 * s, 7 * s);
            ctx.stroke();
            ctx.fillStyle = accent;
            icon.dab(ctx, 6 * s, 24 * s, 2.4 * s);
            icon.dab(ctx, 24 * s, 7 * s, 2.4 * s);
            break;
        }
        case 10: {  // curve: one bowed segment
            ctx.beginPath();
            ctx.moveTo(6 * s, 23 * s);
            ctx.quadraticCurveTo(15 * s, 3 * s, 25 * s, 22 * s);
            ctx.stroke();
            ctx.fillStyle = accent;
            icon.dab(ctx, 6 * s, 23 * s, 2.2 * s);
            icon.dab(ctx, 25 * s, 22 * s, 2.2 * s);
            break;
        }
        case 11: {  // select: a marching-ants box with a handle
            // Four corner brackets: the same "this box is a selection" reading as a
            // dashed frame, drawn from lines the canvas subset is certain to have.
            const x0 = 6 * s;
            const y0 = 8 * s;
            const x1 = 23 * s;
            const y1 = 21 * s;
            const arm = 5 * s;
            ctx.beginPath();
            ctx.moveTo(x0, y0 + arm); ctx.lineTo(x0, y0); ctx.lineTo(x0 + arm, y0);
            ctx.moveTo(x1 - arm, y0); ctx.lineTo(x1, y0); ctx.lineTo(x1, y0 + arm);
            ctx.moveTo(x1, y1 - arm); ctx.lineTo(x1, y1); ctx.lineTo(x1 - arm, y1);
            ctx.moveTo(x0 + arm, y1); ctx.lineTo(x0, y1); ctx.lineTo(x0, y1 - arm);
            ctx.stroke();
            ctx.fillStyle = accent;
            icon.dab(ctx, 23 * s, 21 * s, 2.6 * s);
            break;
        }
        case 12: {  // vector pen: a node curve with its handles
            ctx.beginPath();
            ctx.moveTo(6 * s, 22 * s);
            ctx.bezierCurveTo(11 * s, 8 * s, 19 * s, 8 * s, 24 * s, 20 * s);
            ctx.stroke();
            ctx.fillStyle = accent;
            icon.dab(ctx, 6 * s, 22 * s, 2.6 * s);
            icon.dab(ctx, 24 * s, 20 * s, 2.6 * s);
            ctx.globalAlpha = 0.5;
            ctx.beginPath();
            ctx.moveTo(6 * s, 22 * s); ctx.lineTo(13 * s, 10 * s);
            ctx.moveTo(24 * s, 20 * s); ctx.lineTo(17 * s, 10 * s);
            ctx.stroke();
            ctx.globalAlpha = 1;
            break;
        }
        case 13: {  // vector erase: a node curve with a cut stroke across it
            ctx.beginPath();
            ctx.moveTo(6 * s, 21 * s);
            ctx.bezierCurveTo(11 * s, 9 * s, 19 * s, 9 * s, 24 * s, 19 * s);
            ctx.stroke();
            ctx.strokeStyle = accent;
            ctx.beginPath();
            ctx.moveTo(14 * s, 6 * s); ctx.lineTo(21 * s, 26 * s);
            ctx.stroke();
            break;
        }
        default:
            icon.dab(ctx, cx, cy, 4 * s);
            break;
        }
    }
}
