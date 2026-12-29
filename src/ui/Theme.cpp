#include "ui/Theme.h"

#include <QPolygonF>

#include <cmath>

namespace jcam::theme {

void drawCameraGlyph(QPainter& painter, const QRectF& box, const QColor& glyph, const QColor& cutout,
                     bool slashed) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(glyph);

    const qreal w = box.width();
    const qreal h = box.height();

    // Top bump (viewfinder hump).
    const QRectF bump(box.left() + 0.285 * w, box.top() + 0.14 * h, 0.26 * w, 0.26 * h);
    painter.drawRoundedRect(bump, 0.055 * w, 0.055 * w);

    // Camera body.
    const QRectF body(box.left() + 0.10 * w, box.top() + 0.30 * h, 0.80 * w, 0.50 * h);
    painter.drawRoundedRect(body, 0.135 * w, 0.135 * w);

    // Lens: outer cut-out ring and inner glass dot.
    const QPointF lens(box.left() + 0.50 * w, box.top() + 0.555 * h);
    painter.setBrush(cutout);
    painter.drawEllipse(lens, 0.16 * w, 0.16 * w);
    painter.setBrush(glyph);
    painter.drawEllipse(lens, 0.075 * w, 0.075 * w);

    // Small indicator light.
    painter.setBrush(cutout);
    painter.drawEllipse(QPointF(box.left() + 0.755 * w, box.top() + 0.405 * h), 0.028 * w, 0.028 * w);

    if (slashed) {
        const QPointF a(box.left() + 0.04 * w, box.top() + 0.04 * h);
        const QPointF b(box.left() + 0.96 * w, box.top() + 0.96 * h);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(cutout, 0.20 * w, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(a, b);
        painter.setPen(QPen(glyph, 0.10 * w, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(a, b);
    }

    painter.restore();
}

QPixmap cameraGlyphPixmap(int logicalSize, const QColor& glyph, const QColor& cutout, bool slashed) {
    constexpr qreal kDpr = 2.0;
    QPixmap pixmap(qRound(logicalSize * kDpr), qRound(logicalSize * kDpr));
    pixmap.setDevicePixelRatio(kDpr);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    drawCameraGlyph(painter, QRectF(0.0, 0.0, logicalSize, logicalSize), glyph, cutout, slashed);
    return pixmap;
}

QIcon refreshIcon(const QColor& iconColor, int logicalSize) {
    constexpr qreal kDpr = 2.0;
    QPixmap pixmap(qRound(logicalSize * kDpr), qRound(logicalSize * kDpr));
    pixmap.setDevicePixelRatio(kDpr);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal s = static_cast<qreal>(logicalSize) / 18.0;
    painter.scale(s, s);

    const QPointF center(9.0, 9.0);
    const qreal radius = 6.1;
    const QRectF arcRect(center.x() - radius, center.y() - radius, radius * 2.0, radius * 2.0);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(iconColor, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    // Qt angles are counter-clockwise with 0 degrees at 3 o'clock.
    painter.drawArc(arcRect, 45 * 16, 270 * 16);

    // Arrowhead at the end of the arc (315 degrees).
    constexpr qreal kDegToRad = 3.14159265358979323846 / 180.0;
    const qreal angle = 315.0 * kDegToRad;
    const QPointF end(center.x() + radius * std::cos(angle), center.y() - radius * std::sin(angle));
    const QPointF direction(-std::sin(angle), -std::cos(angle));
    const QPointF perpendicular(-direction.y(), direction.x());

    const QPointF tip = end + direction * 3.4;
    const QPointF base = end - direction * 1.6;
    QPolygonF arrow;
    arrow << tip << (base + perpendicular * 2.9) << (base - perpendicular * 2.9);
    painter.setPen(Qt::NoPen);
    painter.setBrush(iconColor);
    painter.drawPolygon(arrow);

    return QIcon(pixmap);
}

}  // namespace jcam::theme
