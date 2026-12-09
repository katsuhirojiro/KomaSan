// Koma-San — pointer sample labels.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "pointer_state.h"

#include <QStringList>

namespace koma::ui {

QString pointerKindName(koma::paint::PointerKind kind) {
    switch (kind) {
        case koma::paint::PointerKind::Finger:
            return QStringLiteral("Finger");
        case koma::paint::PointerKind::Stylus:
            return QStringLiteral("Stylus");
        case koma::paint::PointerKind::Mouse:
            return QStringLiteral("Mouse");
        case koma::paint::PointerKind::Eraser:
            return QStringLiteral("Eraser");
        case koma::paint::PointerKind::Unknown:
            break;
    }
    return QStringLiteral("Unknown");
}

QString capabilityNames(std::uint8_t capabilities) {
    QStringList names;
    if (capabilities & koma::paint::CapPressure) names << QStringLiteral("pressure");
    if (capabilities & koma::paint::CapTilt) names << QStringLiteral("tilt");
    if (capabilities & koma::paint::CapOrientation) names << QStringLiteral("orientation");
    if (capabilities & koma::paint::CapContactSize) names << QStringLiteral("contact");
    if (capabilities & koma::paint::CapPredicted) names << QStringLiteral("predicted");
    if (names.isEmpty()) return QStringLiteral("position only");
    return names.join(QStringLiteral(", "));
}

}  // namespace koma::ui
