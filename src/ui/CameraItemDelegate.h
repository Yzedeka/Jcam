#pragma once

#include <QStyledItemDelegate>

namespace jcam {

// Custom roles used by the camera list items.
enum CameraRole {
    CameraIdRole = Qt::UserRole + 1,
    CameraStatusRole,
    CameraDefaultRole,
    CameraHoverRole,
};

enum class DeviceStatus {
    Available = 0,
    Connecting,
    Live,
    Error,
};

// Secondary text shown under a camera's name. The live state is intentionally
// text-free: the preview itself is the confirmation that the camera is live.
QString deviceStatusSubtitle(DeviceStatus status);

// Paints each camera as a flat, softly rounded row with an icon tile, name,
// and an optional plain-text subtitle. No outlines or indicator bars.
class CameraItemDelegate final : public QStyledItemDelegate {
    Q_OBJECT

public:
    explicit CameraItemDelegate(QObject* parent = nullptr);

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

}  // namespace jcam
