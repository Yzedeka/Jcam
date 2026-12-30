#include "camera/QtCameraBackend.h"

#include <QCameraDevice>
#include <QCameraFormat>
#include <QCoreApplication>
#include <QMetaObject>
#include <QSize>
#include <QStringList>
#include <QVideoFrame>

#include <algorithm>
#include <cmath>
#include <utility>

namespace jcam {
namespace {

// Camera modes are ranked for a memory-friendly desktop preview rather than
// for recording: 960x540 first, then 640x480 (raw, no JPEG decode buffers), and
// only then 720p/1080p. 960x540 is still sharp at the default preview width.
double resolutionRank(const QSize& size) {
    if (size == QSize(960, 540)) return 0.0;
    if (size == QSize(640, 480)) return 1.0;
    if (size == QSize(1280, 720)) return 2.0;
    if (size == QSize(1920, 1080)) return 3.0;
    if (size.width() <= 0 || size.height() <= 0) return 1000.0;

    const double area = static_cast<double>(size.width()) * static_cast<double>(size.height());
    const double targetArea = 960.0 * 540.0;
    double rank = 10.0 + std::fabs(std::log(area / targetArea));
    if (size.width() > 1920 || size.height() > 1080) rank += 10.0;

    const double aspect = static_cast<double>(size.width()) / static_cast<double>(size.height());
    rank += std::fabs(aspect - (16.0 / 9.0)) * 0.25;
    return rank;
}

double frameRateRank(const QCameraFormat& format) {
    double low = format.minFrameRate();
    double high = format.maxFrameRate();
    if (high < low) std::swap(low, high);
    if (low <= 30.0 && 30.0 <= high) return 0.0;
    return std::min(std::fabs(low - 30.0), std::fabs(high - 30.0)) + 0.5;
}

QCameraFormat chooseFormat(const QCameraDevice& device) {
    QCameraFormat best;
    double bestScore = 1e9;
    const QList<QCameraFormat> formats = device.videoFormats();
    for (const QCameraFormat& format : formats) {
        if (format.isNull()) continue;
        const double score = resolutionRank(format.resolution()) * 10.0 + frameRateRank(format);
        if (score < bestScore) {
            bestScore = score;
            best = format;
        }
    }
    return best;
}

QString deviceKey(const QCameraDevice& device) {
    return QString::fromUtf8(device.id());
}

// Qt Multimedia reports backend-specific wording for common camera failures.
// Turn the recognizable ones into short, actionable messages and pass any
// other error through unchanged.
QString friendlyError(const QString& raw) {
    const QString trimmed = raw.trimmed();
    const QString lower = trimmed.toLower();

    if (lower.contains(QStringLiteral("failed to start streaming")) || lower.contains(QStringLiteral("in use")) ||
        lower.contains(QStringLiteral("busy")) || lower.contains(QStringLiteral("locked"))) {
        return QCoreApplication::translate("QtCameraBackend",
                                           "The camera is already in use by another application.");
    }
    if (lower.contains(QStringLiteral("access denied")) || lower.contains(QStringLiteral("permission")) ||
        lower.contains(QStringLiteral("not authorized")) || lower.contains(QStringLiteral("privacy"))) {
        return QCoreApplication::translate(
            "QtCameraBackend", "Camera access was denied. Check your system's camera privacy settings.");
    }
    if (lower.contains(QStringLiteral("no longer available")) || lower.contains(QStringLiteral("not found")) ||
        lower.contains(QStringLiteral("disconnected")) || lower.contains(QStringLiteral("removed"))) {
        return QCoreApplication::translate(
            "QtCameraBackend", "The camera is no longer available. Reconnect it or refresh the camera list.");
    }
    if (trimmed.isEmpty()) {
        return QCoreApplication::translate("QtCameraBackend", "The camera reported an error.");
    }
    return trimmed;
}

}  // namespace

QtCameraBackend::QtCameraBackend(QObject* parent) : CameraBackend(parent) {
    mediaDevices_ = new QMediaDevices(this);
    connect(mediaDevices_, &QMediaDevices::videoInputsChanged, this, &CameraBackend::camerasChanged);
}

QtCameraBackend::~QtCameraBackend() {
    teardown();
}

QList<CameraInfo> QtCameraBackend::cameras() const {
    QList<CameraInfo> result;
    const QList<QCameraDevice> inputs = QMediaDevices::videoInputs();
    result.reserve(inputs.size());

    for (const QCameraDevice& device : inputs) {
        CameraInfo info;
        info.id = deviceKey(device);
        info.name = device.description().trimmed();
        if (info.name.isEmpty()) {
            info.name = tr("Camera %1").arg(result.size() + 1);
        }
        info.isDefault = device.isDefault();
        result.append(std::move(info));
    }
    return result;
}

void QtCameraBackend::startCamera(const QString& id) {
    teardown();

    QCameraDevice device;
    const QList<QCameraDevice> inputs = QMediaDevices::videoInputs();
    for (const QCameraDevice& candidate : inputs) {
        if (deviceKey(candidate) == id) {
            device = candidate;
            break;
        }
    }
    if (device.isNull()) {
        emit cameraError(tr("The camera is no longer available. Reconnect it or refresh the camera list."));
        return;
    }

    activeId_ = id;

    sink_ = std::make_unique<QVideoSink>();
    QVideoSink* sink = sink_.get();
    connect(sink, &QVideoSink::videoFrameChanged, this, [this, sink](const QVideoFrame& frame) {
        if (sink != sink_.get() || !frame.isValid()) return;
        QImage image = frame.toImage();
        if (image.isNull()) return;
        emit frameReady(image);
    });

    session_ = std::make_unique<QMediaCaptureSession>();
    camera_ = std::make_unique<QCamera>(device);

    const QCameraFormat format = chooseFormat(device);
    if (!format.isNull()) camera_->setCameraFormat(format);

    session_->setCamera(camera_.get());
    session_->setVideoSink(sink);

    QCamera* camera = camera_.get();
    connect(camera, &QCamera::errorOccurred, this, [this, camera](QCamera::Error error, const QString& errorString) {
        if (error == QCamera::NoError || camera != camera_.get()) return;

        const QString message = friendlyError(errorString);

        // Defer teardown so we never destroy the QCamera from inside its own
        // signal emission (some backends report errors synchronously).
        QMetaObject::invokeMethod(
            this,
            [this, camera, message]() {
                if (camera != camera_.get()) return;
                teardown();
                emit cameraError(message);
            },
            Qt::QueuedConnection);
    });

    camera_->start();
}

void QtCameraBackend::stopCamera() {
    teardown();
}

bool QtCameraBackend::isRunning() const {
    return camera_ != nullptr;
}

QString QtCameraBackend::activeCameraId() const {
    return activeId_;
}

void QtCameraBackend::teardown() {
    if (camera_) {
        QObject::disconnect(camera_.get(), nullptr, this, nullptr);
        camera_->stop();
    }
    session_.reset();
    camera_.reset();
    sink_.reset();
    activeId_.clear();
}

}  // namespace jcam
