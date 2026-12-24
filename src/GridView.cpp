#include "GridView.h"
#include "CameraTile.h"
#include "HikvisionUrl.h"

#include <QSet>
#include <algorithm>
#include <cmath>

GridView::GridView(QWidget *parent) : QWidget(parent)
{
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(18, 18, 18));
    setPalette(pal);
    connect(&stagger_, &QTimer::timeout, this, &GridView::onStagger);
}

void GridView::setCameraCount(int n, const QList<int> &savedOrder)
{
    stagger_.stop();
    queue_.clear();
    qDeleteAll(tiles_);
    tiles_.clear();
    focus_ = 0;

    QList<int> ord;
    QSet<int> seen;
    bool ok = savedOrder.size() == n;
    for (int c : savedOrder) {
        if (c < 1 || c > n || seen.contains(c)) { ok = false; break; }
        seen.insert(c);
    }
    if (ok) ord = savedOrder;
    else for (int i = 1; i <= n; ++i) ord << i;

    for (int cam : ord) {
        auto *t = new CameraTile(cam, this);
        connect(t, &CameraTile::swapRequested, this, &GridView::onSwap);
        connect(t, &CameraTile::doubleClicked, this, &GridView::toggleFocus);
        t->show();
        tiles_ << t;
    }
    relayout();
}

void GridView::connectAll(const QString &host, int port, const QString &user,
                          const QString &pass, bool mainStream)
{
    stagger_.stop();
    queue_.clear();
    for (auto *t : tiles_) t->stop();          // release old DVR sessions first

    const QString label = mainStream ? tr("MAIN HD") : tr("SUB");
    for (auto *t : tiles_)
        queue_.append({t, Hik::rtspUrl(host, port, user, pass, t->camNumber(), mainStream), label});

    staggerMs_ = mainStream ? 300 : 150;
    stagger_.start(500);                       // short pause so the DVR frees sessions
}

void GridView::onStagger()
{
    if (queue_.isEmpty()) { stagger_.stop(); return; }
    const Job j = queue_.takeFirst();
    j.tile->start(j.url, j.label);
    if (queue_.isEmpty()) stagger_.stop();
    else stagger_.setInterval(staggerMs_);
}

void GridView::disconnectAll()
{
    stagger_.stop();
    queue_.clear();
    for (auto *t : tiles_) t->stop();
}

QList<int> GridView::order() const
{
    QList<int> o;
    for (auto *t : tiles_) o << t->camNumber();
    return o;
}

void GridView::onSwap(int a, int b)
{
    int i = -1, j = -1;
    for (int k = 0; k < tiles_.size(); ++k) {
        if (tiles_[k]->camNumber() == a) i = k;
        if (tiles_[k]->camNumber() == b) j = k;
    }
    if (i < 0 || j < 0) return;
    std::swap(tiles_[i], tiles_[j]);
    relayout();
    emit orderChanged();
}

void GridView::toggleFocus(int cam)
{
    focus_ = (focus_ == cam) ? 0 : cam;
    relayout();
}

void GridView::setDvrLayout(bool on)
{
    dvr_ = on;
    relayout();
}

void GridView::setFillMode(bool fill)
{
    fill_ = fill;
    relayout();
}

void GridView::resizeEvent(QResizeEvent *) { relayout(); }

