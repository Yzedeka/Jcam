#pragma once

#include <QImage>
#include <QList>
#include <QObject>
#include <QString>

namespace jcam {

struct CameraInfo {
    QString id;
    QString name;
    bool isDefault = false;
};

// Platform-independent seam between the UI and the camera implementation.
// The real backend uses Qt Multimedia; tests substitute a fake backend.
class CameraBackend : public QObject {
    Q_OBJECT

public:
    explicit CameraBackend(QObject* parent = nullptr) : QObject(parent) {}
    ~CameraBackend() override = default;

    virtual QList<CameraInfo> cameras() const = 0;
    virtual void startCamera(const QString& id) = 0;
    virtual void stopCamera() = 0;
    virtual bool isRunning() const = 0;
    virtual QString activeCameraId() const = 0;

Q_SIGNALS:
    void camerasChanged();
    void frameReady(const QImage& frame);
    void cameraError(const QString& message);
};

}  // namespace jcam
