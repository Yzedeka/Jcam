#pragma once

#include "camera/CameraBackend.h"

#include <QMainWindow>

#include <memory>

class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QTimer;

namespace jcam {

class PreviewWidget;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    enum class ViewState {
        Idle,
        Connecting,
        Live,
        Error,
    };

    explicit MainWindow(std::unique_ptr<CameraBackend> backend, QWidget* parent = nullptr);
    ~MainWindow() override;

    CameraBackend* backend() const { return backend_.get(); }
    QListWidget* cameraList() const { return cameraList_; }
    PreviewWidget* preview() const { return preview_; }
    QPushButton* refreshButton() const { return refreshButton_; }
    QWidget* emptyPanel() const { return emptyPanel_; }

    ViewState viewState() const { return viewState_; }
    const QString& activeCameraId() const { return activeId_; }
    const QString& errorMessage() const { return errorMessage_; }
    int cameraCount() const { return cameras_.size(); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private Q_SLOTS:
    void reloadCameras();
    void onItemClicked(QListWidgetItem* item);
    void onItemActivated(QListWidgetItem* item);
    void onFrameReady(const QImage& frame);
    void onCameraError(const QString& message);
    void onStartTimeout();
    void activateCamera(const QString& id);

private:
    void buildUi();
    void applyStyleSheet();
    void showIdle();
    void updateListStatuses();
    void updateHoverRow(int row);
    int rowForCamera(const QString& id) const;
    const CameraInfo* cameraForId(const QString& id) const;

    std::unique_ptr<CameraBackend> backend_;

    QListWidget* cameraList_ = nullptr;
    QWidget* emptyPanel_ = nullptr;
    QPushButton* refreshButton_ = nullptr;
    PreviewWidget* preview_ = nullptr;
    QTimer* startTimeoutTimer_ = nullptr;

    QList<CameraInfo> cameras_;
    QString activeId_;
    ViewState viewState_ = ViewState::Idle;
    QString errorMessage_;
    int hoverRow_ = -1;
};

}  // namespace jcam
