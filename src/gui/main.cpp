#include <QApplication>

#include "gui/mainwindow.hpp"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    tempo::gui::MainWindow window;
    window.show();
    return app.exec();
}
