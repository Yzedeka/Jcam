#include "ui/MainWindow.h"

#include "ui/CameraItemDelegate.h"
#include "ui/PreviewWidget.h"
#include "ui/Theme.h"

#include <QCursor>
#include <QEnterEvent>
#include <QEvent>
#include <QFocusEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QHoverEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace jcam {
namespace {

// Icon-only refresh button pinned to the bottom center of the sidebar. It is
// still a QPushButton, so clicks, keyboard activation and the F5 shortcut work
// as usual; its accessible name and tooltip explain the icon.
class RefreshButton final : public QPushButton {
public:
    explicit RefreshButton(QWidget* parent = nullptr) : QPushButton(parent) {
        setObjectName(QStringLiteral("refreshButton"));
        setIcon(theme::refreshIcon(theme::color(0xFFD0D0D0), 20));
        setIconSize(QSize(20, 20));
        setFixedSize(40, 40);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover, true);
    }

    QSize sizeHint() const override { return QSize(40, 40); }
    QSize minimumSizeHint() const override { return QSize(40, 40); }

protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool hovered = underMouse();
        const bool down = isDown();

        if (hovered || down || keyboardFocus_) {
            // Softly rounded hover/pressed fill with no outline, including
            // when the button has keyboard focus.
            QColor fill(0x1E, 0x1E, 0x1E);
            if (down) {
                fill = QColor(0x2A, 0x2A, 0x2A);
            } else if (hovered) {
                fill = QColor(0x232323);
            }
            painter.setPen(Qt::NoPen);
            painter.setBrush(fill);
            painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);
        }

        constexpr int kIconSize = 20;
        const QRect iconRect((width() - kIconSize) / 2, (height() - kIconSize) / 2, kIconSize, kIconSize);
        icon().paint(&painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::Off);
    }

    void enterEvent(QEnterEvent* event) override {
        QPushButton::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent* event) override {
        QPushButton::leaveEvent(event);
        update();
    }

    void focusInEvent(QFocusEvent* event) override {
        keyboardFocus_ = event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason;
        QPushButton::focusInEvent(event);
        update();
    }

    void focusOutEvent(QFocusEvent* event) override {
        keyboardFocus_ = false;
        QPushButton::focusOutEvent(event);
        update();
    }

    void mousePressEvent(QMouseEvent* event) override {
        keyboardFocus_ = false;
        QPushButton::mousePressEvent(event);
        update();
    }

private:
    bool keyboardFocus_ = false;
};

}  // namespace

MainWindow::MainWindow(std::unique_ptr<CameraBackend> backend, QWidget* parent)
    : QMainWindow(parent), backend_(std::move(backend)) {
    Q_ASSERT(backend_ != nullptr);

    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(tr("JCam"));
    setMinimumSize(880, 560);
    resize(1180, 600);

    buildUi();
    applyStyleSheet();

    connect(backend_.get(), &CameraBackend::camerasChanged, this, &MainWindow::reloadCameras);
    connect(backend_.get(), &CameraBackend::frameReady, this, &MainWindow::onFrameReady);
    connect(backend_.get(), &CameraBackend::cameraError, this, &MainWindow::onCameraError);

    reloadCameras();
}

MainWindow::~MainWindow() {
    if (backend_) backend_->stopCamera();
}

