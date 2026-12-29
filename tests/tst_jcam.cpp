#include "FakeCameraBackend.h"

#include "ui/CameraItemDelegate.h"
#include "ui/MainWindow.h"
#include "ui/PreviewWidget.h"

#include <QApplication>
#include <QCoreApplication>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTest>

#include <memory>
#include <utility>

using jcam::CameraIdRole;
using jcam::CameraInfo;
using jcam::CameraStatusRole;
using jcam::CameraDefaultRole;
using jcam::DeviceStatus;
using jcam::MainWindow;
using jcam::PreviewWidget;
using jcam::test::FakeCameraBackend;

namespace {

CameraInfo camera(const char* id, const char* name, bool isDefault = false) {
    return CameraInfo{QString::fromUtf8(id), QString::fromUtf8(name), isDefault};
}

QImage solidImage(int width, int height, const QColor& color) {
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(color);
    return image;
}

struct Harness {
    FakeCameraBackend* fake = nullptr;
    std::unique_ptr<MainWindow> window;
};

Harness makeWindow(const QList<CameraInfo>& cameras = {}) {
    auto backend = std::make_unique<FakeCameraBackend>();
    auto* fake = backend.get();
    fake->setCameraList(cameras);

    auto window = std::make_unique<MainWindow>(std::move(backend));
    window->resize(1180, 760);
    window->show();
    QTest::qWait(20);
    return Harness{fake, std::move(window)};
}

void clickItem(MainWindow& window, int row) {
    QListWidget* list = window.cameraList();
    QListWidgetItem* item = list->item(row);
    QVERIFY(item != nullptr);
    list->scrollToItem(item);
    QCoreApplication::processEvents();
    const QRect rect = list->visualItemRect(item);
    QVERIFY(rect.isValid());
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
    QCoreApplication::processEvents();
}

int deviceStatus(QListWidget* list, int row) {
    return list->item(row)->data(CameraStatusRole).toInt();
}

int viewState(const MainWindow& window) {
    return static_cast<int>(window.viewState());
}

int previewState(const MainWindow& window) {
    return static_cast<int>(window.preview()->state());
}

constexpr MainWindow::ViewState kIdle = MainWindow::ViewState::Idle;
constexpr MainWindow::ViewState kConnecting = MainWindow::ViewState::Connecting;
constexpr MainWindow::ViewState kLive = MainWindow::ViewState::Live;
constexpr MainWindow::ViewState kError = MainWindow::ViewState::Error;

constexpr PreviewWidget::State kPreviewIdle = PreviewWidget::State::Idle;
constexpr PreviewWidget::State kPreviewConnecting = PreviewWidget::State::Connecting;
constexpr PreviewWidget::State kPreviewLive = PreviewWidget::State::Live;
constexpr PreviewWidget::State kPreviewError = PreviewWidget::State::Error;

}  // namespace

class TestJCam : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void listsCamerasAndStartsIdle();
    void clickingCameraShowsLivePreview();
    void switchingCamerasStopsPreviousAndStartsNew();
    void cameraErrorShowsRetryState();
    void blankErrorMessageUsesFallback();
    void refreshKeepsLivePreviewAndTracksRenames();
    void removingActiveCameraResetsToIdle();
    void emptyStateTracksDeviceChanges();
    void keyboardSelectionAndActivation();
    void ignoresFramesWhileIdleAndIgnoresEmptyFrames();
};

