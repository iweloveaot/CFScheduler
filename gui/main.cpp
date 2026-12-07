#include <QApplication>
#include "main_window.h"

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    application.setApplicationName(QStringLiteral("CFS Simulator"));
    MainWindow window;
    window.show();
    return application.exec();
}
