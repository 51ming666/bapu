#include "MainWindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("Bapu Transcription Tool");
    a.setOrganizationName("MyCompany");

    MainWindow w;
    w.show();
    return a.exec();
}
