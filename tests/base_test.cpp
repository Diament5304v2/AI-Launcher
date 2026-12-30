#include "Launcher.h"
#include "Catalog.h"
#include "Content.h"
#include "Game.h"
#include "OptiFineInstaller.h"
#include "Theme.h"
#include "Updater.h"
#include <QApplication>
#include <QComboBox>
#include <QCryptographicHash>
#include <QJsonObject>
#include <QSysInfo>
#include <QDir>
#include <QDateTime>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QJsonArray>
#include <QImage>
#include <QBuffer>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSet>
#include <QTemporaryDir>
#include <QTimer>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>
#include <miniz.h>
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
bool liveBrowserUi(const QString& root) {
    LauncherWindow window(nullptr, root);
    window.show();
    for (auto* button : window.findChildren<QPushButton*>()) {
        if (button->text() == "Mods · Modrinth") { button->click(); break; }
    }
    QApplication::processEvents();
    for (auto* button : window.findChildren<QPushButton*>()) {
        if (button->text() == "Browse Modrinth") { button->click(); break; }
    }
    QApplication::processEvents();
    QLineEdit* search = nullptr;
    for (auto* edit : window.findChildren<QLineEdit*>())
        if (edit->placeholderText() == "Search Modrinth") search = edit;
    if (!search) return false;
    search->setText("sodium");
    QEventLoop loop;
    QTimer poll;
    bool found = false;
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        for (auto* text : window.findChildren<QLabel*>())
            if (text->isVisible() && text->text() == "Sodium") { found = true; loop.quit(); return; }
    });
    poll.start(100);
    QTimer::singleShot(30000, &loop, &QEventLoop::quit);
    loop.exec();
    return found && search->text() == "sodium";
}
QByteArray fetch(Catalog& catalog, const QUrl& url, const QJsonObject* body = nullptr) {
    QEventLoop loop;
    QByteArray result;
    bool finished = false;
    const auto callback = [&](const QByteArray& data, int status, const QString& error) {
        finished = true;
        if (error.isEmpty() && status >= 200 && status < 300) result = data;
        else qWarning() << "Catalog request failed" << url << status << error;
        loop.quit();
    };
    auto* reply = body ? catalog.post(url, *body, &loop, callback) : catalog.get(url, &loop, callback);
    QTimer::singleShot(30000, &loop, &QEventLoop::quit);
    loop.exec();
    if (!finished) { reply->abort(); qWarning() << "Catalog request timed out" << url; }
    return result;
}
bool liveCatalog(const QString& cache) {
    Catalog catalog(cache);
    for (const QString& term : {QString(), QString("sodium")}) {
        const QUrl url = Catalog::searchUrl(term, "mod", "1.21.1", "Fabric", "relevance", 0);
        const auto result = QJsonDocument::fromJson(fetch(catalog, url)).object();
        if (result.value("hits").toArray().isEmpty()) {
            qWarning() << "Search failed" << url.toEncoded() << result;
            return false;
        }
        if (term == "sodium") {
            QUrl icon;
            for (const auto& value : result.value("hits").toArray()) {
                const QUrl candidate(value.toObject().value("icon_url").toString());
                if (candidate.path().endsWith(".webp", Qt::CaseInsensitive)) { icon = candidate; break; }
            }
            if (icon.isEmpty()) return false;
            QEventLoop loop;
            QImage image;
            catalog.getImage(icon, &loop, [&](const QImage& result) { image = result; loop.quit(); });
            QTimer::singleShot(30000, &loop, &QEventLoop::quit);
            loop.exec();
            if (image.isNull()) { qWarning() << "Live WebP preview failed"; return false; }
        }
    }
    const auto packs = QJsonDocument::fromJson(fetch(catalog,
        Catalog::searchUrl("fabulously optimized", "modpack", {}, {}, "downloads", 0))).object();
    if (packs.value("hits").toArray().isEmpty()) return false;
    const auto resources = QJsonDocument::fromJson(fetch(catalog,
        Catalog::searchUrl("faithful", "resourcepack", "1.21.1", {}, "downloads", 0))).object();
    if (resources.value("hits").toArray().isEmpty()) return false;
    const QString resourceId = resources.value("hits").toArray().first().toObject().value("project_id").toString();
    const auto versionsForPack = QJsonDocument::fromJson(fetch(catalog, Content::versionUrl(resourceId, "1.21.1"))).array();
    bool foundZip = false;
    for (const auto& version : versionsForPack)
        for (const auto& file : version.toObject().value("files").toArray())
            if (file.toObject().value("filename").toString().endsWith(".zip", Qt::CaseInsensitive)) foundZip = true;
    if (!foundZip) return false;
    if (QJsonDocument::fromJson(fetch(catalog, Content::versionUrl("sodium", "1.21.1", "fabric"))).array().isEmpty()) return false;
    if (Catalog::minecraftVersions(fetch(catalog, QUrl("https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"))).isEmpty()) return false;
    for (const QString& loader : {QString("Fabric"), QString("Forge"), QString("NeoForge")}) {
        const auto urls = Catalog::loaderUrls(loader, "1.21.1");
        if (urls.isEmpty() || Catalog::loaderVersions(loader, "1.21.1", fetch(catalog, QUrl(urls.first()))).isEmpty()) return false;
    }
    const auto versions = QJsonDocument::fromJson(fetch(catalog,
        QUrl("https://api.modrinth.com/v2/project/sodium/version?game_versions=%5B%221.21.1%22%5D&loaders=%5B%22fabric%22%5D"))).array();
    if (versions.isEmpty()) return false;
    const auto files = versions.first().toObject().value("files").toArray();
    if (files.isEmpty()) return false;
    const QString hash = files.first().toObject().value("hashes").toObject().value("sha1").toString();
    if (hash.isEmpty()) return false;
    const QJsonObject lookup{{"hashes", QJsonArray{hash}}, {"algorithm", "sha1"}};
    const auto found = QJsonDocument::fromJson(fetch(catalog, QUrl("https://api.modrinth.com/v2/version_files"), &lookup)).object();
    const QJsonObject update{{"hashes", QJsonArray{hash}}, {"algorithm", "sha1"},
        {"loaders", QJsonArray{"fabric"}}, {"game_versions", QJsonArray{"1.21.1"}}, {"version_types", QJsonArray{"release"}}};
    const auto latest = QJsonDocument::fromJson(fetch(catalog, QUrl("https://api.modrinth.com/v2/version_files/update"), &update)).object();
    return found.contains(hash) && latest.contains(hash);
}
bool writeFile(const QString& path, const QByteArray& data) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}
bool gamePlanTest(const QString& root) {
    const QString source = QDir(root).filePath("minecraft");
    const QString instance = QDir(root).filePath("instance");
    const QString natives = QDir(root).filePath("natives");
    if (!QDir().mkpath(instance) || !QDir().mkpath(natives)) return false;
    if (!writeFile(source + "/versions/1.21.1/1.21.1.json",
        R"({"id":"1.21.1","mainClass":"example.Main","type":"release","javaVersion":{"majorVersion":21},"arguments":{"jvm":["-cp","${classpath}"],"game":["--username","${auth_player_name}","--uuid","${auth_uuid}"]}})")) return false;
    if (!writeFile(source + "/versions/1.21.1/1.21.1.jar", "fixture") ||
        !writeFile(source + "/versions/fabric-test/fabric-test.json",
        R"({"id":"fabric-test","inheritsFrom":"1.21.1","mainClass":"fabric.Main","libraries":[{"name":"net.fabricmc:fabric-loader:0.16.0"}]})") ||
        !writeFile(source + "/libraries/net/fabricmc/fabric-loader/0.16.0/fabric-loader-0.16.0.jar", "fixture") ||
        !writeFile(root + "/java", "fixture")) return false;
    Instance profile;
    profile.minecraft = "1.21.1"; profile.loader = "Fabric"; profile.loaderVersion = "0.16.0"; profile.javaPath = root + "/java";
    const auto plan = Game::prepare(profile, source, instance, "PlayerOne", natives, false);
    if (!plan.error.isEmpty() || !plan.arguments.contains("fabric.Main") || !plan.arguments.contains("PlayerOne")) return false;
    profile.minecraft = "missing";
    return Game::prepare(profile, source, instance, "PlayerOne", natives, false).error == "gameProfileMissing";
}
bool optifinePlanTest(const QString& root) {
    const QString source = root + "/source", instance = root + "/instance", natives = root + "/natives";
    const QString runtime = OptiFineInstaller::runtimeDirectory(instance, "1.21.1", "HD_U_TEST");
    if (!QDir().mkpath(natives) ||
        !writeFile(source + "/versions/1.21.1/1.21.1.json",
            R"({"id":"1.21.1","mainClass":"example.Main","arguments":{"jvm":["-cp","${classpath}"],"game":[]}})") ||
        !writeFile(source + "/versions/1.21.1/1.21.1.jar", "fixture") ||
        !writeFile(runtime + "/versions/test-optifine/test-optifine.json",
            R"({"id":"test-optifine","inheritsFrom":"1.21.1","mainClass":"net.minecraft.launchwrapper.Launch","libraries":[{"name":"optifine:OptiFine:1.21.1_HD_U_TEST"}],"arguments":{"game":["--tweakClass","optifine.OptiFineTweaker"]}})") ||
        !writeFile(runtime + "/libraries/optifine/OptiFine/1.21.1_HD_U_TEST/OptiFine-1.21.1_HD_U_TEST.jar", "fixture") ||
        !writeFile(root + "/java", "fixture")) return false;
    Instance profile;
    profile.minecraft = "1.21.1"; profile.loader = "OptiFine"; profile.loaderVersion = "HD_U_TEST"; profile.javaPath = root + "/java";
    const auto plan = Game::prepare(profile, source, instance, "PlayerOne", natives, false);
    return plan.error.isEmpty() && plan.arguments.contains("optifine.OptiFineTweaker") &&
        OptiFineInstaller::profileId(runtime, profile.minecraft, profile.loaderVersion) == "test-optifine";
}
bool liveOptifine(const QString& root) {
    const QString source = qEnvironmentVariable("AI_LAUNCHER_OPTIFINE_GAME");
    const QString cache = root + "/cache", instanceDir = root + "/instance";
    if (!QDir().mkpath(cache) || !QDir().mkpath(instanceDir)) return false;
    Catalog catalog(root + "/network");
    OptiFineInstaller installer(&catalog, cache);
    Instance instance;
    instance.minecraft = qEnvironmentVariable("AI_LAUNCHER_OPTIFINE_VERSION", "1.21.11");
    instance.loader = "OptiFine";
    instance.loaderVersion = qEnvironmentVariable("AI_LAUNCHER_OPTIFINE_EDITION", "HD_U_J9");
    instance.javaPath = qEnvironmentVariable("AI_LAUNCHER_OPTIFINE_JAVA");
    const auto editions = Catalog::loaderVersions("OptiFine", instance.minecraft,
        fetch(catalog, QUrl(Catalog::loaderUrls("OptiFine", instance.minecraft).first())));
    if (!editions.contains(instance.loaderVersion)) { qWarning() << "OptiFine edition missing from catalog"; return false; }
    QEventLoop loop;
    bool done = false, success = false;
    QObject::connect(&installer, &OptiFineInstaller::finished, &loop,
        [&](bool ok, const QString& key, const QString& detail) {
            done = true; success = ok;
            if (!ok) qWarning() << key << detail;
            loop.quit();
        });
    installer.install(instance, source, instanceDir);
    if (!done) { QTimer::singleShot(180000, &loop, &QEventLoop::quit); loop.exec(); }
    if (!done || !success) return false;
    const QString natives = root + "/natives";
    if (!QDir().mkpath(natives)) return false;
    const auto plan = Game::prepare(instance, source, instanceDir, "PlayerOne", natives, false);
    if (!plan.error.isEmpty()) qWarning() << plan.error << plan.detail;
    return plan.error.isEmpty() && plan.arguments.contains("optifine.OptiFineTweaker");
}
bool skinPackTest(const QString& root) {
    const QString source = root + "/source";
    const QString jar = source + "/versions/test/test.jar";
    if (!QDir().mkpath(QFileInfo(jar).absolutePath())) return false;
    mz_zip_archive writer{};
    if (!mz_zip_writer_init_file(&writer, jar.toUtf8().constData(), 0)) return false;
    const QByteArray version = R"({"pack_version":{"resource_major":75,"resource_minor":0}})";
    const bool added = mz_zip_writer_add_mem(&writer, "version.json", version.constData(), size_t(version.size()), 0) &&
        mz_zip_writer_add_mem(&writer, "assets/minecraft/textures/entity/player/wide/steve.png", "x", 1, 0);
    const bool finalized = mz_zip_writer_finalize_archive(&writer);
    mz_zip_writer_end(&writer);
    if (!added || !finalized) return false;
    const QString skin = root + "/skin.png";
    QImage image(64, 64, QImage::Format_ARGB32);
    image.fill(Qt::red);
    if (!image.save(skin)) return false;
    const QString instance = root + "/instance";
    if (!Game::createSkinPack(source, "test", skin, instance).isEmpty()) return false;
    const QByteArray zipPath = (instance + "/resourcepacks/AI-Launcher-Skin.zip").toUtf8();
    mz_zip_archive reader{};
    if (!mz_zip_reader_init_file(&reader, zipPath.constData(), 0)) return false;
    const bool ok = mz_zip_reader_locate_file(&reader, "pack.mcmeta", nullptr, 0) >= 0 &&
        mz_zip_reader_locate_file(&reader, "assets/minecraft/textures/entity/player/wide/steve.png", nullptr, 0) >= 0;
    mz_zip_reader_end(&reader);
    return ok;
}
bool localGameTest(const QString& root) {
    const QString version = qEnvironmentVariable("AI_LAUNCHER_LOCAL_VERSION", "1.21.11");
    const QString natives = QDir(root).filePath("local-natives");
    if (!QDir().mkpath(natives)) return false;
    Instance profile;
    profile.minecraft = version;
    profile.loader = "Vanilla";
    profile.ramMb = 2048;
    const auto plan = Game::prepare(profile, qEnvironmentVariable("AI_LAUNCHER_LOCAL_GAME"), root, "PlayerOne", natives);
    if (!plan.error.isEmpty()) qWarning() << "Local game preparation failed" << plan.error << plan.detail;
    return plan.error.isEmpty() && !plan.arguments.isEmpty();
}
bool privateUpdateTest(const QString& cache, const QString& gh) {
    Catalog catalog(cache);
    Updater updater(&catalog, cache);
    QEventLoop loop;
    QObject::connect(&updater, &Updater::changed, &loop, [&] {
        if (updater.state() != Updater::Checking) loop.quit();
    });
    QTimer::singleShot(45000, &loop, &QEventLoop::quit);
    updater.check(gh);
    if (updater.state() == Updater::Checking) loop.exec();
    if (updater.state() == Updater::Failed) qWarning() << "Update check failed" << updater.statusKey();
    return updater.state() == Updater::Current || updater.state() == Updater::Available;
}
}

