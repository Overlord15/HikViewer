#include <QApplication>
#include "MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("HikViewer");
    app.setOrganizationName("HikViewer");
    MainWindow w;
    w.resize(1280, 780);
    w.show();
    return app.exec();
}
