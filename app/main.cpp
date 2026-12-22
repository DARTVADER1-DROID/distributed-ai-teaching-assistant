#include "ui/main_window.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);

    QApplication::setApplicationName("Teaching Assistant Runtime");
    QApplication::setOrganizationName("DARTVADER1-DROID");

    MainWindow window;
    window.show();

    return application.exec();
}
