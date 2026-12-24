#include "CameraTile.h"
#include "CameraStream.h"

#include <QApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>

static const char *kMime = "application/x-hikviewer-cam";

CameraTile::CameraTile(int camNumber, QWidget *parent)
    : QWidget(parent), cam_(camNumber)
{
    setAcceptDrops(true);
    setMinimumSize(80, 45);
    setCursor(Qt::OpenHandCursor);
    setToolTip(tr("CAM %1 – drag onto another tile to swap, double-click to enlarge")
               .arg(cam_, 2, 10, QChar('0')));

    stream_ = new CameraStream(this);
    stream_->setMaxFps(12);
    stream_->setLogName(QStringLiteral("CAM %1").arg(cam_, 2, 10, QChar('0')));

    connect(stream_, &CameraStream::frameReady, this, qOverload<>(&QWidget::update));
    connect(stream_, &CameraStream::statusChanged, this, [this](const QString &s) {
        status_ = s;
        if (!connected_) update();
    });
    connect(stream_, &CameraStream::connectedChanged, this, [this](bool c) {
        connected_ = c;
        update();
    });
}

CameraTile::~CameraTile() = default;

void CameraTile::start(const QUrl &url, const QString &qualityLabel)
{
    quality_ = qualityLabel;
    connected_ = false;
    status_ = tr("Connecting…");
    updateTarget();
    stream_->start(url);
    update();
}

void CameraTile::stop()
{
    stream_->stop();
    connected_ = false;
    status_ = tr("Idle");
    update();
}

void CameraTile::setMaxFps(int fps) { stream_->setMaxFps(fps); }
void CameraTile::setRefreshMinutes(int m) { stream_->setRefreshMinutes(m); }

void CameraTile::updateTarget()
{
    stream_->setTargetSize(size() * devicePixelRatioF());
}

void CameraTile::resizeEvent(QResizeEvent *) { updateTarget(); }

void CameraTile::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::black);

    const QImage img = stream_->image();
    const QString label = QStringLiteral("CAM %1").arg(cam_, 2, 10, QChar('0'))
                          + (quality_.isEmpty() ? QString() : QStringLiteral("  ·  ") + quality_);
    auto drawLabel = [&](const QString &text) {
        QFont f = font();
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        const QRect tr(6, 6, fm.horizontalAdvance(text) + 14, fm.height() + 6);
        p.fillRect(tr, QColor(40, 40, 40));
        p.setPen(Qt::white);
        p.drawText(tr, Qt::AlignCenter, text);
    };

    if (!img.isNull()) {
        // Last picture stays visible; it is simply dimmed while reconnecting.
        p.drawImage(rect(), img);
        if (!connected_)
            p.fillRect(rect(), QColor(0, 0, 0, 150));
    } else {
        // Never connected / disconnected: camera number + status
        p.setPen(QColor(150, 150, 150));
        p.drawText(rect(), Qt::AlignCenter, status_);
        drawLabel(label);
    }

    if (dropHover_) {
        p.setPen(QPen(QColor(0, 160, 255), 4));
        p.drawRect(rect().adjusted(2, 2, -2, -2));
    } else {
        p.setPen(QPen(QColor(60, 60, 60), 1));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
    }
}

void CameraTile::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton)
        dragStart_ = e->pos();
}

void CameraTile::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton)) return;
    if ((e->pos() - dragStart_).manhattanLength() < QApplication::startDragDistance()) return;

    auto *drag = new QDrag(this);
    auto *mime = new QMimeData;
    mime->setData(kMime, QByteArray::number(cam_));
    drag->setMimeData(mime);
    drag->setPixmap(grab().scaled(220, 124, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    drag->setHotSpot(QPoint(110, 62));
    drag->exec(Qt::MoveAction);
}

void CameraTile::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton)
        emit doubleClicked(cam_);
}

void CameraTile::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasFormat(kMime)) {
        e->acceptProposedAction();
        dropHover_ = true;
        update();
    }
}

void CameraTile::dragLeaveEvent(QDragLeaveEvent *)
{
    dropHover_ = false;
    update();
}

void CameraTile::dropEvent(QDropEvent *e)
{
    dropHover_ = false;
    update();
    if (!e->mimeData()->hasFormat(kMime)) return;
    const int from = e->mimeData()->data(kMime).toInt();
    e->acceptProposedAction();
    if (from != cam_)
        emit swapRequested(from, cam_);
}
