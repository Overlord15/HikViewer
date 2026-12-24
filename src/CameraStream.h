#pragma once
#include <QImage>
#include <QObject>
#include <QSize>
#include <QTimer>
#include <QUrl>

class QThread;
class StreamWorker;

// One RTSP stream. All blocking work (opening the connection, stopping,
// decoding hand-off, YUV->RGB conversion, scaling) happens OFF the GUI thread:
//   * each stream owns a worker thread that controls its QMediaPlayer
//   * frame conversion + scaling runs in a shared thread pool, newest frame wins
// The GUI thread only receives a ready-to-blit, tile-sized QImage.
class CameraStream : public QObject
{
    Q_OBJECT
public:
    explicit CameraStream(QObject *parent = nullptr);
    ~CameraStream() override;

    void start(const QUrl &url);
    void stop();

    void setTargetSize(const QSize &pixels);   // size the image is scaled to
    void setMaxFps(int fps);                   // 0 = don't process frames (hidden)
    void setRefreshMinutes(int m);             // proactive background reconnect, 0 = off
    void setLogName(const QString &n) { name_ = n; }

    QImage image() const;
    bool isConnected() const { return connected_; }

signals:
    void frameReady();
    void statusChanged(const QString &text);
    void connectedChanged(bool connected);

private:
    // Connection gate: at most a few streams may be *opening* at once, so a
    // mass drop never turns into a reconnect storm that the DVR rejects.
    void queueOpen();
    void doOpen();
    void releaseSlot();
    static void pumpGate();
    void onWatchdog();
    void queueRefresh();            // gradual reconnect, picture stays live until its turn
    void triggerGlobalRefresh();    // one stream was lost -> refresh all the others
    void onFailed(const QString &msg);
    void onFirstFrame();

    QThread *thread_;
    StreamWorker *worker_;
    QTimer retry_;
    QTimer watchdog_;
    QUrl url_;
    bool active_ = false;
    bool connected_ = false;
    int attempt_ = 0;
    bool waiting_ = false;      // queued for a connection slot
    bool holdsSlot_ = false;    // currently counted as 'opening'
    bool refreshQueued_ = false;  // queued for a planned reconnect (still showing video)
    qint64 openedAt_ = 0;
    qint64 connectedAt_ = 0;
    qint64 refreshJitter_ = 0;
    int refreshMin_ = 0;
    QString name_;
};
