#include "gui/mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("PagingAlgorithms");
    QCoreApplication::setApplicationName("PagingDesktopClient");
    MainWindow window;
    window.show();
    return app.exec();
}