bool javaSelectionTest() {
    const QVector<JavaRuntime> installed{{"/j25", 25}, {"/j8", 8}, {"/j21", 21}};
    return Game::selectJava(installed, 21) == "/j21" && Game::selectJava(installed, 8) == "/j8" &&
        Game::selectJava(installed, 17) == "/j21" && Game::selectJava(installed, 25) == "/j25" &&
        Game::selectJava(installed, 26).isEmpty() && Game::selectJava({}, 8).isEmpty();
}
bool archRuleTest(const QString& root) {
    const QString source = root + "/source", instance = root + "/instance", natives = root + "/natives";
    if (!QDir().mkpath(natives) ||
        !writeFile(source + "/versions/test/test.json",
            R"({"id":"test","mainClass":"example.Main","arguments":{"jvm":[{"rules":[{"action":"allow","os":{"arch":"x86"}}],"value":"-Donly32bit"}],"game":[]}})") ||
        !writeFile(source + "/versions/test/test.jar", "fixture") || !writeFile(root + "/java", "fixture")) return false;
    Instance profile;
    profile.minecraft = "test"; profile.loader = "Vanilla"; profile.javaPath = root + "/java";
    const auto plan = Game::prepare(profile, source, instance, "PlayerOne", natives, false);
    const bool is32Bit = QSysInfo::currentCpuArchitecture() == "i386";
    return plan.error.isEmpty() && plan.arguments.contains("-Donly32bit") == is32Bit;
}
bool updaterAssetTest() {
    const QJsonArray assets{QJsonObject{{"name", "AI-Launcher-Setup.exe"}}, QJsonObject{{"name", "AI-Launcher-macOS.dmg"}},
        QJsonObject{{"name", "ai-launcher-0.4.0-Linux.deb"}}, QJsonObject{{"name", "AI-Launcher-x86_64.AppImage"}}};
#ifdef Q_OS_WIN
    const bool names = Updater::installerName(assets, false) == "AI-Launcher-Setup.exe";
#elif defined(Q_OS_MACOS)
    const bool names = Updater::installerName(assets, false) == "AI-Launcher-macOS.dmg";
#else
    const bool names = Updater::installerName(assets, false) == "ai-launcher-0.4.0-Linux.deb" &&
        Updater::installerName(assets, true) == "AI-Launcher-x86_64.AppImage";
#endif
    const QByteArray digest = QCryptographicHash::hash("abc", QCryptographicHash::Sha256);
    const QString expected = "sha256:" + QString::fromLatin1(digest.toHex());
    return names && Updater::digestMatches(expected, digest) && Updater::digestMatches({}, digest) &&
        !Updater::digestMatches(expected, QByteArray(32, '\0'));
}
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    Theme::apply(app);
#ifdef Q_OS_WIN
    // The offscreen platform may not discover Windows fonts automatically.
    const QString font = qEnvironmentVariable("WINDIR") + "/Fonts/segoeui.ttf";
    if (QFile::exists(font)) QFontDatabase::addApplicationFont(font);