void TestJCam::listsCamerasAndStartsIdle() {
    Harness h = makeWindow({camera("cam1", "Logi C270 HD WebCam", true), camera("cam2", "Integrated Camera")});
    MainWindow& w = *h.window;

    QCOMPARE(viewState(w), static_cast<int>(kIdle));
    QCOMPARE(w.cameraCount(), 2);
    QCOMPARE(w.cameraList()->count(), 2);
    QVERIFY(w.cameraList()->isVisible());
    QVERIFY(!w.emptyPanel()->isVisible());
    QCOMPARE(previewState(w), static_cast<int>(kPreviewIdle));
    QCOMPARE(w.preview()->idleTitle(), QStringLiteral("No camera selected"));
    QVERIFY(!w.preview()->hasFrame());
    QCOMPARE(h.fake->startCalls(), 0);
    QVERIFY(!h.fake->isRunning());

    // The refresh control is an icon-only button with an accessible name.
    QVERIFY(w.refreshButton()->text().isEmpty());
    QCOMPARE(w.refreshButton()->accessibleName(), QStringLiteral("Refresh cameras"));
    QVERIFY(w.refreshButton()->toolTip().contains(QStringLiteral("Refresh cameras")));

    // Live cards carry no "Live preview" subtitle; other states still explain themselves.
    QVERIFY(jcam::deviceStatusSubtitle(DeviceStatus::Live).isEmpty());
    QVERIFY(!jcam::deviceStatusSubtitle(DeviceStatus::Available).isEmpty());
    QVERIFY(!jcam::deviceStatusSubtitle(DeviceStatus::Connecting).isEmpty());
    QVERIFY(!jcam::deviceStatusSubtitle(DeviceStatus::Error).isEmpty());

    QListWidgetItem* first = w.cameraList()->item(0);
    QCOMPARE(first->text(), QStringLiteral("Logi C270 HD WebCam"));
    QCOMPARE(first->data(CameraIdRole).toString(), QStringLiteral("cam1"));
    QCOMPARE(first->data(CameraStatusRole).toInt(), static_cast<int>(DeviceStatus::Available));
    QVERIFY(first->data(CameraDefaultRole).toBool());
    QCOMPARE(w.cameraList()->item(1)->data(CameraIdRole).toString(), QStringLiteral("cam2"));
    QVERIFY(!w.cameraList()->item(1)->data(CameraDefaultRole).toBool());
}

void TestJCam::clickingCameraShowsLivePreview() {
    Harness h = makeWindow({camera("cam1", "Logi C270 HD WebCam", true), camera("cam2", "Integrated Camera")});
    MainWindow& w = *h.window;

    clickItem(w, 0);

    QCOMPARE(h.fake->startCalls(), 1);
    QCOMPARE(h.fake->requestedIds(), QStringList{QStringLiteral("cam1")});
    QCOMPARE(h.fake->activeCameraId(), QStringLiteral("cam1"));
    QCOMPARE(w.activeCameraId(), QStringLiteral("cam1"));
    QCOMPARE(w.cameraList()->currentRow(), 0);
    QCOMPARE(viewState(w), static_cast<int>(kConnecting));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewConnecting));
    QVERIFY(!w.preview()->hasFrame());
    QCOMPARE(deviceStatus(w.cameraList(), 0), static_cast<int>(DeviceStatus::Connecting));
    QCOMPARE(deviceStatus(w.cameraList(), 1), static_cast<int>(DeviceStatus::Available));

    h.fake->pushFrame(solidImage(640, 480, Qt::red));
    QCoreApplication::processEvents();

    QCOMPARE(viewState(w), static_cast<int>(kLive));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewLive));
    QVERIFY(w.preview()->hasFrame());
    QCOMPARE(w.preview()->frame().size(), QSize(640, 480));
    QCOMPARE(w.preview()->frame().pixelColor(20, 20), QColor(Qt::red));
    QCOMPARE(deviceStatus(w.cameraList(), 0), static_cast<int>(DeviceStatus::Live));

    // Clicking the camera that is already live must not restart it.
    clickItem(w, 0);
    QCOMPARE(h.fake->startCalls(), 1);
    QCOMPARE(viewState(w), static_cast<int>(kLive));
}

void TestJCam::switchingCamerasStopsPreviousAndStartsNew() {
    Harness h = makeWindow({camera("cam1", "First Camera"), camera("cam2", "Second Camera")});
    MainWindow& w = *h.window;

    clickItem(w, 0);
    h.fake->pushFrame(solidImage(320, 180, Qt::red));
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kLive));

    clickItem(w, 1);

    QCOMPARE(h.fake->stopCalls(), 1);
    QCOMPARE(h.fake->startCalls(), 2);
    QCOMPARE(h.fake->requestedIds(), (QStringList{QStringLiteral("cam1"), QStringLiteral("cam2")}));
    QCOMPARE(h.fake->activeCameraId(), QStringLiteral("cam2"));
    QCOMPARE(w.activeCameraId(), QStringLiteral("cam2"));
    QCOMPARE(w.cameraList()->currentRow(), 1);
    QCOMPARE(viewState(w), static_cast<int>(kConnecting));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewConnecting));
    QVERIFY(!w.preview()->hasFrame());
    QCOMPARE(deviceStatus(w.cameraList(), 0), static_cast<int>(DeviceStatus::Available));
    QCOMPARE(deviceStatus(w.cameraList(), 1), static_cast<int>(DeviceStatus::Connecting));

    h.fake->pushFrame(solidImage(800, 600, Qt::blue));
    QCoreApplication::processEvents();

    QCOMPARE(viewState(w), static_cast<int>(kLive));
    QCOMPARE(w.preview()->frame().size(), QSize(800, 600));
    QCOMPARE(w.preview()->frame().pixelColor(40, 40), QColor(Qt::blue));
    QCOMPARE(deviceStatus(w.cameraList(), 1), static_cast<int>(DeviceStatus::Live));
}