void MainWindow::buildUi() {
    auto* root = new QWidget(this);
    root->setObjectName(QStringLiteral("root"));

    auto* rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ---------------------------------------------------------------- sidebar
    auto* sidebar = new QFrame(root);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(300);

    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(20, 18, 20, 20);
    sideLayout->setSpacing(0);

    // No logo or camera count here: just a small section label, with the
    // camera list moved up right beneath it.
    auto* sectionLabel = new QLabel(tr("CAMERAS"), sidebar);
    sectionLabel->setObjectName(QStringLiteral("sectionLabel"));
    sideLayout->addWidget(sectionLabel);

    sideLayout->addSpacing(10);

    // Camera list / empty state.
    auto* listArea = new QWidget(sidebar);
    listArea->setObjectName(QStringLiteral("listArea"));
    listArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* listLayout = new QVBoxLayout(listArea);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(0);

    cameraList_ = new QListWidget(listArea);
    cameraList_->setObjectName(QStringLiteral("cameraList"));
    cameraList_->setFrameShape(QFrame::NoFrame);
    cameraList_->setSelectionMode(QAbstractItemView::SingleSelection);
    cameraList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    cameraList_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    cameraList_->setUniformItemSizes(true);
    cameraList_->setMouseTracking(true);
    cameraList_->viewport()->setMouseTracking(true);
    cameraList_->setFocusPolicy(Qt::StrongFocus);
    cameraList_->setItemDelegate(new CameraItemDelegate(cameraList_));
    cameraList_->setCursor(Qt::PointingHandCursor);
    cameraList_->viewport()->setCursor(Qt::PointingHandCursor);
    cameraList_->viewport()->installEventFilter(this);
    listLayout->addWidget(cameraList_);

    emptyPanel_ = new QWidget(listArea);
    emptyPanel_->setObjectName(QStringLiteral("emptyPanel"));
    auto* emptyLayout = new QVBoxLayout(emptyPanel_);
    emptyLayout->setContentsMargins(6, 8, 6, 8);
    emptyLayout->setSpacing(0);

    auto* emptyIcon = new QLabel(emptyPanel_);
    emptyIcon->setObjectName(QStringLiteral("emptyIcon"));
    emptyIcon->setAlignment(Qt::AlignCenter);
    emptyIcon->setPixmap(theme::cameraGlyphPixmap(48, theme::color(theme::PreviewGlyph), theme::color(theme::Sidebar)));
    auto* emptyTitle = new QLabel(tr("No cameras found"), emptyPanel_);
    emptyTitle->setObjectName(QStringLiteral("emptyTitle"));
    emptyTitle->setAlignment(Qt::AlignHCenter);
    auto* emptyBody = new QLabel(tr("Connect a webcam and it will show up here automatically."), emptyPanel_);
    emptyBody->setObjectName(QStringLiteral("emptyBody"));
    emptyBody->setAlignment(Qt::AlignHCenter);
    emptyBody->setWordWrap(true);

    emptyLayout->addStretch(3);
    emptyLayout->addWidget(emptyIcon, 0, Qt::AlignHCenter);
    emptyLayout->addSpacing(10);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addSpacing(4);
    emptyLayout->addWidget(emptyBody);
    emptyLayout->addStretch(4);

    emptyPanel_->hide();
    listLayout->addWidget(emptyPanel_);
    sideLayout->addWidget(listArea, 1);

    sideLayout->addSpacing(12);

    // Icon-only refresh control, centered at the bottom of the sidebar.
    auto* refresh = new RefreshButton(sidebar);
    refresh->setAccessibleName(tr("Refresh cameras"));
    refresh->setToolTip(tr("Refresh cameras (F5)"));
    refresh->setShortcut(QKeySequence::Refresh);
    refreshButton_ = refresh;
    sideLayout->addWidget(refreshButton_, 0, Qt::AlignHCenter);

    // ---------------------------------------------------------------- content
    // The preview occupies the main area with a small, even margin; the live
    // camera image is centered and as large as the available area allows.
    auto* content = new QWidget(root);
    content->setObjectName(QStringLiteral("content"));
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(8, 8, 8, 8);
    contentLayout->setSpacing(0);

    preview_ = new PreviewWidget(content);
    preview_->setObjectName(QStringLiteral("preview"));
    contentLayout->addWidget(preview_, 1);

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(content, 1);
    setCentralWidget(root);

    cameraList_->installEventFilter(this);
    connect(cameraList_, &QListWidget::itemClicked, this, &MainWindow::onItemClicked);
    connect(cameraList_, &QListWidget::itemActivated, this, &MainWindow::onItemActivated);
    connect(refreshButton_, &QPushButton::clicked, this, &MainWindow::reloadCameras);

    // Some camera backends (notably Media Foundation on Windows) can sit in a
    // starting state without emitting an error when a camera is already in use.
    // Treat a missing first frame as a failed start so the UI never spins forever.
    startTimeoutTimer_ = new QTimer(this);
    startTimeoutTimer_->setSingleShot(true);
    startTimeoutTimer_->setInterval(5000);
    connect(startTimeoutTimer_, &QTimer::timeout, this, &MainWindow::onStartTimeout);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    // Hover is tracked explicitly through an item role so the highlight does
    // not depend on style-specific hover flags.
    if (watched == cameraList_->viewport()) {
        if (event->type() == QEvent::MouseMove) {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            updateHoverRow(cameraList_->indexAt(mouseEvent->position().toPoint()).row());
        } else if (event->type() == QEvent::HoverMove) {
            auto* hoverEvent = static_cast<QHoverEvent*>(event);
            updateHoverRow(cameraList_->indexAt(hoverEvent->position().toPoint()).row());
        } else if (event->type() == QEvent::Leave) {
            updateHoverRow(-1);
        } else if (event->type() == QEvent::Wheel) {
            QTimer::singleShot(0, this, [this]() {
                if (!cameraList_ || !cameraList_->viewport()) return;
                const QPoint pos = cameraList_->viewport()->mapFromGlobal(QCursor::pos());
                const bool inside = cameraList_->viewport()->rect().contains(pos);
                updateHoverRow(inside ? cameraList_->indexAt(pos).row() : -1);
            });
        }
        return QMainWindow::eventFilter(watched, event);
    }

    if (watched == cameraList_ && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        const int key = keyEvent->key();
        const bool navigation = key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Home ||
                                key == Qt::Key_End || key == Qt::Key_Return || key == Qt::Key_Enter ||
                                key == Qt::Key_Space;
        if (navigation) {
            if (cameras_.isEmpty()) return true;

            const int count = cameras_.size();
            const int activeRow = rowForCamera(activeId_);
            if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) {
                if (activeRow >= 0) {
                    activateCamera(activeId_);  // Retries after an error; otherwise a no-op.
                } else {
                    int row = cameraList_->currentRow();
                    if (row < 0 || row >= count) row = 0;
                    activateCamera(cameras_.at(row).id);
                }
                return true;
            }

            int target = -1;
            if (key == Qt::Key_Home) {
                target = 0;
            } else if (key == Qt::Key_End) {
                target = count - 1;
            } else if (key == Qt::Key_Up) {
                target = activeRow < 0 ? count - 1 : std::max(0, activeRow - 1);
            } else if (key == Qt::Key_Down) {
                target = activeRow < 0 ? 0 : std::min(count - 1, activeRow + 1);
            }
            if (target >= 0) activateCamera(cameras_.at(target).id);
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::applyStyleSheet() {
    setStyleSheet(QStringLiteral(R"(
        QWidget#root {
            background-color: #0F0F0F;
        }
        QFrame#sidebar {
            background-color: #161616;
            border: none;
            border-right: 1px solid #262626;
        }
        QLabel#sectionLabel {
            color: #8F8F8F;
            font-size: 11px;
            font-weight: 600;
        }
        QListWidget#cameraList {
            background: transparent;
            border: none;
            outline: 0;
            padding: 0;
        }
        QListWidget#cameraList::item {
            background: transparent;
            border: none;
            padding: 0;
        }
        QListWidget#cameraList::item:selected,
        QListWidget#cameraList::item:hover {
            background: transparent;
        }
        QListWidget#cameraList QScrollBar:vertical {
            background: transparent;
            width: 8px;
            margin: 4px 0 4px 2px;
        }
        QListWidget#cameraList QScrollBar::handle:vertical {
            background: #3A3A3A;
            border-radius: 0px;
            min-height: 28px;
        }
        QListWidget#cameraList QScrollBar::handle:vertical:hover {
            background: #4D4D4D;
        }
        QListWidget#cameraList QScrollBar::add-line:vertical,
        QListWidget#cameraList QScrollBar::sub-line:vertical {
            height: 0;
        }
        QListWidget#cameraList QScrollBar::add-page:vertical,
        QListWidget#cameraList QScrollBar::sub-page:vertical {
            background: transparent;
        }
        QLabel#emptyTitle {
            color: #D8D8D8;
            font-size: 13px;
            font-weight: 600;
        }
        QLabel#emptyBody {
            color: #7C7C7C;
            font-size: 12px;
            font-weight: 400;
        }
        QWidget#content {
            background-color: #0F0F0F;
        }
    )"));
}

