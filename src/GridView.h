#pragma once
#include <QList>
#include <QTimer>
#include <QUrl>
#include <QVector>
#include <QWidget>

class CameraTile;

// Lays out camera tiles in a centered grid of strict 16:9 cells.
class GridView : public QWidget
{
    Q_OBJECT
public:
    explicit GridView(QWidget *parent = nullptr);

    void setCameraCount(int n, const QList<int> &savedOrder = {});
    // (Re)connects every camera one after another (staggered) so the DVR is
    // not hit with 16 simultaneous RTSP SETUP requests.
    void connectAll(const QString &host, int port, const QString &user,
                    const QString &pass, bool mainStream);
    void disconnectAll();
    QList<int> order() const;   // camera numbers in grid position order
    void setDvrLayout(bool on);   // 8 cameras: one big tile + 7 small (classic DVR)
    void setFillMode(bool fill);  // true: tiles stretch to use ALL space

signals:
    void orderChanged();

protected:
    void resizeEvent(QResizeEvent *) override;

private:
    struct Job { CameraTile *tile; QUrl url; QString label; };

    void relayout();
    void layoutDvr8(int W, int H, int gap);
    void onSwap(int a, int b);
    void toggleFocus(int cam);
    void onStagger();

    QVector<CameraTile *> tiles_;   // index = grid position
    bool fill_ = false;
    bool dvr_ = true;
    int focus_ = 0;                 // 0 = none, else enlarged camera number
    QList<Job> queue_;
    QTimer stagger_;
    int staggerMs_ = 200;
};
