// Koma-San — a live sample of the current tool.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A settings panel that shows numbers and no mark is asking the artist to
// imagine the result. This item draws a real stroke with the *same* code the
// canvas uses - the tool's spec, the dab rasteriser, the grain and the blend -
// so "spacing 0.4" is something you can recognise rather than a value you have
// to remember from another application. Pressure ramps up and then down along the
// stroke, so the pressure response is visible without a tablet in hand.
#pragma once

#include "canvas_controller.h"

#include <QQuickPaintedItem>

namespace koma::ui {

class BrushPreviewItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(koma::ui::CanvasController* controller READ controller WRITE setController
                   NOTIFY controllerChanged)

public:
    explicit BrushPreviewItem(QQuickItem* parent = nullptr);

    CanvasController* controller() const { return m_controller; }
    void setController(CanvasController* controller);

signals:
    void controllerChanged();

protected:
    void paint(QPainter* painter) override;

private:
    CanvasController* m_controller = nullptr;
};

}  // namespace koma::ui