int MainWindow::rowForCamera(const QString& id) const {
    if (id.isEmpty()) return -1;
    for (int i = 0; i < cameras_.size(); ++i) {
        if (cameras_.at(i).id == id) return i;
    }
    return -1;
}

const CameraInfo* MainWindow::cameraForId(const QString& id) const {
    const int row = rowForCamera(id);
    return row >= 0 ? &cameras_.at(row) : nullptr;
}

void MainWindow::showIdle() {
    if (startTimeoutTimer_) startTimeoutTimer_->stop();
    preview_->setIdle(cameras_.isEmpty() ? tr("No cameras detected") : tr("No camera selected"));
}

void MainWindow::updateListStatuses() {
    if (!cameraList_) return;
    for (int i = 0; i < cameraList_->count(); ++i) {
        QListWidgetItem* item = cameraList_->item(i);
        DeviceStatus status = DeviceStatus::Available;
        if (!activeId_.isEmpty() && item->data(CameraIdRole).toString() == activeId_) {
            switch (viewState_) {
                case ViewState::Connecting:
                    status = DeviceStatus::Connecting;
                    break;
                case ViewState::Live:
                    status = DeviceStatus::Live;
                    break;
                case ViewState::Error:
                    status = DeviceStatus::Error;
                    break;
                case ViewState::Idle:
                default:
                    status = DeviceStatus::Available;
                    break;
            }
        }
        item->setData(CameraStatusRole, static_cast<int>(status));
    }
    cameraList_->viewport()->update();
}

