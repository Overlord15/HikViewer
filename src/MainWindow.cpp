#include "MainWindow.h"
#include "GridView.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStatusBar>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(tr("HikViewer – Hikvision DVR Live View"));

    ip_ = new QLineEdit; ip_->setPlaceholderText("192.168.1.64"); ip_->setMinimumWidth(140);
    port_ = new QSpinBox; port_->setRange(1, 65535); port_->setValue(554);
    port_->setToolTip(tr("RTSP port (Hikvision default: 554)"));
    user_ = new QLineEdit("admin"); user_->setMaximumWidth(110);
    pass_ = new QLineEdit; pass_->setEchoMode(QLineEdit::Password); pass_->setMaximumWidth(140);
    cams_ = new QComboBox;
    for (int n = 4; n <= 16; n += 4) cams_->addItem(QString::number(n), n);
    cams_->setToolTip(tr("Number of cameras shown in the grid"));

    quality_ = new QComboBox;
    quality_->addItem(tr("Sub stream (x02)"), false);
    quality_->addItem(tr("Main HD stream (x01)"), true);

    layoutMode_ = new QComboBox;
    layoutMode_->addItem(tr("8-cam: DVR style"), true);
    layoutMode_->addItem(tr("8-cam: Even grid"), false);
    layoutMode_->setToolTip(tr("Layout used when 8 cameras are shown: one big tile + 7 small, or an even grid"));
    fill_ = new QCheckBox(tr("Fill window"));
    fill_->setToolTip(tr("Stretch tiles to use all free space (tiles may be slightly off 16:9)"));
    connectBtn_ = new QPushButton(tr("Connect"));
    fsBtn_ = new QPushButton(tr("Fullscreen"));

    bar_ = new QWidget;
    auto *h = new QHBoxLayout(bar_);
    h->setContentsMargins(8, 6, 8, 6);
    h->addWidget(new QLabel(tr("DVR IP:")));   h->addWidget(ip_);
    h->addWidget(new QLabel(tr("Port:")));     h->addWidget(port_);
    h->addWidget(new QLabel(tr("User:")));     h->addWidget(user_);
    h->addWidget(new QLabel(tr("Password:"))); h->addWidget(pass_);
    h->addWidget(new QLabel(tr("Cameras:")));  h->addWidget(cams_);
    h->addWidget(quality_);
    h->addWidget(layoutMode_);
    h->addWidget(fill_);
    h->addWidget(connectBtn_);
    h->addStretch();
    h->addWidget(fsBtn_);

    grid_ = new GridView;

    auto *central = new QWidget;
    auto *v = new QVBoxLayout(central);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    v->addWidget(bar_);
    v->addWidget(grid_, 1);
    setCentralWidget(central);

    statusBar()->showMessage(tr("Enter DVR details and press Connect. Drag tiles to rearrange, double-click to enlarge."));

    loadSettings();
    onCountChanged();
    // Last IP/user/count/quality are restored; the password is never stored,
    // so put the cursor straight into the password box.
    (ip_->text().isEmpty() ? ip_ : pass_)->setFocus();

    grid_->setFillMode(fill_->isChecked());   // restore saved mode
    grid_->setDvrLayout(layoutMode_->currentData().toBool());
    connect(layoutMode_, &QComboBox::currentIndexChanged, this, [this] {
        grid_->setDvrLayout(layoutMode_->currentData().toBool());
        saveSettings();
    });
    connect(fill_, &QCheckBox::toggled, this, [this](bool on) { grid_->setFillMode(on); saveSettings(); });
    connect(connectBtn_, &QPushButton::clicked, this, &MainWindow::toggleConnection);
    connect(fsBtn_, &QPushButton::clicked, this, &MainWindow::toggleFullscreen);
    connect(quality_, &QComboBox::currentIndexChanged, this, &MainWindow::onQualityChanged);
        connect(cams_, &QComboBox::currentIndexChanged, this, [this] { onCountChanged(); });
    connect(grid_, &GridView::orderChanged, this, &MainWindow::saveSettings);
    connect(pass_, &QLineEdit::returnPressed, this, [this] { if (!connected_) toggleConnection(); });
}

