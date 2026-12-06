#include "MainWindow.hpp"
#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Secure6502"));

    MainWindow window;
    window.resize(1500, 880);
    window.show();

    return app.exec();
}
