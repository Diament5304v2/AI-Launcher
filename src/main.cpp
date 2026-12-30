#include "Launcher.h"
#include <QApplication>
#include <QIcon>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("AI Launcher");
    app.setApplicationVersion(APP_VERSION);
    app.setOrganizationName("AI Launcher");
    app.setWindowIcon(QIcon(":/logo.svg"));
    LauncherWindow window;
    window.show();
    return app.exec();
}
