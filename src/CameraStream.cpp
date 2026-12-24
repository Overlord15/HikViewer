#include "CameraStream.h"

#include <QDateTime>
#include <QMediaPlayer>
#include <QMutex>
#include <QRandomGenerator>
#include <QRunnable>
#include <QThread>
#include <QThreadPool>
#include <QVideoFrame>
#include <QVideoSink>
#include <atomic>

namespace {
// Shared pool for frame conversion/scaling.
QThreadPool *convPool()
{
    static QThreadPool *p = [] {
        auto *t = new QThreadPool;
        t->setMaxThreadCount(qBound(2, QThread::idealThreadCount() / 2, 6));
        return t;
    }();
    return p;
}
} // namespace

// Lives in its own thread. Owns the QMediaPlayer.
class StreamWorker : public QObject
{
    Q_OBJECT
public:
    ~StreamWorker() override
    {
        active_ = false;
        while (busy_.load())            // let an in-flight conversion finish
            QThread::msleep(1);
    }

    // thread-safe (atomics)
    void deactivate() { active_ = false; }
    void setTarget(const QSize &s) { tw_ = s.width(); th_ = s.height(); }
    void setMaxFps(int fps) { minMs_ = fps <= 0 ? -1 : 1000 / fps; }

    QImage image() const { QMutexLocker l(&m_); return image_; }
    qint64 lastRx() const { return lastRxMs_.load(); }   // last frame received from the DVR

public slots:
    void open(const QUrl &u)
    {
        ensure();
        player_->stop();
        clearPending();                 // keep the last picture on screen
        gotFrame_ = false;
        lastRxMs_ = QDateTime::currentMSecsSinceEpoch();
        active_ = true;
        player_->setSource(u);
        player_->play();
    }

    void close(bool clearPicture)
    {
        active_ = false;
        if (player_) {
            player_->stop();
            player_->setSource(QUrl());
        }
        if (clearPicture) clearImage();
        else clearPending();
    }

signals:
    void failed(const QString &msg);
    void connecting();
    void firstFrame();
    void frameReady();

private:
    void clearPending()
    {
        QMutexLocker l(&m_);
        pending_ = QVideoFrame();
    }

    void clearImage()
    {
        QMutexLocker l(&m_);
        image_ = QImage();
        pending_ = QVideoFrame();
    }

    void ensure()
    {
        if (player_) return;
        player_ = new QMediaPlayer(this);
        sink_ = new QVideoSink(this);
        player_->setVideoSink(sink_);

        // Direct: runs in the decoder's thread; it only stores the newest frame.
        connect(sink_, &QVideoSink::videoFrameChanged, this,
                [this](const QVideoFrame &f) { onFrame(f); }, Qt::DirectConnection);

        connect(player_, &QMediaPlayer::errorOccurred, this,
                [this](QMediaPlayer::Error, const QString &m) {
            if (active_) emit failed(m.isEmpty() ? tr("Connection error") : m);
        });
        connect(player_, &QMediaPlayer::mediaStatusChanged, this,
                [this](QMediaPlayer::MediaStatus s) {
            if (!active_) return;
            if (s == QMediaPlayer::LoadingMedia || s == QMediaPlayer::StalledMedia)
                emit connecting();
            else if (s == QMediaPlayer::EndOfMedia || s == QMediaPlayer::InvalidMedia)
                emit failed(tr("Stream lost"));
        });
    }

    void onFrame(const QVideoFrame &f)
    {
        if (!active_.load() || !f.isValid()) return;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        lastRxMs_ = now;                                         // watchdog heartbeat
        const int minMs = minMs_.load();
        if (minMs < 0) return;                                   // hidden tile
        if (gotFrame_.load() && now - lastMs_.load() < minMs) return;   // rate limit
        if (busy_.exchange(true)) return;                        // still converting
        {
            QMutexLocker l(&m_);
            pending_ = f;
        }
        convPool()->start(QRunnable::create([this] { process(); }));
    }

