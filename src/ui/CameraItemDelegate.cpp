#include "ui/CameraItemDelegate.h"

#include "ui/Theme.h"

#include <QCoreApplication>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace jcam {

QString deviceStatusSubtitle(DeviceStatus status) {
    switch (status) {
        case DeviceStatus::Connecting:
            return QCoreApplication::translate("CameraItemDelegate", "Starting…");
        case DeviceStatus::Live:
            return QString();  // No "Live preview" caption; the live card shows only the name.
        case DeviceStatus::Error:
            return QCoreApplication::translate("CameraItemDelegate", "Unavailable - click to retry");
        case DeviceStatus::Available:
        default:
            return QCoreApplication::translate("CameraItemDelegate", "Click to preview");
    }
}

CameraItemDelegate::CameraItemDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

QSize CameraItemDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const {
    Q_UNUSED(option)
    Q_UNUSED(index)
    return QSize(210, 72);
}

void CameraItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                               const QModelIndex& index) const {
    painter->save();
    painter->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);

    // The active camera is the only item with a non-Available status. Using
    // that as the selection flag keeps the painted row in sync with the
    // preview, independent of Qt's internal focus/current-index bookkeeping.
    const DeviceStatus status = static_cast<DeviceStatus>(index.data(CameraStatusRole).toInt());
    const bool selected = status != DeviceStatus::Available;
    const bool hovered = index.data(CameraHoverRole).toBool();

    // Slightly rounded 64 px row. Selection and hover are shown by the fill
    // colour alone: no outline, no left indicator bar.
    const QRectF card = QRectF(option.rect).adjusted(0.0, 4.0, 0.0, -4.0);
    QColor background = theme::color(theme::ListCard);
    if (selected) {
        background = theme::color(theme::ListCardSelected);
    } else if (hovered) {
        background = theme::color(theme::ListCardHover);
    }
    QPainterPath cardPath;
    cardPath.addRoundedRect(card, 8.0, 8.0);
    painter->fillPath(cardPath, background);

    // Flat icon tile with a small corner radius.
    constexpr qreal kTile = 40.0;
    const QRectF tile(card.left() + 13.0, card.center().y() - kTile / 2.0, kTile, kTile);
    QPainterPath tilePath;
    tilePath.addRoundedRect(tile, 6.0, 6.0);

    QColor glyph;
    QColor cutout;
    if (selected && status == DeviceStatus::Error) {
        painter->fillPath(tilePath, theme::color(theme::TileErrorBg));
        glyph = theme::color(theme::TileErrorGlyph);
        cutout = theme::color(theme::TileErrorBg);
    } else if (selected) {
        painter->fillPath(tilePath, theme::color(theme::TileSelectedBg));
        glyph = QColor(Qt::white);
        cutout = theme::color(theme::TileSelectedBg);
    } else {
        painter->fillPath(tilePath, theme::color(theme::TileNormalBg));
        glyph = theme::color(theme::TileNormalGlyph);
        cutout = theme::color(theme::TileNormalBg);
    }
    theme::drawCameraGlyph(*painter, tile.adjusted(9.5, 9.5, -9.5, -9.5), glyph, cutout,
                           selected && status == DeviceStatus::Error);

    // Text block.
    const qreal textLeft = tile.right() + 13.0;
    const qreal textRight = card.right() - 12.0;
    const qreal textWidth = std::max<qreal>(0.0, textRight - textLeft);

    const QString subtitle = deviceStatusSubtitle(status);
    const bool hasSubtitle = !subtitle.isEmpty();

    QFont nameFont = option.font;
    nameFont.setPixelSize(14);
    nameFont.setWeight(QFont::Medium);

    QFont subtitleFont = option.font;
    subtitleFont.setPixelSize(12);
    subtitleFont.setWeight(QFont::Normal);

    // Live cards have no subtitle, so the camera name is vertically centered.
    const QRectF nameRect = hasSubtitle ? QRectF(textLeft, card.top() + 11.0, textWidth, 21.0)
                                        : QRectF(textLeft, card.top(), textWidth, card.height());
    painter->setFont(nameFont);
    painter->setPen(selected ? theme::color(theme::TextPrimary) : theme::color(0xFFDEDEDE));
    const QString name = QFontMetricsF(nameFont).elidedText(index.data(Qt::DisplayRole).toString(),
                                                           Qt::ElideRight, textWidth);
    painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, name);

    if (hasSubtitle) {
        QColor subtitleColor = theme::color(theme::TextMuted);
        if (status == DeviceStatus::Connecting) {
            subtitleColor = theme::color(theme::SubtitleStarting);
        } else if (status == DeviceStatus::Error) {
            subtitleColor = theme::color(theme::SubtitleError);
        }

        const QRectF subtitleRect(textLeft, card.top() + 33.0, textWidth, 18.0);
        painter->setFont(subtitleFont);
        painter->setPen(subtitleColor);
        const QString elided = QFontMetricsF(subtitleFont).elidedText(subtitle, Qt::ElideRight, textWidth);
        painter->drawText(subtitleRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, elided);
    }

    painter->restore();
}

}  // namespace jcam
