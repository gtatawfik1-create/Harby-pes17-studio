#include "MainWindow.h"
#include "Theme.h"
#include <QApplication>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("HARBY");
    app.setApplicationName("PES17 Studio");
    app.setLayoutDirection(Qt::RightToLeft);
    app.setStyle("Fusion");
    app.setStyleSheet(kTheme);
    // Per-user folder: writable even when the program is installed in Program Files.
    Workspace ws(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/workspace.sqlite");
    if (!ws.isOpen()) {
        QMessageBox::critical(nullptr, "HARBY", "تعذر فتح قاعدة البيانات:\n" + ws.error());
        return 1;
    }
    MainWindow window(ws);
    window.show();
    return app.exec();
}
