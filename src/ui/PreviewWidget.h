#pragma once

#include <QImage>
#include <QString>
#include <QTimer>
#include <QWidget>

class QPainter;

namespace jcam {

// Renders the preview area: plain centered idle/connecting/error states and
// the live camera image, centered at the largest aspect-correct size that fits.
// No panel background or outline is painted behind the video; only the image
// itself gets softly rounded corners.
class PreviewWidget final : public QWidget {
    Q_OBJECT

public:
    enum class State {
        Idle,
        Connecting,
        Live,
        Error,
    };

    explicit PreviewWidget(QWidget* parent = nullptr);

    State state() const { return state_; }
    const QImage& frame() const { return frame_; }
    bool hasFrame() const { return !frame_.isNull(); }
    const QString& errorDetail() const { return errorDetail_; }
    const QString& idleTitle() const { return idleTitle_; }

    void setIdle(const QString& title);
    void setConnecting();
    void setLive();
    void setError(const QString& detail);
    void setFrame(const QImage& frame);

    QSize sizeHint() const override { return QSize(760, 560); }
    QSize minimumSizeHint() const override { return QSize(360, 260); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void paintIdle(QPainter& painter, const QRectF& inner) const;
    void paintConnecting(QPainter& painter, const QRectF& inner) const;
    void paintError(QPainter& painter, const QRectF& inner) const;
    void paintLive(QPainter& painter, const QRectF& inner) const;

    State state_ = State::Idle;
    QImage frame_;
    QString errorDetail_;
    QString idleTitle_;
    QTimer spinnerTimer_;
    int spinnerAngle_ = 0;
};

}  // namespace jcam