void GridView::relayout()
{
    const int n = tiles_.size();
    if (n == 0 || width() < 10 || height() < 10) return;

    const int W = width(), H = height();

    if (focus_) {
        const int tw = std::min(W, H * 16 / 9);
        const int th = tw * 9 / 16;
        for (auto *t : tiles_) {
            if (t->camNumber() == focus_) {
                t->setGeometry((W - tw) / 2, (H - th) / 2, tw, th);
                t->setMaxFps(25);
                t->show();
                t->raise();
            } else {
                t->setMaxFps(0);               // hidden: skip all frame processing
                t->hide();
            }
        }
        return;
    }

    // Fewer tiles -> higher frame rate per tile
    const int fps = n <= 4 ? 20 : (n <= 8 ? 15 : 12);

    const int gap = 4;

    if (dvr_ && n == 8) {
        layoutDvr8(W, H, gap);
        return;
    }

    // Pick the column count that uses the window best:
    //  - fit mode : biggest strict-16:9 tiles
    //  - fill mode: cells closest to 16:9 (least stretching), all space used
    int cols = 1;
    double bestScore = -1e18;
    for (int c = 1; c <= n; ++c) {
        const int r = (n + c - 1) / c;
        const int cw = (W - gap * (c - 1)) / c;
        const int ch = (H - gap * (r - 1)) / r;
        if (cw < 1 || ch < 1) continue;
        double score;
        if (fill_)
            score = -std::abs(std::log((double(cw) / ch) / (16.0 / 9.0)));
        else
            score = std::min(cw, ch * 16 / 9);
        score -= (r * c - n) * 0.01;          // prefer fewer empty cells on ties
        if (score > bestScore) { bestScore = score; cols = c; }
    }
    const int rows = (n + cols - 1) / cols;
    const int cellW = (W - gap * (cols - 1)) / cols;
    const int cellH = (H - gap * (rows - 1)) / rows;

    int tw = cellW, th = cellH;
    if (!fill_) {
        tw = std::max(1, std::min(cellW, cellH * 16 / 9));
        th = tw * 9 / 16;
    }
    const int totalH = rows * th + gap * (rows - 1);
    const int oy = (H - totalH) / 2;

    for (int r = 0; r < rows; ++r) {
        const int count = (r == rows - 1) ? n - r * cols : cols;
        int w = tw;
        if (fill_ && count < cols)                      // last row: widen to fill
            w = (W - gap * (count - 1)) / count;
        const int rowW = count * w + gap * (count - 1);
        const int ox = (W - rowW) / 2;                  // centered row
        for (int c = 0; c < count; ++c) {
            auto *t = tiles_[r * cols + c];
            t->setGeometry(ox + c * (w + gap), oy + r * (th + gap), w, th);
            t->setMaxFps(fps);
            t->show();
        }
    }
}

// Classic 8-channel DVR view on a 4x4 unit grid:
//   [ BIG  BIG  BIG | s ]      big  = position 0 (3x3 units, top-left)
//   [ BIG  BIG  BIG | s ]      right column  = positions 1..3 (top to bottom)
//   [ BIG  BIG  BIG | s ]      bottom row    = positions 4..7 (left to right)
//   [ s    s    s   | s ]
void GridView::layoutDvr8(int W, int H, int gap)
{
    const int fps = 12;
    int uw, uh;
    if (fill_) {
        uw = (W - 3 * gap) / 4;
        uh = (H - 3 * gap) / 4;
    } else {
        uw = std::min((W - 3 * gap) / 4, (H - 3 * gap) / 4 * 16 / 9);
        uh = uw * 9 / 16;
    }
    uw = std::max(uw, 1);
    uh = std::max(uh, 1);

    const int totalW = 4 * uw + 3 * gap;
    const int totalH = 4 * uh + 3 * gap;
    const int ox = (W - totalW) / 2;
    const int oy = (H - totalH) / 2;

    // big tile
    tiles_[0]->setGeometry(ox, oy, 3 * uw + 2 * gap, 3 * uh + 2 * gap);
    tiles_[0]->setMaxFps(20);
    tiles_[0]->show();

    // right column (3)
    for (int i = 0; i < 3; ++i) {
        auto *t = tiles_[1 + i];
        t->setGeometry(ox + 3 * (uw + gap), oy + i * (uh + gap), uw, uh);
        t->setMaxFps(fps);
        t->show();
    }
    // bottom row (4)
    for (int j = 0; j < 4; ++j) {
        auto *t = tiles_[4 + j];
        t->setGeometry(ox + j * (uw + gap), oy + 3 * (uh + gap), uw, uh);
        t->setMaxFps(fps);
        t->show();
    }
}
