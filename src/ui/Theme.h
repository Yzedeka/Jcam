#pragma once

#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRgb>

namespace jcam::theme {

// Restrained neutral dark-grey palette. QRgb values include full alpha.
inline constexpr QRgb Bg = 0xFF0F0F0F;
inline constexpr QRgb Sidebar = 0xFF161616;
inline constexpr QRgb SidebarBorder = 0xFF262626;
inline constexpr QRgb TextPrimary = 0xFFF2F2F2;
inline constexpr QRgb TextSecondary = 0xFFA8A8A8;
inline constexpr QRgb TextMuted = 0xFF7C7C7C;

inline constexpr QRgb ListCard = 0xFF1C1C1C;
inline constexpr QRgb ListCardHover = 0xFF242424;
inline constexpr QRgb ListCardSelected = 0xFF2E2E2E;

inline constexpr QRgb TileNormalBg = 0xFF2C2C2C;
inline constexpr QRgb TileNormalGlyph = 0xFFC9C9C9;
inline constexpr QRgb TileSelectedBg = 0xFF484848;
inline constexpr QRgb TileErrorBg = 0xFF382828;
inline constexpr QRgb TileErrorGlyph = 0xFFEFA0A0;

inline constexpr QRgb SubtitleStarting = 0xFFCDB98A;
inline constexpr QRgb SubtitleError = 0xFFDE9E9E;
inline constexpr QRgb Accent = 0xFFDADADA;  // Neutral spinner accent.

inline constexpr QRgb PreviewGlyph = 0xFF8A8A8A;
inline constexpr QRgb PreviewErrorGlyph = 0xFFE39A9A;

inline QColor color(QRgb rgba) {
    return QColor::fromRgba(rgba);
}

// Draws a filled camera glyph. `cutout` is used for the lens and the small
// indicator, so it should match the surface behind the glyph.
void drawCameraGlyph(QPainter& painter, const QRectF& box, const QColor& glyph, const QColor& cutout,
                     bool slashed = false);

// Renders a plain camera glyph on a transparent background.
QPixmap cameraGlyphPixmap(int logicalSize, const QColor& glyph, const QColor& cutout, bool slashed = false);

QIcon refreshIcon(const QColor& color, int logicalSize = 20);

}  // namespace jcam::theme
