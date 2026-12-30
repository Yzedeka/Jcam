#include "camera/QtCameraBackend.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QColor>
#include <QIcon>
#include <QPalette>
#include <QStyleFactory>
#include <QStyleHints>

#include <memory>

#ifndef JCAM_VERSION
#define JCAM_VERSION "1.0.1"
#endif

namespace {

QPalette makeDarkPalette() {
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(0x0F, 0x0F, 0x0F));
    palette.setColor(QPalette::WindowText, QColor(0xF2, 0xF2, 0xF2));
    palette.setColor(QPalette::Base, QColor(0x16, 0x16, 0x16));
    palette.setColor(QPalette::AlternateBase, QColor(0x1D, 0x1D, 0x1D));
    palette.setColor(QPalette::Text, QColor(0xF2, 0xF2, 0xF2));
    palette.setColor(QPalette::Button, QColor(0x1F, 0x1F, 0x1F));
    palette.setColor(QPalette::ButtonText, QColor(0xE5, 0xE5, 0xE5));
    palette.setColor(QPalette::BrightText, QColor(0xFF, 0xFF, 0xFF));
    palette.setColor(QPalette::Highlight, QColor(0x4A, 0x4A, 0x4A));
    palette.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
    palette.setColor(QPalette::ToolTipBase, QColor(0x22, 0x22, 0x22));
    palette.setColor(QPalette::ToolTipText, QColor(0xF2, 0xF2, 0xF2));
    palette.setColor(QPalette::PlaceholderText, QColor(0x7C, 0x7C, 0x7C));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(0x7C, 0x7C, 0x7C));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x7C, 0x7C, 0x7C));
    palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x7C, 0x7C, 0x7C));
    return palette;
}

}  // namespace

int main(int argc, char* argv[]) {
#ifdef Q_OS_WIN
    // Use Qt's native Windows Media Foundation backend by default. Compared
    // with Qt's FFmpeg backend it avoids loading the FFmpeg libraries and keeps
    // the live-preview memory footprint noticeably lower. Users can still
    // override this by setting QT_MEDIA_BACKEND before launching JCam.
    if (!qEnvironmentVariableIsSet("QT_MEDIA_BACKEND")) {
        qputenv("QT_MEDIA_BACKEND", "windows");
    }
#endif

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("JCam"));
    QApplication::setOrganizationName(QStringLiteral("JCam"));
    QApplication::setApplicationVersion(QStringLiteral(JCAM_VERSION));

    // Fusion keeps widgets and style sheets consistent on every platform.
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
#endif
    QApplication::setPalette(makeDarkPalette());
    app.setStyleSheet(QStringLiteral(
        "QToolTip { background-color: #222222; color: #F2F2F2; border: 1px solid #3A3A3A; padding: 5px 8px; }"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/jcam.png")));

    jcam::MainWindow window(std::make_unique<jcam::QtCameraBackend>());
    window.show();
    return QApplication::exec();
}