void TestJCam::cameraErrorShowsRetryState() {
    Harness h = makeWindow({camera("cam1", "Busy Camera")});
    MainWindow& w = *h.window;

    clickItem(w, 0);
    const QString message = QStringLiteral("Camera is in use by another application.");
    h.fake->pushError(message);
    QCoreApplication::processEvents();

    QCOMPARE(viewState(w), static_cast<int>(kError));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewError));
    QCOMPARE(w.preview()->errorDetail(), message);
    QCOMPARE(w.errorMessage(), message);
    QVERIFY(!w.preview()->hasFrame());
    QCOMPARE(w.cameraList()->currentRow(), 0);
    QCOMPARE(w.activeCameraId(), QStringLiteral("cam1"));
    QCOMPARE(deviceStatus(w.cameraList(), 0), static_cast<int>(DeviceStatus::Error));
    QCOMPARE(h.fake->startCalls(), 1);
    QCOMPARE(h.fake->stopCalls(), 1);
    QVERIFY(!h.fake->isRunning());

    // Clicking the failed camera again retries it.
    clickItem(w, 0);

    QCOMPARE(h.fake->startCalls(), 2);
    QCOMPARE(h.fake->activeCameraId(), QStringLiteral("cam1"));
    QCOMPARE(viewState(w), static_cast<int>(kConnecting));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewConnecting));
    QVERIFY(w.errorMessage().isEmpty());
    QCOMPARE(deviceStatus(w.cameraList(), 0), static_cast<int>(DeviceStatus::Connecting));

    h.fake->pushFrame(solidImage(64, 48, Qt::green));
    QCoreApplication::processEvents();

    QCOMPARE(viewState(w), static_cast<int>(kLive));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewLive));
    QCOMPARE(w.preview()->frame().pixelColor(5, 5), QColor(Qt::green));
}

void TestJCam::blankErrorMessageUsesFallback() {
    Harness h = makeWindow({camera("cam1", "Camera")});
    MainWindow& w = *h.window;

    clickItem(w, 0);
    h.fake->pushError(QStringLiteral("   "));
    QCoreApplication::processEvents();

    QCOMPARE(viewState(w), static_cast<int>(kError));
    QCOMPARE(w.errorMessage(), QStringLiteral("The camera reported an unknown error."));
    QCOMPARE(w.preview()->errorDetail(), w.errorMessage());
}

void TestJCam::refreshKeepsLivePreviewAndTracksRenames() {
    Harness h = makeWindow({camera("cam1", "First Camera"), camera("cam2", "Second Camera")});
    MainWindow& w = *h.window;

    clickItem(w, 0);
    h.fake->pushFrame(solidImage(100, 80, Qt::red));
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kLive));
    const int startsBeforeRefresh = h.fake->startCalls();

    // Reorder the list, add a camera, and rename the active one.
    h.fake->setCameraList({camera("cam3", "Third Camera"), camera("cam1", "Renamed Camera"),
                           camera("cam2", "Second Camera")});
    QCoreApplication::processEvents();

    QCOMPARE(w.cameraCount(), 3);
    QCOMPARE(w.cameraList()->count(), 3);
    QCOMPARE(w.cameraList()->currentRow(), 1);
    QCOMPARE(viewState(w), static_cast<int>(kLive));
    QCOMPARE(w.activeCameraId(), QStringLiteral("cam1"));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewLive));
    QVERIFY(w.preview()->hasFrame());
    QCOMPARE(w.cameraList()->item(1)->text(), QStringLiteral("Renamed Camera"));
    QCOMPARE(deviceStatus(w.cameraList(), 1), static_cast<int>(DeviceStatus::Live));
    QCOMPARE(h.fake->activeCameraId(), QStringLiteral("cam1"));
    QCOMPARE(h.fake->startCalls(), startsBeforeRefresh);
    QCOMPARE(h.fake->stopCalls(), 0);

    // The refresh button rescans without interrupting the live camera.
    QTest::mouseClick(w.refreshButton(), Qt::LeftButton);
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kLive));
    QCOMPARE(w.cameraList()->currentRow(), 1);
    QCOMPARE(h.fake->startCalls(), startsBeforeRefresh);
    QCOMPARE(h.fake->stopCalls(), 0);

    // Frames keep flowing after the rescan.
    h.fake->pushFrame(solidImage(200, 120, Qt::blue));
    QCoreApplication::processEvents();
    QCOMPARE(w.preview()->frame().size(), QSize(200, 120));
    QCOMPARE(w.preview()->frame().pixelColor(10, 10), QColor(Qt::blue));
}

