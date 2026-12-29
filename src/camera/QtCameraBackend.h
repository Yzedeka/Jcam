#pragma once

#include "camera/CameraBackend.h"

#include <QCamera>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QVideoSink>

#include <memory>

namespace jcam {

// Cross-platform camera backend built on Qt Multimedia (Media Foundation on
// Windows, AVFoundation on macOS, V4L2/FFmpeg or GStreamer on Linux).
class QtCameraBackend final : public CameraBackend {
    Q_OBJECT

public:
    explicit QtCameraBackend(QObject* parent = nullptr);
    ~QtCameraBackend() override;

    QList<CameraInfo> cameras() const override;
    void startCamera(const QString& id) override;
    void stopCamera() override;
    bool isRunning() const override;
    QString activeCameraId() const override;

private:
    void teardown();

    QMediaDevices* mediaDevices_ = nullptr;
    std::unique_ptr<QVideoSink> sink_;
    std::unique_ptr<QMediaCaptureSession> session_;
    std::unique_ptr<QCamera> camera_;
    QString activeId_;
};

}  // namespace jcam