    void process()
    {
        QVideoFrame f;
        {
            QMutexLocker l(&m_);
            f = pending_;
            pending_ = QVideoFrame();
        }
        QImage img = f.isValid() ? f.toImage() : QImage();
        if (!img.isNull() && active_.load()) {
            const QSize t(tw_.load(), th_.load());
            if (t.width() > 0 && t.height() > 0 && img.size() != t)
                img = img.scaled(t, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            {
                QMutexLocker l(&m_);
                image_ = img;
            }
            lastMs_ = QDateTime::currentMSecsSinceEpoch();
            if (!gotFrame_.exchange(true)) emit firstFrame();
            emit frameReady();
        }
        busy_ = false;      // must stay the last statement
    }

    QMediaPlayer *player_ = nullptr;
    QVideoSink *sink_ = nullptr;
    mutable QMutex m_;
    QImage image_;
    QVideoFrame pending_;
    std::atomic<bool> active_{false};
    std::atomic<bool> busy_{false};
    std::atomic<bool> gotFrame_{false};
    std::atomic<qint64> lastMs_{0};
    std::atomic<qint64> lastRxMs_{0};
    std::atomic<int> minMs_{80};
    std::atomic<int> tw_{0}, th_{0};
};

// ---------------------------------------------------------------------------

namespace {
constexpr int kMaxOpening = 2;          // streams allowed to be "connecting" at once
constexpr qint64 kOpenTimeoutMs = 20000;  // no first frame after this -> retry
constexpr qint64 kStallTimeoutMs = 5000;  // connected but silent for this long -> lost
constexpr qint64 kGlobalCooldownMs = 60000; // min gap between 'refresh everything' runs
int g_inFlight = 0;
QList<CameraStream *> g_waiting;
QList<CameraStream *> g_all;
qint64 g_lastGlobalRefresh = 0;
}

CameraStream::CameraStream(QObject *parent) : QObject(parent)
{
    thread_ = new QThread;               // no parent: cleaned up on finished()
    worker_ = new StreamWorker;
    worker_->moveToThread(thread_);
    connect(thread_, &QThread::finished, worker_, &QObject::deleteLater);
    connect(thread_, &QThread::finished, thread_, &QObject::deleteLater);

    connect(worker_, &StreamWorker::failed, this, &CameraStream::onFailed);
    connect(worker_, &StreamWorker::firstFrame, this, &CameraStream::onFirstFrame);
    connect(worker_, &StreamWorker::frameReady, this, &CameraStream::frameReady);
    connect(worker_, &StreamWorker::connecting, this, [this] {
        if (active_ && !connected_ && !waiting_) emit statusChanged(tr("Connecting…"));
    });

    retry_.setSingleShot(true);
    connect(&retry_, &QTimer::timeout, this, &CameraStream::queueOpen);

    watchdog_.setInterval(1000);
    connect(&watchdog_, &QTimer::timeout, this, &CameraStream::onWatchdog);
    watchdog_.start();

    g_all.append(this);
    thread_->start();
}

CameraStream::~CameraStream()
{
    g_all.removeAll(this);
    active_ = false;
    retry_.stop();
    watchdog_.stop();
    g_waiting.removeAll(this);
    releaseSlot();
    worker_->deactivate();
    // Never block the GUI: the worker thread closes the player and ends itself.
    QMetaObject::invokeMethod(worker_, [w = worker_] {
        w->close(true);
        QThread::currentThread()->quit();
    }, Qt::QueuedConnection);
}

void CameraStream::start(const QUrl &url)
{
    url_ = url;
    active_ = true;
    attempt_ = 0;
    connected_ = false;
    retry_.stop();
    g_waiting.removeAll(this);
    waiting_ = false;
    refreshQueued_ = false;
    releaseSlot();
    queueOpen();
}

void CameraStream::queueOpen()
{
    if (!active_) return;
    waiting_ = true;
    emit statusChanged(tr("Waiting…"));
    g_waiting.append(this);
    pumpGate();
}

void CameraStream::pumpGate()
{
    while (g_inFlight < kMaxOpening && !g_waiting.isEmpty()) {
        CameraStream *s = g_waiting.takeFirst();
        s->waiting_ = false;
        if (!s->active_) continue;
        if (s->refreshQueued_) {            // its turn: now the picture freezes/dims
            s->refreshQueued_ = false;
            if (s->connected_) {
                s->connected_ = false;
                emit s->connectedChanged(false);
            }
        }
        ++g_inFlight;
        s->holdsSlot_ = true;
        s->doOpen();
    }
}

void CameraStream::releaseSlot()
{
    if (!holdsSlot_) return;
    holdsSlot_ = false;
    --g_inFlight;
    QTimer::singleShot(150, [] { CameraStream::pumpGate(); });   // small spacing
}

void CameraStream::doOpen()
{
    openedAt_ = QDateTime::currentMSecsSinceEpoch();
    emit statusChanged(tr("Connecting…"));
    QMetaObject::invokeMethod(worker_, [w = worker_, u = url_] { w->open(u); },
                              Qt::QueuedConnection);
}

void CameraStream::stop()
{
    active_ = false;
    retry_.stop();
    g_waiting.removeAll(this);
    waiting_ = false;
    refreshQueued_ = false;
    releaseSlot();
    worker_->deactivate();
    if (connected_) {
        connected_ = false;
        emit connectedChanged(false);
    }
    QMetaObject::invokeMethod(worker_, [w = worker_] { w->close(true); }, Qt::QueuedConnection);
    emit statusChanged(tr("Idle"));
}

void CameraStream::onWatchdog()
{
    if (!active_ || waiting_ || retry_.isActive()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!connected_) {
        if (holdsSlot_ && now - openedAt_ > kOpenTimeoutMs)
            onFailed(tr("Connection timed out"));
    } else if (now - worker_->lastRx() > kStallTimeoutMs) {
        onFailed(tr("No data from DVR"));
    } else if (refreshMin_ > 0 && now - connectedAt_ >= refreshMin_ * 60000LL + refreshJitter_) {
        // Only refresh when the connection queue is quiet: nobody waiting and a
        // free slot. Otherwise try again on the next tick (1 s).
        if (g_waiting.isEmpty() && g_inFlight < kMaxOpening)
            queueRefresh();
    }
}

// Planned reconnect: join the connection queue while still showing live video.
// The old session is replaced only when this stream's turn comes up.
void CameraStream::queueRefresh()
{
    if (!active_ || !connected_ || waiting_) return;
    attempt_ = 0;
    refreshQueued_ = true;
    waiting_ = true;
    g_waiting.append(this);
    pumpGate();
}

// A stream died mid-playback (blocked / no data). The DVR is probably cutting
// sessions, so refresh every other camera now, one after another, instead of
// waiting for each of them to fail separately.
void CameraStream::triggerGlobalRefresh()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - g_lastGlobalRefresh < kGlobalCooldownMs) return;
    g_lastGlobalRefresh = now;
    qInfo("%s: stream lost - refreshing all other streams one by one", qPrintable(name_));
    for (CameraStream *s : std::as_const(g_all))
        if (s != this)
            s->queueRefresh();
}

