#include "OptiFineInstaller.h"
#include "Catalog.h"
#include "Game.h"
#include "Launcher.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>
#include <QUrlQuery>
#include <miniz.h>

namespace {
bool validPart(const QString& part) {
    return !part.contains("..") && QRegularExpression("^[A-Za-z0-9][A-Za-z0-9._-]*$").match(part).hasMatch();
}
QJsonObject readJson(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}
bool writeBytes(const QString& path, const QByteArray& bytes) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}
bool installerArchive(const QByteArray& bytes) {
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0)) return false;
    const bool found = mz_zip_reader_locate_file(&zip, "optifine/Installer.class", nullptr, 0) >= 0;
    mz_zip_reader_end(&zip);
    return found;
}
}

OptiFineInstaller::OptiFineInstaller(Catalog* catalog, const QString& cache, QObject* parent)
    : QObject(parent), catalog(catalog), cache(cache) {}

QString OptiFineInstaller::installerFilename(const QString& minecraft, const QString& edition) {
    if (!validPart(minecraft) || !validPart(edition)) return {};
    return (edition.contains("_pre", Qt::CaseInsensitive) ? "preview_" : "") +
           QString("OptiFine_") + minecraft + "_" + edition + ".jar";
}
QString OptiFineInstaller::runtimeDirectory(const QString& instanceDirectory, const QString& minecraft, const QString& edition) {
    if (installerFilename(minecraft, edition).isEmpty()) return {};
    return QDir(instanceDirectory).filePath("optifine-runtime/" + minecraft + "_" + edition);
}
QString OptiFineInstaller::profileId(const QString& runtime, const QString& minecraft, const QString& edition) {
    if (runtime.isEmpty() || installerFilename(minecraft, edition).isEmpty()) return {};
    const QDir versions(QDir(runtime).filePath("versions"));
    const QString coordinate = "optifine:OptiFine:" + minecraft + "_" + edition;
    for (const auto& entry : versions.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString id = entry.fileName();
        const auto profile = readJson(QDir(entry.absoluteFilePath()).filePath(id + ".json"));
        if (profile.value("inheritsFrom").toString() != minecraft) continue;
        for (const auto& library : profile.value("libraries").toArray())
            if (library.toObject().value("name").toString() == coordinate) return id;
    }
    return {};
}
QUrl OptiFineInstaller::mirrorDownload(const QByteArray& page, const QString& filename) {
    QString html = QString::fromUtf8(page);
    html.replace("&amp;", "&");
    const QRegularExpression link(R"rx(["'](downloadx\?[^"'<> ]+)["'])rx", QRegularExpression::CaseInsensitiveOption);
    auto matches = link.globalMatch(html);
    while (matches.hasNext()) {
        const QUrl url = QUrl("https://optifine.net/").resolved(QUrl(matches.next().captured(1)));
        const QUrlQuery query(url);
        if (url.scheme() == "https" && url.host() == "optifine.net" && url.path() == "/downloadx" &&
            query.queryItemValue("f") == filename && !query.queryItemValue("x").isEmpty()) return url;
    }
    return {};
}
void OptiFineInstaller::install(const Instance& instance, const QString& sourceDirectory, const QString& instanceDirectory) {
    source = sourceDirectory; game = instance.minecraft; edition = instance.loaderVersion;
    destination = runtimeDirectory(instanceDirectory, game, edition);
    const QString filename = installerFilename(game, edition);
    if (filename.isEmpty() || destination.isEmpty()) { finish(false, "optifineVersionInvalid"); return; }
    java = Game::javaExecutable(instance, source);
    if (!profileId(destination, game, edition).isEmpty()) { finish(true); return; }
    if (QFileInfo::exists(destination)) { finish(false, "optifineInstallFailed", destination); return; }
    const QString base = QDir(source).filePath("versions/" + game + "/" + game);
    if (!QFileInfo::exists(base + ".json") || !QFileInfo::exists(base + ".jar")) {
        finish(false, "optifineBaseMissing", game); return;
    }
    if (java.isEmpty() || !QFileInfo::exists(java)) { finish(false, "optifineJava"); return; }
    stage = std::make_unique<QTemporaryDir>(QDir(cache).filePath("optifine-XXXXXX"));
    if (!stage->isValid()) { finish(false, "optifineInstallFailed"); return; }
    emit progress(-1);
    const QUrl page("https://optifine.net/adloadx?f=" + filename);
    catalog->get(page, this, [this, filename](const QByteArray& data, int, const QString& error) {
        if (!error.isEmpty()) { finish(false, "optifineDownloadFailed", error); return; }
        const QUrl url = mirrorDownload(data, filename);
        if (!url.isValid() || url.isEmpty()) { finish(false, "optifineDownloadFailed"); return; }
        download(url);
    });
}
void OptiFineInstaller::download(const QUrl& url) {
    auto* reply = catalog->get(url, this, [this](const QByteArray& data, int, const QString& error) {
        if (!error.isEmpty() || data.size() > 64 * 1024 * 1024 || !installerArchive(data)) {
            finish(false, "optifineDownloadFailed", error); return;
        }
        runInstaller(data);
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        emit progress(total > 0 ? int(100.0 * received / total) : -1);
    });
}
void OptiFineInstaller::runInstaller(const QByteArray& data) {
    emit progress(-1);
    const QString root = stage->filePath("minecraft");
    const QString base = QDir(root).filePath("versions/" + game + "/" + game);
    const QString original = QDir(source).filePath("versions/" + game + "/" + game);
    const QString bridge = stage->filePath("bridge/OptiFineInstallBridge.class");
    const QString jar = stage->filePath(installerFilename(game, edition));
    QFile helper(":/optifine/OptiFineInstallBridge.class");
    if (!helper.open(QIODevice::ReadOnly) || !writeBytes(bridge, helper.readAll()) || !writeBytes(jar, data) ||
        !QDir().mkpath(QFileInfo(base).absolutePath()) || !QFile::copy(original + ".json", base + ".json") ||
        !QFile::copy(original + ".jar", base + ".jar") ||
        !writeBytes(QDir(root).filePath("launcher_profiles.json"), R"({"profiles":{}})")) {
        finish(false, "optifineInstallFailed"); return;
    }
    auto* process = new QProcess(this);
    process->setWorkingDirectory(stage->path());
    process->setStandardOutputFile(QProcess::nullDevice());
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) { process->deleteLater(); finish(false, "optifineJava"); }
    });
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
        [this, process, root, base](int code, QProcess::ExitStatus status) {
            const QString detail = QString::fromLocal8Bit(process->readAllStandardError()).trimmed().left(1500);
            process->deleteLater();
            if (status != QProcess::NormalExit || code != 0 || profileId(root, game, edition).isEmpty()) {
                finish(false, "optifineInstallFailed", detail); return;
            }
            QFile::remove(base + ".jar");
            QFile::remove(base + ".json");
            QFile::remove(QDir(root).filePath("launcher_profiles.json"));
            if (!QDir().mkpath(QFileInfo(destination).absolutePath()) || !QDir().rename(root, destination)) {
                finish(false, "optifineInstallFailed", destination); return;
            }
            finish(true);
        });
    process->start(java, {"-Djava.awt.headless=true", "-cp",
        QFileInfo(bridge).absolutePath() + QDir::listSeparator() + jar, "OptiFineInstallBridge", root});
}
void OptiFineInstaller::finish(bool success, const QString& key, const QString& detail) {
    stage.reset();
    emit finished(success, key, detail);
}
