#pragma once
#include <QPoint>
#include <QUrl>
#include <QWidget>

class CameraStream;

// One camera cell. Paints a ready-made tile-sized image (stretched to the
// 16:9 cell), supports drag & drop swapping and double-click enlarge.
// The "CAM nn" overlay is only drawn while the camera is NOT showing video.
class CameraTile : public QWidget
{
    Q_OBJECT
public:
    explicit CameraTile(int camNumber, QWidget *parent = nullptr);
    ~CameraTile() override;

    int camNumber() const { return cam_; }
    void start(const QUrl &url, const QString &qualityLabel);
    void stop();
    void setMaxFps(int fps);
    void setRefreshMinutes(int m);

signals:
    void swapRequested(int fromCam, int toCam);
    void doubleClicked(int cam);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragLeaveEvent(QDragLeaveEvent *) override;
    void dropEvent(QDropEvent *) override;

private:
    void updateTarget();

    int cam_;
    CameraStream *stream_;
    QString status_ = QStringLiteral("Idle");
    QString quality_;
    QPoint dragStart_;
    bool connected_ = false;
    bool dropHover_ = false;
};
