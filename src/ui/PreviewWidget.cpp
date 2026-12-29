#include "ui/PreviewWidget.h"

#include "ui/Theme.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>

#include <algorithm>

namespace jcam {
namespace {

QFont pixelFont(const QWidget& widget, int pixelSize, QFont::Weight weight = QFont::Normal) {
    QFont f = widget.font();
    f.setPixelSize(pixelSize);
    f.setWeight(weight);
    return f;
}

qreal wrappedHeight(const QFont& font, const QString& text, qreal maxWidth, int flags = Qt::TextWordWrap) {
    const QFontMetricsF fm(font);
    const QRectF bounds = fm.boundingRect(QRectF(0.0, 0.0, maxWidth, 10000.0), flags, text);
    return bounds.height();
}

void drawWrappedText(QPainter& painter, const QRectF& rect, const QString& text, const QFont& font,
                     const QColor& color, int flags = Qt::AlignHCenter | Qt::TextWordWrap) {
    painter.setFont(font);
    painter.setPen(color);
    painter.drawText(rect, flags, text);
}

}  // namespace

PreviewWidget::PreviewWidget(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setFocusPolicy(Qt::NoFocus);

    idleTitle_ = tr("No camera selected");

    spinnerTimer_.setInterval(16);
    connect(&spinnerTimer_, &QTimer::timeout, this, [this]() {
        spinnerAngle_ = (spinnerAngle_ + 9) % 360;
        update();
    });
}

void PreviewWidget::setIdle(const QString& title) {
    idleTitle_ = title;
    state_ = State::Idle;
    frame_ = QImage();
    errorDetail_.clear();
    spinnerTimer_.stop();
    update();
}

void PreviewWidget::setConnecting() {
    state_ = State::Connecting;
    frame_ = QImage();
    errorDetail_.clear();
    spinnerAngle_ = 0;
    if (!spinnerTimer_.isActive()) spinnerTimer_.start();
    update();
}

void PreviewWidget::setLive() {
    if (state_ != State::Live) {
        state_ = State::Live;
        spinnerTimer_.stop();
        update();
    }
}

void PreviewWidget::setError(const QString& detail) {
    state_ = State::Error;
    frame_ = QImage();
    errorDetail_ = detail.trimmed().isEmpty() ? tr("The camera reported an unknown error.") : detail.trimmed();
    spinnerTimer_.stop();
    update();
}

void PreviewWidget::setFrame(const QImage& frame) {
    if (state_ != State::Live || frame.isNull()) return;
    frame_ = frame;
    update();
}

void PreviewWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);

    // No background panel and no keyline are painted here: the parent's plain
    // window background shows through around the idle text / camera image.
    const QRectF area = QRectF(rect());
    switch (state_) {
        case State::Idle:
            paintIdle(painter, area);
            break;
        case State::Connecting:
            paintConnecting(painter, area);
            break;
        case State::Error:
            paintError(painter, area);
            break;
        case State::Live:
            paintLive(painter, area);
            break;
    }
}

void PreviewWidget::paintIdle(QPainter& painter, const QRectF& inner) const {
    const QFont titleFont = pixelFont(*this, 16, QFont::DemiBold);
    const QFontMetricsF titleMetrics(titleFont);

    constexpr qreal kGlyph = 64.0;
    constexpr qreal kGap = 20.0;
    const qreal titleHeight = titleMetrics.height();
    const qreal totalHeight = kGlyph + kGap + titleHeight;

    qreal y = std::max(inner.top() + 24.0, inner.center().y() - totalHeight / 2.0);

    const QRectF glyphRect(inner.center().x() - kGlyph / 2.0, y, kGlyph, kGlyph);
    theme::drawCameraGlyph(painter, glyphRect, theme::color(theme::PreviewGlyph), theme::color(theme::Bg));
    y += kGlyph + kGap;

    const QRectF titleRect(inner.left() + 24.0, y, inner.width() - 48.0, titleHeight);
    painter.setFont(titleFont);
    painter.setPen(theme::color(0xFFDADADA));
    painter.drawText(titleRect, Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextSingleLine, idleTitle_);
}