void CameraStream::onFailed(const QString &msg)
{
    if (!active_ || retry_.isActive() || waiting_) return;
    releaseSlot();
    const bool wasConnected = connected_;
    if (connected_) {
        qInfo("%s: dropped by DVR/network after %lld s (%s)", qPrintable(name_),
              (QDateTime::currentMSecsSinceEpoch() - connectedAt_) / 1000, qPrintable(msg));
        connected_ = false;
        emit connectedChanged(false);
    }
    // Tear the session down so the DVR frees it before we try again.
    worker_->deactivate();
    QMetaObject::invokeMethod(worker_, [w = worker_] { w->close(false); }, Qt::QueuedConnection);

    // First retry is quick (the usual case is a DVR-side timeout); later ones back off.
    static const int steps[] = {1000, 3000, 6000, 10000, 15000};
    const int delay = steps[qMin(attempt_, 4)] + int(QRandomGenerator::global()->bounded(1500));
    ++attempt_;
    emit statusChanged(tr("%1\nRetrying in %2 s").arg(msg).arg((delay + 500) / 1000));
    retry_.start(delay);

    if (wasConnected)
        triggerGlobalRefresh();
}

void CameraStream::onFirstFrame()
{
    if (!active_) return;
    releaseSlot();
    attempt_ = 0;
    connected_ = true;
    connectedAt_ = QDateTime::currentMSecsSinceEpoch();
    // Spread refreshes out so 16 cameras don't all reconnect in the same second.
    const qint64 maxJ = qMin<qint64>(60000, refreshMin_ * 12000LL);
    refreshJitter_ = maxJ > 0 ? qint64(QRandomGenerator::global()->bounded(quint32(maxJ))) : 0;
    emit statusChanged(QString());
    emit connectedChanged(true);
}

void CameraStream::setRefreshMinutes(int m) { refreshMin_ = qMax(0, m); }

void CameraStream::setTargetSize(const QSize &pixels) { worker_->setTarget(pixels); }
void CameraStream::setMaxFps(int fps) { worker_->setMaxFps(fps); }
QImage CameraStream::image() const { return worker_->image(); }

#include "CameraStream.moc"
