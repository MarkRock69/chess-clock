#include <QApplication>

#include "MainWindow.h"
#include "Storage.h"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    // The application name decides the data folder (~/.local/share/chessclock), so set it first.
    QCoreApplication::setApplicationName(QStringLiteral("chessclock"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Chess Clock"));
    QGuiApplication::setDesktopFileName(QStringLiteral("chessclock"));

    PresetStore::ensureSeeded();

    MainWindow window;
    window.show();
    return app.exec();
}
