#pragma once

#include "camera/CameraBackend.h"

#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>

namespace jcam::test {

// In-memory CameraBackend used by the UI tests. Frames and errors are pushed
// explicitly so tests stay deterministic and never touch real hardware.
class FakeCameraBackend final : public CameraBackend {
    Q_OBJECT

public:
    explicit FakeCameraBackend(QObject* parent = nullptr) : CameraBackend(parent) {}

    QList<CameraInfo> cameras() const override { return cameraList_; }

    void startCamera(const QString& id) override {
        ++startCalls_;
        requestedIds_.append(id);
        for (const CameraInfo& info : cameraList_) {
            if (info.id == id) {
                activeId_ = id;
                return;
            }
        }
        activeId_.clear();
        emit cameraError(QStringLiteral("This camera is no longer available."));
    }

    void stopCamera() override {
        if (!activeId_.isEmpty()) ++stopCalls_;
        activeId_.clear();
    }

    bool isRunning() const override { return !activeId_.isEmpty(); }
    QString activeCameraId() const override { return activeId_; }

    // ---- Test helpers -----------------------------------------------------
    void setCameraList(const QList<CameraInfo>& cameras) {
        cameraList_ = cameras;
        emit camerasChanged();
    }

    void pushFrame(const QImage& frame) { emit frameReady(frame); }
    void pushError(const QString& message) { emit cameraError(message); }

    int startCalls() const { return startCalls_; }
    int stopCalls() const { return stopCalls_; }
    QStringList requestedIds() const { return requestedIds_; }

private:
    QList<CameraInfo> cameraList_;
    QString activeId_;
    int startCalls_ = 0;
    int stopCalls_ = 0;
    QStringList requestedIds_;
};

}  // namespace jcam::test
