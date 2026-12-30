#include "Game.h"
#include "Launcher.h"
#include "Theme.h"
#include <QApplication>
#include <QIcon>
#include <QSslSocket>
#include <QTemporaryDir>
#include <QTextStream>

namespace {
// Run by CI against the packaged application to catch missing plugins and libraries.
int smokeTest() {
    QTextStream out(stdout);
    QTemporaryDir data;
    if (!data.isValid()) { out << "FAIL: no writable temporary directory\n"; return 1; }
    LauncherWindow window(nullptr, data.path());
    window.show();
    QApplication::processEvents();
    bool ok = true;
    const auto require = [&](bool condition, const char* what) {
        out << (condition ? "ok: " : "FAIL: ") << what << '\n';
        ok = ok && condition;
    };
    require(!QIcon(":/logo.svg").pixmap(42, 42).isNull(), "SVG icon plugin");
    require(QSslSocket::supportsSsl(), "TLS backend");
    return ok ? 0 : 1;
}
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("AI Launcher");
    app.setApplicationVersion(APP_VERSION);
    app.setOrganizationName("AI Launcher");
    app.setDesktopFileName("ai-launcher");
    app.setWindowIcon(QIcon(":/logo.svg"));
    Theme::apply(app);
    const QStringList arguments = app.arguments();
    if (arguments.contains("--version")) { QTextStream(stdout) << APP_VERSION << '\n'; return 0; }
    if (arguments.contains("--list-java")) {
        QTextStream out(stdout);
        for (const auto& java : Game::javaRuntimes()) out << java.major << ' ' << java.path << '\n';
        return 0;
    }
    if (arguments.contains("--smoke-test")) return smokeTest();
    LauncherWindow window;
    window.show();
    return app.exec();
}
