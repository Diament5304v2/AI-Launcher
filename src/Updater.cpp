#include "Updater.h"
#include "Catalog.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QFile>
#include <QUrl>
#include <QVersionNumber>
#include <memory>

namespace {
const QString repository = "Diament5304v2/AI-Launcher";
QVersionNumber versionNumber(QString tag) {
    if (tag.startsWith('v', Qt::CaseInsensitive)) tag.remove(0, 1);
    return QVersionNumber::fromString(tag);
}
}
Updater::Updater(Catalog* catalog, const QString& cacheDirectory, QObject* parent)
    : QObject(parent), catalog(catalog), cache(cacheDirectory) {}
bool Updater::isNewer(const QString& tag, const QString& installed) {
    const auto remote = versionNumber(tag), local = versionNumber(installed);
    return !remote.isNull() && !local.isNull() && QVersionNumber::compare(remote, local) > 0;
}
QString Updater::installerName(const QJsonArray& assets, bool appImage) {
    Q_UNUSED(appImage)
    for (const auto& value : assets) {
        const QString name = value.toObject().value("name").toString();
        if (name.contains('/') || name.contains('\\')) continue;
#ifdef Q_OS_WIN
        if (name == "AI-Launcher-Setup.exe") return name;
#elif defined(Q_OS_MACOS)
        if (name == "AI-Launcher-macOS.dmg") return name;
#else
        if (appImage ? name == "AI-Launcher-x86_64.AppImage"
                     : name.startsWith("ai-launcher-") && name.endsWith(".deb")) return name;
#endif
    }
    return {};
}
bool Updater::digestMatches(const QString& expected, const QByteArray& sha256) {
    // Older releases carry no digest; GitHub adds "sha256:<hex>" to newer assets.
    if (!expected.startsWith("sha256:")) return true;
    return QByteArray::fromHex(expected.mid(7).toLatin1()) == sha256;
}
void Updater::setState(State state, const QString& key) {
    currentState = state;
    messageKey = key;
    emit changed();
}
void Updater::setProgress(int value) {
    percent = value;
    emit progressChanged(value);
}
void Updater::check(const QString& githubCli) {
    if (currentState == Checking || currentState == Downloading) return;
    cli = githubCli.isEmpty() ? QStandardPaths::findExecutable("gh") : githubCli;
    releaseTag.clear(); assetName.clear(); assetUrl.clear(); assetDigest.clear(); viaCli = false;
    setState(Checking, "updateChecking");
    catalog->get(QUrl("https://api.github.com/repos/" + repository + "/releases/latest"), this,
        [this](const QByteArray& data, int status, const QString& error) {
            if (error.isEmpty() && status >= 200 && status < 300) {
                acceptRelease(QJsonDocument::fromJson(data).object(), false);
            } else if (status == 404 || status == 401 || (status == 403 && !cli.isEmpty())) {
                // A 403 without GitHub CLI is normally the anonymous rate limit.
                checkWithCli();
            } else setState(Failed, "updateUnavailable");
        });
}
void Updater::checkWithCli() {
    if (cli.isEmpty() || !QFileInfo::exists(cli)) { setState(Failed, "updateNeedsCli"); return; }
    auto* process = new QProcess(this);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) { process->deleteLater(); setState(Failed, "updateNeedsCli"); }
    });
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
        [this, process](int code, QProcess::ExitStatus) {
            const auto data = process->readAllStandardOutput();
            process->deleteLater();
            if (code != 0) { setState(Failed, "updateNeedsCli"); return; }
            acceptRelease(QJsonDocument::fromJson(data).object(), true);
        });
    process->start(cli, {"api", "repos/" + repository + "/releases/latest"});
}
void Updater::acceptRelease(const QJsonObject& release, bool privateRelease) {
    releaseTag = release.value("tag_name").toString();
    if (releaseTag.isEmpty()) { setState(Failed, "updateUnavailable"); return; }
    if (!isNewer(releaseTag, APP_VERSION)) { setState(Current, "updateCurrent"); return; }
    const auto assets = release.value("assets").toArray();
    assetName = installerName(assets, qEnvironmentVariableIsSet("APPIMAGE"));
    if (assetName.isEmpty()) { setState(Failed, "updateNoAsset"); return; }
    for (const auto& value : assets) {
        const auto asset = value.toObject();
        if (asset.value("name").toString() == assetName) {
            assetUrl = asset.value("browser_download_url").toString();
            assetDigest = asset.value("digest").toString();
        }
    }
    viaCli = privateRelease;
    setState(Available, "updateAvailable");
}
void Updater::download() {
    if (currentState != Available) return;
    const QString folder = QDir(cache).filePath("launcher-update/" + versionNumber(releaseTag).toString());
    if (!QDir().mkpath(folder)) { setState(Failed, "updateDownloadFailed"); return; }
    const QString target = QDir(folder).filePath(assetName);
    setProgress(0);
    setState(Downloading, "updateDownloading");
    if (viaCli) {
        auto* process = new QProcess(this);
        connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) { process->deleteLater(); setState(Failed, "updateDownloadFailed"); }
        });
        connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this, process, target](int code, QProcess::ExitStatus) {
                process->deleteLater();
                QFile downloaded(target);
                QCryptographicHash hash(QCryptographicHash::Sha256);
                if (code != 0 || !downloaded.open(QIODevice::ReadOnly) || downloaded.size() == 0 ||
                    !hash.addData(&downloaded) || !digestMatches(assetDigest, hash.result())) {
                    setState(Failed, "updateDownloadFailed"); return;
                }
                setState(Current, "updateDownloaded");
                emit installerReady(target);
            });
        setProgress(-1);
        process->start(cli, {"release", "download", releaseTag, "--repo", repository, "--pattern", assetName, "--dir", folder, "--clobber"});
        return;
    }
    const QUrl url(assetUrl);
    if (!url.isValid() || url.scheme() != "https") { setState(Failed, "updateDownloadFailed"); return; }
    // Installers can be hundreds of megabytes, so they are written to disk as they arrive.
    auto file = std::make_shared<QSaveFile>(target);
    if (!file->open(QIODevice::WriteOnly)) { setState(Failed, "updateDownloadFailed"); return; }
    auto hash = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
    auto size = std::make_shared<qint64>(0);
    const auto write = [file, hash, size](const QByteArray& data) {
        hash->addData(data);
        *size += file->write(data);
    };
    auto* reply = catalog->get(url, this, [this, target, file, hash, size, write](const QByteArray& data, int, const QString& error) {
        write(data);
        if (!error.isEmpty() || *size <= 0 || !digestMatches(assetDigest, hash->result())) {
            file->cancelWriting();
        }
        // commit() fails after cancelWriting() or after any failed write.
        if (!file->commit()) { setState(Failed, "updateDownloadFailed"); return; }
        setState(Current, "updateDownloaded");
        emit installerReady(target);
    });
    connect(reply, &QNetworkReply::readyRead, this, [reply, write] { write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        setProgress(total > 0 ? qBound(0, int(100.0 * received / total), 100) : -1);
    });
}