void MainWindow::updateHoverRow(int row) {
    if (row < 0 || row >= cameraList_->count()) row = -1;
    if (row == hoverRow_) return;

    if (hoverRow_ >= 0 && hoverRow_ < cameraList_->count()) {
        if (QListWidgetItem* oldItem = cameraList_->item(hoverRow_)) {
            oldItem->setData(CameraHoverRole, false);
        }
    }
    hoverRow_ = row;
    if (hoverRow_ >= 0) {
        if (QListWidgetItem* newItem = cameraList_->item(hoverRow_)) {
            newItem->setData(CameraHoverRole, true);
        }
    }
    cameraList_->viewport()->update();
}

void MainWindow::reloadCameras() {
    const QString keepId = activeId_;
    cameras_ = backend_->cameras();
    hoverRow_ = -1;

    int keepRow = rowForCamera(keepId);
    const bool lostActive = !keepId.isEmpty() && keepRow < 0;
    if (lostActive) {
        backend_->stopCamera();
        activeId_.clear();
        errorMessage_.clear();
        viewState_ = ViewState::Idle;
    }

    {
        const QSignalBlocker blocker(cameraList_);
        cameraList_->clear();
        for (const CameraInfo& info : cameras_) {
            auto* item = new QListWidgetItem(info.name);
            item->setData(CameraIdRole, info.id);
            item->setData(CameraStatusRole, static_cast<int>(DeviceStatus::Available));
            item->setData(CameraDefaultRole, info.isDefault);
            item->setToolTip(info.isDefault ? tr("%1 (default camera)").arg(info.name) : info.name);
            cameraList_->addItem(item);
        }
        if (keepRow >= 0) {
            cameraList_->setCurrentRow(keepRow);
        } else {
            cameraList_->setCurrentRow(-1);
        }
    }

    const bool empty = cameras_.isEmpty();
    cameraList_->setVisible(!empty);
    emptyPanel_->setVisible(empty);

    if (activeId_.isEmpty()) {
        viewState_ = ViewState::Idle;
        errorMessage_.clear();
        showIdle();
    }
    updateListStatuses();
}

void MainWindow::onItemClicked(QListWidgetItem* item) {
    if (!item) return;
    activateCamera(item->data(CameraIdRole).toString());
}

void MainWindow::onItemActivated(QListWidgetItem* item) {
    if (!item) return;
    activateCamera(item->data(CameraIdRole).toString());
}

void MainWindow::activateCamera(const QString& id) {
    const CameraInfo* info = cameraForId(id);
    if (!info) return;

    const int row = rowForCamera(id);
    if (id == activeId_ && (viewState_ == ViewState::Connecting || viewState_ == ViewState::Live)) {
        if (row >= 0 && cameraList_->currentRow() != row) {
            const QSignalBlocker blocker(cameraList_);
            cameraList_->setCurrentRow(row);
        }
        return;
    }

    // Keep Qt's current row on the camera that is being opened so keyboard
    // focus and scrolling follow the active preview.
    if (row >= 0) {
        const QSignalBlocker blocker(cameraList_);
        cameraList_->setCurrentRow(row);
        if (QListWidgetItem* item = cameraList_->item(row)) {
            cameraList_->scrollToItem(item, QAbstractItemView::EnsureVisible);
        }
    }

    backend_->stopCamera();

    activeId_ = id;
    errorMessage_.clear();
    viewState_ = ViewState::Connecting;
    preview_->setConnecting();
    updateListStatuses();

    startTimeoutTimer_->start();
    backend_->startCamera(id);
}

void MainWindow::onFrameReady(const QImage& frame) {
    if (activeId_.isEmpty() || frame.isNull()) return;
    if (viewState_ != ViewState::Connecting && viewState_ != ViewState::Live) return;

    if (viewState_ == ViewState::Connecting) {
        viewState_ = ViewState::Live;
        startTimeoutTimer_->stop();
        preview_->setLive();
        updateListStatuses();
    }
    preview_->setFrame(frame);
}

void MainWindow::onCameraError(const QString& message) {
    if (activeId_.isEmpty() || viewState_ == ViewState::Idle) return;

    startTimeoutTimer_->stop();
    backend_->stopCamera();

    errorMessage_ = message.trimmed().isEmpty() ? tr("The camera reported an unknown error.") : message.trimmed();
    viewState_ = ViewState::Error;
    preview_->setError(errorMessage_);
    updateListStatuses();
}

void MainWindow::onStartTimeout() {
    if (activeId_.isEmpty() || viewState_ != ViewState::Connecting) return;

    backend_->stopCamera();

    errorMessage_ = tr("The camera did not start in time. It may already be in use by another application.");
    viewState_ = ViewState::Error;
    preview_->setError(errorMessage_);
    updateListStatuses();
}

}  // namespace jcam