MainWindow::~MainWindow() { saveSettings(); }

void MainWindow::setConnected(bool on)
{
    connected_ = on;
    connectBtn_->setText(on ? tr("Disconnect") : tr("Connect"));
    for (QWidget *w : {static_cast<QWidget *>(ip_), static_cast<QWidget *>(port_),
                       static_cast<QWidget *>(user_), static_cast<QWidget *>(pass_)})
        w->setEnabled(!on);
}

void MainWindow::toggleConnection()
{
    if (connected_) {
        grid_->disconnectAll();
        setConnected(false);
        statusBar()->showMessage(tr("Disconnected."));
        return;
    }
    if (ip_->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("HikViewer"), tr("Please enter the DVR IP address."));
        return;
    }
    saveSettings();
    const bool mainStream = quality_->currentData().toBool();
    grid_->connectAll(ip_->text(), port_->value(), user_->text(), pass_->text(), mainStream);
    setConnected(true);
    statusBar()->showMessage(tr("Connecting to %1 – %2 cameras, %3")
                             .arg(ip_->text()).arg(cams_->currentData().toInt()).arg(quality_->currentText()));
}

void MainWindow::onQualityChanged()
{
    saveSettings();
    if (connected_)
        grid_->connectAll(ip_->text(), port_->value(), user_->text(), pass_->text(),
                          quality_->currentData().toBool());
}

void MainWindow::onCountChanged()
{
    static int last = -1;
    const int n = cams_->currentData().toInt();
    if (n == last) return;
    last = n;

    QSettings s;
    QList<int> saved;
    for (const QString &x : s.value(QString("order/%1").arg(n)).toStringList()) saved << x.toInt();
    grid_->setCameraCount(n, saved);
    if (connected_)
        grid_->connectAll(ip_->text(), port_->value(), user_->text(), pass_->text(),
                          quality_->currentData().toBool());
}

void MainWindow::toggleFullscreen()
{
    const bool fs = !isFullScreen();
    bar_->setVisible(!fs);
    statusBar()->setVisible(!fs);
    fs ? showFullScreen() : showNormal();
}

void MainWindow::saveSettings()
{
    QSettings s;
    s.setValue("ip", ip_->text());
    s.setValue("port", port_->value());
    s.setValue("user", user_->text());
    s.setValue("cams", cams_->currentData().toInt());
    s.setValue("quality", quality_->currentIndex());
    s.setValue("fill", fill_->isChecked());
    s.setValue("layout8", layoutMode_->currentIndex());
    QStringList ord;
    for (int c : grid_->order()) ord << QString::number(c);
    s.setValue(QString("order/%1").arg(cams_->currentData().toInt()), ord);
    // The password is intentionally NOT stored.
}

void MainWindow::loadSettings()
{
    QSettings s;
    ip_->setText(s.value("ip").toString());
    port_->setValue(s.value("port", 554).toInt());
    user_->setText(s.value("user", "admin").toString());
    const int idx = cams_->findData(s.value("cams", 16).toInt());
    cams_->setCurrentIndex(idx >= 0 ? idx : cams_->findData(16));
    quality_->setCurrentIndex(s.value("quality", 0).toInt());
    fill_->setChecked(s.value("fill", false).toBool());
    layoutMode_->setCurrentIndex(s.value("layout8", 0).toInt());
}

void MainWindow::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape && isFullScreen()) toggleFullscreen();
    else if (e->key() == Qt::Key_F11) toggleFullscreen();
    else QMainWindow::keyPressEvent(e);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    saveSettings();
    QSettings().sync();
    grid_->disconnectAll();
    QMainWindow::closeEvent(e);
}