#endif
    const auto en = dictionary("en"), pl = dictionary("pl");
    const QString searchTerm = QString::fromUtf8("C++ & Żółw%");
    const QUrlQuery searchQuery(Catalog::searchUrl(searchTerm, "mod", "1.21.1", "Fabric", "relevance", 0));
    if (!check(searchQuery.queryItemValue("query", QUrl::FullyDecoded) == searchTerm, "Search text encoding failed")) return 1;
    const auto facets = QJsonDocument::fromJson(searchQuery.queryItemValue("facets", QUrl::FullyDecoded).toUtf8()).array();
    if (!check(facets.size() == 3 && facets.at(0).toArray().contains("project_type:mod") &&
               facets.at(2).toArray().contains("categories:fabric"), "Search filters failed")) return 1;
    const QUrlQuery resourceQuery(Catalog::searchUrl("faithful", "resourcepack", "1.21.1", "Fabric", "downloads", 0));
    const auto resourceFacets = QJsonDocument::fromJson(resourceQuery.queryItemValue("facets", QUrl::FullyDecoded).toUtf8()).array();
    if (!check(resourceFacets.size() == 2 && resourceFacets.at(0).toArray().contains("project_type:resourcepack"),
               "Resource pack filters failed")) return 1;
    QFile webp(WEBP_TEST_IMAGE);
    if (!check(webp.open(QIODevice::ReadOnly) && !Catalog::decodeImage(webp.readAll()).isNull(), "WebP preview decoding failed")) return 1;
    QImage original(32, 16, QImage::Format_ARGB32);
    original.fill(Qt::transparent);
    QByteArray png;
    QBuffer pngBuffer(&png);
    pngBuffer.open(QIODevice::WriteOnly);
    original.save(&pngBuffer, "PNG");
    const QImage preview = Catalog::decodeImage(png);
    if (!check(preview.size() == QSize(128, 64) && preview.hasAlphaChannel() &&
               Catalog::decodeImage("invalid").isNull(), "Image preview handling failed")) return 1;
    if (!check(!en.isEmpty() && en.keys() == pl.keys(), "Translation keys differ or resources are missing")) return 1;
    for (auto it = en.begin(); it != en.end(); ++it)
        if (!check(!it.value().toString().isEmpty() && !pl.value(it.key()).toString().isEmpty(), "Empty translation")) return 1;
    if (!check(Catalog::minecraftVersions(R"({"versions":[{"id":"1.21.1","type":"release"},{"id":"snapshot","type":"snapshot"}]})")
               == QStringList{"1.21.1"}, "Release filtering failed")) return 1;
    if (!check(Catalog::loaderVersions("Fabric", "1.21.1", R"([{"loader":{"version":"0.16.0","stable":true}},{"loader":{"version":"dev","stable":false}}])")
               == QStringList{"0.16.0"}, "Fabric filtering failed")) return 1;
    if (!check(Catalog::loaderVersions("Forge", "1.20.1", "<metadata><version>1.19.4-45.0</version><version>1.20.1-47.4</version></metadata>")
               == QStringList{"1.20.1-47.4"}, "Forge filtering failed")) return 1;
    if (!check(Catalog::loaderVersions("NeoForge", "1.21.1", "<metadata><version>21.0.1</version><version>21.1.10</version></metadata>")
               == QStringList{"21.1.10"}, "NeoForge filtering failed")) return 1;
    if (!check(Catalog::loaderVersions("OptiFine", "1.21.1",
        R"(<a href="adloadx?f=OptiFine_1.21.1_HD_U_J1.jar">a</a><a href="adloadx?f=preview_OptiFine_1.21.1_HD_U_J2_pre1.jar">b</a><a href="adloadx?f=OptiFine_1.20.1_HD_U_I1.jar">c</a>)")
        == QStringList{"HD_U_J1", "HD_U_J2_pre1"}, "OptiFine filtering failed")) return 1;
    if (!check(QDateTime::fromString("2024-08-03T11:22:33.123456Z", Qt::ISODate).isValid(),
               "Modrinth publication timestamp could not be parsed")) return 1;
    if (!check(Game::offlineUuid("Notch") == "b50ad385829d3141a2167e7d7539ba7f", "Offline UUID mismatch")) return 1;
    if (!check(Updater::isNewer("v0.3.0", "0.2.0") && !Updater::isNewer("v0.2.0", "0.3.0") &&
               !Updater::isNewer("invalid", "0.3.0"), "Release comparison failed")) return 1;

    QTemporaryDir temp(QDir::current().filePath("launcher-test-XXXXXX"));
    if (!check(temp.isValid(), "Cannot create test directory")) return 1;
    if (!check(gamePlanTest(temp.filePath("game")), "Local game launch plan failed")) return 1;
    if (!check(javaSelectionTest(), "Java runtime selection failed")) return 1;
    if (!check(archRuleTest(temp.filePath("arch")), "Architecture rule matching failed")) return 1;
    if (!check(updaterAssetTest(), "Update asset selection failed")) return 1;
    if (!check(optifinePlanTest(temp.filePath("optifine")), "OptiFine launch plan failed")) return 1;
    if (!check(OptiFineInstaller::installerFilename("1.21.4", "HD_U_J4_pre2") == "preview_OptiFine_1.21.4_HD_U_J4_pre2.jar" &&
               OptiFineInstaller::installerFilename("../bad", "edition").isEmpty(), "OptiFine filename failed")) return 1;
    const auto mirror = OptiFineInstaller::mirrorDownload(
        R"(<a href="downloadx?f=OptiFine_1.21.1_HD_U_J1.jar&amp;x=abc">Download</a>)",
        "OptiFine_1.21.1_HD_U_J1.jar");
    if (!check(mirror.host() == "optifine.net" && mirror.path() == "/downloadx", "OptiFine mirror parsing failed")) return 1;
    if (qEnvironmentVariableIsSet("AI_LAUNCHER_OPTIFINE_GAME") &&
        !check(liveOptifine(temp.filePath("live-optifine")), "Official OptiFine installation failed")) return 1;
    if (!check(skinPackTest(temp.filePath("skin")), "Skin resource pack creation failed")) return 1;
    if (qEnvironmentVariableIsSet("AI_LAUNCHER_LOCAL_GAME") &&
        !check(localGameTest(temp.path()), "Installed game preparation failed")) return 1;
    if (qEnvironmentVariableIsSet("AI_LAUNCHER_GH") &&
        !check(privateUpdateTest(temp.filePath("updates"), qEnvironmentVariable("AI_LAUNCHER_GH")), "Private update check failed")) return 1;
    if (qEnvironmentVariableIsSet("AI_LAUNCHER_LIVE_TESTS") &&
        !check(liveCatalog(temp.filePath("network")), "Live catalog test failed")) return 1;
    if (qEnvironmentVariableIsSet("AI_LAUNCHER_LIVE_TESTS") &&
        !check(liveBrowserUi(temp.filePath("browser-ui")), "Live browser UI test failed")) return 1;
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
        // Screenshots of every page let reviewers compare the three operating systems.
        const QString previewDirectory = qEnvironmentVariable("LAUNCHER_TEST_PREVIEW_DIR");
        if (!previewDirectory.isEmpty()) {
            QDir().mkpath(previewDirectory);
            for (const QString& name : {"Instances", "Mods · Modrinth", "Accounts", "Console / Logs", "Settings"}) {
                for (auto* button : window.findChildren<QPushButton*>())
                    if (button->text() == name) { button->click(); break; }
                app.processEvents();
                const QString file = QString(name).section(' ', 0, 0).toLower() + ".png";
                if (!check(window.grab().save(previewDirectory + "/" + file), "Cannot save page preview")) return 1;
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            }
            language = window.findChild<QComboBox*>();
            if (!check(language != nullptr, "Settings language selector missing")) return 1;
        }
        language->setCurrentIndex(language->findData("pl"));
        app.processEvents();
        if (!check(hasButton(window, "Instancje"), "Language did not update live")) return 1;
    }
    LauncherStore store(root);
    if (!check(store.language() == "pl" && store.instances().isEmpty(), "Settings or empty profiles did not persist")) return 1;
    QString error;
    if (!check(store.setAccounts({"PlayerOne", "PlayerTwo"}, "PlayerTwo", error), "Could not save offline accounts")) return 1;
    if (!check(store.setLanguage("en", error), "Could not change language")) return 1;
    LauncherStore accountsReloaded(root);
    if (!check(accountsReloaded.offlineAccounts().size() == 2 && accountsReloaded.activeAccount() == "PlayerTwo",
               "Offline accounts did not persist")) return 1;
    Instance item;
    item.name = "Test instance";
    item.minecraft = "1.21.1";
    item.loader = "Fabric";
    item.loaderVersion = "0.16.0";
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