void TestJCam::removingActiveCameraResetsToIdle() {
    Harness h = makeWindow({camera("cam1", "First Camera"), camera("cam2", "Second Camera")});
    MainWindow& w = *h.window;

    clickItem(w, 0);
    h.fake->pushFrame(solidImage(160, 90, Qt::red));
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kLive));

    // The active camera disappears (for example, it was unplugged).
    h.fake->setCameraList({camera("cam2", "Second Camera")});
    QCoreApplication::processEvents();

    QCOMPARE(viewState(w), static_cast<int>(kIdle));
    QVERIFY(w.activeCameraId().isEmpty());
    QCOMPARE(previewState(w), static_cast<int>(kPreviewIdle));
    QVERIFY(!w.preview()->hasFrame());
    QCOMPARE(w.preview()->idleTitle(), QStringLiteral("No camera selected"));
    QCOMPARE(w.cameraList()->count(), 1);
    QCOMPARE(w.cameraList()->currentRow(), -1);
    QCOMPARE(deviceStatus(w.cameraList(), 0), static_cast<int>(DeviceStatus::Available));
    QVERIFY(h.fake->activeCameraId().isEmpty());
    QVERIFY(h.fake->stopCalls() >= 1);
    QVERIFY(!h.fake->isRunning());

    // Removing the last camera switches to the empty-list panel.
    h.fake->setCameraList({});
    QCoreApplication::processEvents();

    QCOMPARE(w.cameraCount(), 0);
    QVERIFY(w.cameraList()->isHidden());
    QVERIFY(w.emptyPanel()->isVisible());
    QCOMPARE(viewState(w), static_cast<int>(kIdle));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewIdle));
    QCOMPARE(w.preview()->idleTitle(), QStringLiteral("No cameras detected"));
}

void TestJCam::emptyStateTracksDeviceChanges() {
    Harness h = makeWindow({});
    MainWindow& w = *h.window;

    QCOMPARE(w.cameraCount(), 0);
    QVERIFY(w.cameraList()->isHidden());
    QVERIFY(w.emptyPanel()->isVisible());
    auto* emptyTitle = w.emptyPanel()->findChild<QLabel*>(QStringLiteral("emptyTitle"));
    auto* emptyBody = w.emptyPanel()->findChild<QLabel*>(QStringLiteral("emptyBody"));
    QVERIFY(emptyTitle != nullptr);
    QVERIFY(emptyBody != nullptr);
    QCOMPARE(emptyTitle->text(), QStringLiteral("No cameras found"));
    QVERIFY(emptyBody->text().contains(QStringLiteral("Connect a webcam")));
    QCOMPARE(viewState(w), static_cast<int>(kIdle));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewIdle));
    QCOMPARE(w.preview()->idleTitle(), QStringLiteral("No cameras detected"));

    // A camera is plugged in: the list appears, nothing is auto-started.
    h.fake->setCameraList({camera("cam1", "New Camera", true)});
    QCoreApplication::processEvents();

    QCOMPARE(w.cameraCount(), 1);
    QCOMPARE(w.cameraList()->count(), 1);
    QVERIFY(w.cameraList()->isVisible());
    QVERIFY(w.emptyPanel()->isHidden());
    QCOMPARE(viewState(w), static_cast<int>(kIdle));
    QVERIFY(w.activeCameraId().isEmpty());
    QCOMPARE(w.preview()->idleTitle(), QStringLiteral("No camera selected"));
    QCOMPARE(deviceStatus(w.cameraList(), 0), static_cast<int>(DeviceStatus::Available));
    QCOMPARE(h.fake->startCalls(), 0);
}