void PreviewWidget::paintConnecting(QPainter& painter, const QRectF& inner) const {
    const QFont titleFont = pixelFont(*this, 16, QFont::DemiBold);
    const QFont bodyFont = pixelFont(*this, 13);
    const QFontMetricsF titleMetrics(titleFont);

    const QString title = tr("Starting camera…");
    const QString body = tr("Waiting for the first frame from the camera.");
    const qreal maxTextWidth = std::min<qreal>(440.0, std::max<qreal>(160.0, inner.width() - 64.0));
    const qreal titleHeight = titleMetrics.height();
    const qreal bodyHeight = wrappedHeight(bodyFont, body, maxTextWidth);

    constexpr qreal kSpinner = 34.0;
    constexpr qreal kGapSpinner = 20.0;
    constexpr qreal kGapText = 6.0;
    const qreal totalHeight = kSpinner + kGapSpinner + titleHeight + kGapText + bodyHeight;

    qreal y = std::max(inner.top() + 24.0, inner.center().y() - totalHeight / 2.0);

    const QRectF spinnerRect(inner.center().x() - kSpinner / 2.0, y, kSpinner, kSpinner);
    painter.setPen(QPen(theme::color(theme::Accent), 3.0, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawArc(spinnerRect, (90 - spinnerAngle_) * 16, 270 * 16);
    y += kSpinner + kGapSpinner;

    const QRectF titleRect(inner.left() + 24.0, y, inner.width() - 48.0, titleHeight);
    painter.setFont(titleFont);
    painter.setPen(theme::color(0xFFE4E4E4));
    painter.drawText(titleRect, Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextSingleLine, title);
    y += titleHeight + kGapText;

    const QRectF bodyRect(inner.center().x() - maxTextWidth / 2.0, y, maxTextWidth, bodyHeight + 2.0);
    drawWrappedText(painter, bodyRect, body, bodyFont, theme::color(theme::TextSecondary));
}

void PreviewWidget::paintError(QPainter& painter, const QRectF& inner) const {
    const QFont titleFont = pixelFont(*this, 16, QFont::DemiBold);
    const QFont detailFont = pixelFont(*this, 13);
    const QFont hintFont = pixelFont(*this, 12);
    const QFontMetricsF titleMetrics(titleFont);

    const QString title = tr("Couldn't start camera");
    const QString hint =
        tr("Make sure the camera is connected and not in use by another app, then click it again to retry.");

    const qreal detailMaxWidth = std::min<qreal>(540.0, std::max<qreal>(160.0, inner.width() - 72.0));
    const qreal hintMaxWidth = std::min<qreal>(500.0, std::max<qreal>(160.0, inner.width() - 72.0));
    const qreal titleHeight = titleMetrics.height();
    const qreal detailHeight = wrappedHeight(detailFont, errorDetail_, detailMaxWidth);
    const qreal hintHeight = wrappedHeight(hintFont, hint, hintMaxWidth);

    constexpr qreal kGlyph = 60.0;
    constexpr qreal kGapGlyph = 18.0;
    constexpr qreal kGapText = 6.0;
    constexpr qreal kGapHint = 12.0;
    const qreal totalHeight = kGlyph + kGapGlyph + titleHeight + kGapText + detailHeight + kGapHint + hintHeight;

    qreal y = std::max(inner.top() + 24.0, inner.center().y() - totalHeight / 2.0);

    const QRectF glyphRect(inner.center().x() - kGlyph / 2.0, y, kGlyph, kGlyph);
    theme::drawCameraGlyph(painter, glyphRect, theme::color(theme::PreviewErrorGlyph), theme::color(theme::Bg), true);
    y += kGlyph + kGapGlyph;

    const QRectF titleRect(inner.left() + 24.0, y, inner.width() - 48.0, titleHeight);
    painter.setFont(titleFont);
    painter.setPen(theme::color(0xFFE4E4E4));
    painter.drawText(titleRect, Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextSingleLine, title);
    y += titleHeight + kGapText;

    const QRectF detailRect(inner.center().x() - detailMaxWidth / 2.0, y, detailMaxWidth, detailHeight + 2.0);
    drawWrappedText(painter, detailRect, errorDetail_, detailFont, theme::color(theme::TextSecondary));
    y += detailHeight + kGapHint;

    const QRectF hintRect(inner.center().x() - hintMaxWidth / 2.0, y, hintMaxWidth, hintHeight + 2.0);
    drawWrappedText(painter, hintRect, hint, hintFont, theme::color(theme::TextMuted));
}

void PreviewWidget::paintLive(QPainter& painter, const QRectF& inner) const {
    if (frame_.isNull() || inner.width() <= 0.0 || inner.height() <= 0.0) return;

    // Fit the camera image to the largest size the area allows, without
    // cropping, and center it so any leftover space is balanced on all sides.
    const QSizeF frameSize(frame_.width(), frame_.height());
    const QSizeF scaled = frameSize.scaled(inner.size(), Qt::KeepAspectRatio);
    if (scaled.isEmpty()) return;

    const QRectF target(inner.left() + (inner.width() - scaled.width()) / 2.0,
                        inner.top() + (inner.height() - scaled.height()) / 2.0, scaled.width(), scaled.height());

    QPainterPath clip;
    clip.addRoundedRect(target, 10.0, 10.0);

    painter.save();
    painter.setClipPath(clip);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(target, frame_, QRectF(frame_.rect()));
    painter.restore();
}

}  // namespace jcam
