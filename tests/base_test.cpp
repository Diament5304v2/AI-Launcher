#include "Launcher.h"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QLabel>
#include <QPushButton>
#include <QSet>
#include <QTemporaryDir>
#include <QDebug>

namespace {
bool check(bool condition, const char* message) {
    if (!condition) qCritical() << message;
    return condition;
}
QJsonObject dictionary(const QString& language) {
    QFile file(":/i18n/" + language + ".json");
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}
bool hasButton(LauncherWindow& window, const QString& text) {
    for (auto* button : window.findChildren<QPushButton*>()) if (button->text() == text) return true;
    return false;
}
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
#ifdef Q_OS_WIN
    // The offscreen platform may not discover Windows fonts automatically.
    const QString font = qEnvironmentVariable("WINDIR") + "/Fonts/segoeui.ttf";
    if (QFile::exists(font)) QFontDatabase::addApplicationFont(font);
#endif
    const auto en = dictionary("en"), pl = dictionary("pl");
    if (!check(!en.isEmpty() && en.keys() == pl.keys(), "Translation keys differ or resources are missing")) return 1;
    for (auto it = en.begin(); it != en.end(); ++it)
        if (!check(!it.value().toString().isEmpty() && !pl.value(it.key()).toString().isEmpty(), "Empty translation")) return 1;

    QTemporaryDir temp(QDir::current().filePath("launcher-test-XXXXXX"));
    if (!check(temp.isValid(), "Cannot create test directory")) return 1;
    const QString root = temp.filePath("data");
    {
        LauncherWindow window(nullptr, root);
        window.show();
        app.processEvents();
        if (!check(hasButton(window, "Create instance"), "Empty instance screen missing")) return 1;
        const QString preview = qEnvironmentVariable("LAUNCHER_TEST_PREVIEW");
        if (!preview.isEmpty() && !check(window.grab().save(preview), "Cannot save preview")) return 1;
        for (auto* button : window.findChildren<QPushButton*>()) {
            if (button->text() == "Settings") { button->click(); break; }
        }
        auto* language = window.findChild<QComboBox*>();
        if (!check(language != nullptr, "Settings language selector missing")) return 1;
        language->setCurrentIndex(language->findData("pl"));
        app.processEvents();
        if (!check(hasButton(window, "Instancje"), "Language did not update live")) return 1;
    }
    LauncherStore store(root);
    if (!check(store.language() == "pl" && store.instances().isEmpty(), "Settings or empty profiles did not persist")) return 1;
    Instance item;
    item.name = "Test instance";
    item.minecraft = "1.21.1";
    item.loader = "Fabric";
    item.loaderVersion = "0.16.0";
    QString error;
    if (!check(store.saveInstance(item, error), "Could not save instance")) return 1;
    LauncherStore reloaded(root);
    if (!check(reloaded.instances().size() == 1, "Instance did not persist")) return 1;
    item = reloaded.instances().first();
    item.name = "Edited";
    if (!check(reloaded.saveInstance(item, error), "Could not edit instance")) return 1;
    LauncherStore edited(root);
    if (!check(edited.instances().first().name == "Edited", "Edit did not persist")) return 1;
    if (!check(edited.removeInstance(item.id, error), "Could not remove instance")) return 1;
    LauncherStore removed(root);
    if (!check(removed.instances().isEmpty() && QDir(removed.instancePath(item.id)).exists(), "Removal did not preserve data")) return 1;
    const QString brokenRoot = temp.filePath("broken");
    QDir().mkpath(brokenRoot);
    QFile broken(QDir(brokenRoot).filePath("instances.json"));
    if (!broken.open(QIODevice::WriteOnly)) return 1;
    broken.write("{ invalid");
    broken.close();
    LauncherStore brokenStore(brokenRoot);
    if (!check(!brokenStore.saveInstance(item, error), "Unreadable profiles were overwritten")) return 1;
    return 0;
}