void TestJCam::keyboardSelectionAndActivation() {
    Harness h = makeWindow({camera("cam1", "First Camera"), camera("cam2", "Second Camera")});
    MainWindow& w = *h.window;

    // Just showing the window must not open a camera.
    QCOMPARE(viewState(w), static_cast<int>(kIdle));
    QCOMPARE(h.fake->startCalls(), 0);

    // End jumps to the last camera and opens it immediately.
    w.cameraList()->setFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(w.cameraList(), Qt::Key_End);
    QCoreApplication::processEvents();

    QCOMPARE(w.activeCameraId(), QStringLiteral("cam2"));
    QCOMPARE(h.fake->startCalls(), 1);
    QCOMPARE(h.fake->activeCameraId(), QStringLiteral("cam2"));
    QCOMPARE(viewState(w), static_cast<int>(kConnecting));
    QCOMPARE(w.cameraList()->currentRow(), 1);

    // Activating while it is already connecting/live is a no-op.
    QTest::keyClick(w.cameraList(), Qt::Key_Return);
    QCoreApplication::processEvents();
    QCOMPARE(h.fake->startCalls(), 1);

    h.fake->pushFrame(solidImage(90, 60, Qt::yellow));
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kLive));
    QTest::keyClick(w.cameraList(), Qt::Key_Space);
    QCoreApplication::processEvents();
    QCOMPARE(h.fake->startCalls(), 1);
    QCOMPARE(viewState(w), static_cast<int>(kLive));

    // If the camera fails, activating the selected item retries it.
    h.fake->pushError(QStringLiteral("Temporary failure"));
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kError));

    QTest::keyClick(w.cameraList(), Qt::Key_Return);
    QCoreApplication::processEvents();
    QCOMPARE(h.fake->startCalls(), 2);
    QCOMPARE(viewState(w), static_cast<int>(kConnecting));
    QCOMPARE(w.cameraList()->currentRow(), 1);

    // Down is clamped at the end of the list; Up opens the previous camera.
    QTest::keyClick(w.cameraList(), Qt::Key_Down);
    QCoreApplication::processEvents();
    QCOMPARE(h.fake->startCalls(), 2);

    QTest::keyClick(w.cameraList(), Qt::Key_Up);
    QCoreApplication::processEvents();
    QCOMPARE(h.fake->startCalls(), 3);
    QCOMPARE(w.activeCameraId(), QStringLiteral("cam1"));
    QCOMPARE(h.fake->activeCameraId(), QStringLiteral("cam1"));
    QCOMPARE(w.cameraList()->currentRow(), 0);
    QCOMPARE(viewState(w), static_cast<int>(kConnecting));
}

void TestJCam::ignoresFramesWhileIdleAndIgnoresEmptyFrames() {
    Harness h = makeWindow({camera("cam1", "Camera")});
    MainWindow& w = *h.window;

    // A frame with no active camera must not change the idle view.
    h.fake->pushFrame(solidImage(10, 10, Qt::red));
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kIdle));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewIdle));
    QVERIFY(!w.preview()->hasFrame());

    clickItem(w, 0);

    // An empty/invalid frame does not end the connecting state.
    h.fake->pushFrame(QImage());
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kConnecting));
    QCOMPARE(previewState(w), static_cast<int>(kPreviewConnecting));
    QVERIFY(!w.preview()->hasFrame());

    h.fake->pushFrame(solidImage(30, 20, Qt::green));
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kLive));
    QVERIFY(w.preview()->hasFrame());
    QCOMPARE(w.preview()->frame().size(), QSize(30, 20));

    // Invalid frames while live are ignored and the last good frame stays.
    h.fake->pushFrame(QImage());
    QCoreApplication::processEvents();
    QCOMPARE(viewState(w), static_cast<int>(kLive));
    QVERIFY(w.preview()->hasFrame());
    QCOMPARE(w.preview()->frame().size(), QSize(30, 20));
    QCOMPARE(w.preview()->frame().pixelColor(5, 5), QColor(Qt::green));
}

QTEST_MAIN(TestJCam)
#include "tst_jcam.moc"
