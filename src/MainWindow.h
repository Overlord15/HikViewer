#pragma once
#include <QMainWindow>

class QLineEdit;
class QSpinBox;
class QComboBox;
class QPushButton;
class QCheckBox;
class GridView;
class QKeyEvent;
class QCloseEvent;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void keyPressEvent(QKeyEvent *) override;
    void closeEvent(QCloseEvent *) override;

private:
    void toggleConnection();
    void onQualityChanged();
    void onCountChanged();
    void toggleFullscreen();
    void saveSettings();
    void loadSettings();
    void setConnected(bool on);

    QLineEdit *ip_, *user_, *pass_;
    QSpinBox *port_;
    QComboBox *cams_;
    QCheckBox *fill_;
    QComboBox *layoutMode_;
    QComboBox *quality_;
    QPushButton *connectBtn_, *fsBtn_;
    GridView *grid_;
    bool connected_ = false;
    QWidget *bar_;
};
