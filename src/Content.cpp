#include "Content.h"
#include "Catalog.h"
#include <QDir>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QSaveFile>
#include <QUrlQuery>
#include <miniz.h>

namespace {
bool safePath(const QString& path) {
    if (path.isEmpty() || QDir::isAbsolutePath(path) || path.contains('\\') || path.contains(':')) return false;
    for (const auto& part : path.split('/')) if (part.isEmpty() || part == "." || part == "..") return false;
    return true;
}
bool audioFile(const QString& path) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    return QStringList{"ogg", "mp3", "wav", "flac", "m4a", "aac", "opus"}.contains(suffix);
}
bool writeFile(const QString& path, const QByteArray& data) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}
QJsonObject primaryFile(const QJsonObject& version, const QString& extension) {
    QJsonObject result;
    for (const auto& value : version.value("files").toArray()) {
        const auto file = value.toObject();
        if (!file.value("filename").toString().endsWith(extension, Qt::CaseInsensitive)) continue;
        if (result.isEmpty() || file.value("primary").toBool()) result = file;
        if (file.value("primary").toBool()) break;
    }
    return result;
}
QString encodedArray(const QString& value) {
    return QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact));
}
}
QUrl Content::versionUrl(const QString& project, const QString& game, const QString& loader) {
    QByteArray url = "https://api.modrinth.com/v2/project/" + QUrl::toPercentEncoding(project) + "/version?";
    url += "game_versions=" + QUrl::toPercentEncoding(encodedArray(game));
    if (!loader.isEmpty()) url += "&loaders=" + QUrl::toPercentEncoding(encodedArray(loader));
    url += "&include_changelog=false";
    return QUrl::fromEncoded(url, QUrl::StrictMode);
}
Content::Content(Catalog* catalog, const QString& cache, QObject* parent) : QObject(parent), catalog(catalog), cache(cache) {}
bool Content::begin(bool isPack) {
    if (active) return false;
    stage = std::make_unique<QTemporaryDir>(QDir(cache).filePath("content-XXXXXX"));
    if (!stage->isValid()) { stage.reset(); emit finished(false, "contentFailed"); return false; }
    active = true; pack = isPack; resourcePack = false; failed = false; running = done = count = 0;
    jobs.clear(); dependencies.clear(); resolved.clear(); paths.clear(); packArchive.clear(); packProfile = {};
    emit progress(0, 0);
    return true;
}
void Content::finish(bool success, const QString& key) {
    active = false;
    stage.reset();
    packArchive.clear(); jobs.clear(); dependencies.clear();
    emit finished(success, key);
}
void Content::installMod(const QString& project, const QString& minecraft, const QString& loaderName, const QString& modsDirectory) {
    if (!begin(false)) return;
    game = minecraft; loader = loaderName.toLower(); destination = modsDirectory;
    if (loader == "vanilla" || loader == "optifine" || loader.isEmpty()) { finish(false, "modLoaderRequired"); return; }
    resolveProject(project);
}
void Content::resolveProject(const QString& project) {
    if (project.isEmpty() || resolved.contains("p:" + project)) { nextDependency(); return; }
    resolved.insert("p:" + project);
    const QUrl url = versionUrl(project, game, loader);
    catalog->get(url, this, [this](const QByteArray& data, int, const QString& error) {
        if (!error.isEmpty()) { finish(false, "contentFailed"); return; }
        QJsonObject selected;
        for (const auto& value : QJsonDocument::fromJson(data).array()) {
            const auto v = value.toObject();
            if (selected.isEmpty()) selected = v;
            if (v.value("version_type").toString() == "release") { selected = v; break; }
        }
        if (selected.isEmpty()) { finish(false, "contentNoVersion"); return; }
        acceptModVersion(selected);
    });
}
void Content::installResourcePack(const QString& project, const QString& minecraft, const QString& directory) {
    if (!begin(false)) return;
    resourcePack = true; game = minecraft; destination = directory;
    if (game.isEmpty()) { finish(false, "contentNoVersion"); return; }
    resolveResourcePack(project);
}
void Content::resolveResourcePack(const QString& project) {
    catalog->get(versionUrl(project, game), this, [this](const QByteArray& data, int, const QString& error) {
        if (!error.isEmpty()) { finish(false, "contentFailed"); return; }
        QJsonObject selected;
        for (const auto& value : QJsonDocument::fromJson(data).array()) {
            const auto version = value.toObject();
            if (selected.isEmpty()) selected = version;
            if (version.value("version_type").toString() == "release") { selected = version; break; }
        }
        const auto file = primaryFile(selected, ".zip");
        const QString name = file.value("filename").toString();
        if (file.isEmpty()) { finish(false, "contentNoVersion"); return; }
        if (name.contains('/') || name.contains('\\') ||
            !addJob("resourcepacks/" + name, file.value("url").toString(),
                    file.value("size").toVariant().toLongLong(), file.value("hashes").toObject())) {
            finish(false, "contentFailed"); return;
        }
        startDownloads();
    });
}
void Content::resolveVersion(const QString& version) {
    if (version.isEmpty() || resolved.contains("v:" + version)) { nextDependency(); return; }
    resolved.insert("v:" + version);
    catalog->get(QUrl("https://api.modrinth.com/v2/version/" + version), this,
        [this](const QByteArray& data, int, const QString& error) {
            const auto v = QJsonDocument::fromJson(data).object();
            if (!error.isEmpty() || v.isEmpty()) { finish(false, "contentFailed"); return; }
            acceptModVersion(v);
        });
}
void Content::acceptModVersion(const QJsonObject& version) {
    const QString project = version.value("project_id").toString(), id = version.value("id").toString();
    if ((!project.isEmpty() && resolved.contains("done:" + project)) || (!id.isEmpty() && resolved.contains("done-v:" + id))) {
        nextDependency(); return;
    }
    if (!project.isEmpty()) { resolved.insert("p:" + project); resolved.insert("done:" + project); }
    if (!id.isEmpty()) { resolved.insert("v:" + id); resolved.insert("done-v:" + id); }
    const auto file = primaryFile(version, ".jar");
    const QString name = file.value("filename").toString();
    if (name.contains('/') || !addJob("mods/" + name, file.value("url").toString(), file.value("size").toVariant().toLongLong(), file.value("hashes").toObject())) {
        finish(false, "contentFailed"); return;
    }
    for (const auto& value : version.value("dependencies").toArray()) {
        const auto dep = value.toObject();
        if (dep.value("dependency_type").toString() == "required")
            dependencies.enqueue({dep.value("project_id").toString(), dep.value("version_id").toString()});
    }
    nextDependency();
}
void Content::nextDependency() {
    while (!dependencies.isEmpty()) {
        const auto dep = dependencies.dequeue();
        if ((!dep.project.isEmpty() && resolved.contains("done:" + dep.project)) ||
            (!dep.version.isEmpty() && resolved.contains("v:" + dep.version))) continue;
        if (!dep.version.isEmpty()) { resolveVersion(dep.version); return; }
        if (!dep.project.isEmpty()) { resolveProject(dep.project); return; }
    }
    startDownloads();
}
void Content::installPack(const QString& project, const QString& title) {
    if (!begin(true)) return;
    packTitle = title;
    resolvePack(project);
}
void Content::resolvePack(const QString& project) {
    QUrl url("https://api.modrinth.com/v2/project/" + project + "/version");
    QUrlQuery query; query.addQueryItem("include_changelog", "false"); url.setQuery(query);
    catalog->get(url, this, [this](const QByteArray& data, int, const QString& error) {
        QJsonObject selected;
        for (const auto& value : QJsonDocument::fromJson(data).array()) {
            const auto v = value.toObject();
            if (selected.isEmpty()) selected = v;
            if (v.value("version_type").toString() == "release") { selected = v; break; }
        }
        const auto file = primaryFile(selected, ".mrpack");
        const QUrl url(file.value("url").toString());
        if (!error.isEmpty()) { finish(false, "contentFailed"); return; }
        if (!url.isValid() || url.scheme() != "https") { finish(false, "contentNoVersion"); return; }
        const auto hashes = file.value("hashes").toObject();
        catalog->get(url, this, [this, hashes](const QByteArray& archive, int, const QString& error) {
            const auto sha512 = QByteArray::fromHex(hashes.value("sha512").toString().toLatin1());
            const auto sha1 = QByteArray::fromHex(hashes.value("sha1").toString().toLatin1());
            if (!error.isEmpty() || (sha512.size() != 64 && sha1.size() != 20) ||
                (sha512.size() == 64 && QCryptographicHash::hash(archive, QCryptographicHash::Sha512) != sha512) ||
                (sha1.size() == 20 && QCryptographicHash::hash(archive, QCryptographicHash::Sha1) != sha1)) {
                finish(false, "contentFailed"); return;
            }
            readPack(archive);
        });
    });
}
bool Content::addJob(const QString& path, const QString& url, qint64 size, const QJsonObject& hashes) {
    const QUrl address(url);
    if (!safePath(path) || audioFile(path) || !address.isValid() || address.scheme() != "https" || paths.contains(path)) return false;
    paths.insert(path);
    const auto sha1 = QByteArray::fromHex(hashes.value("sha1").toString().toLatin1());
    const auto sha512 = QByteArray::fromHex(hashes.value("sha512").toString().toLatin1());
    if (sha1.size() != 20 && sha512.size() != 64) return false;
    jobs.enqueue({path, address, size, sha1, sha512});
    return true;
}
void Content::readPack(const QByteArray& data) {
    packArchive = data;
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, data.constData(), size_t(data.size()), 0)) { finish(false, "packInvalid"); return; }
    const int index = mz_zip_reader_locate_file(&zip, "modrinth.index.json", nullptr, 0);
    mz_zip_archive_file_stat stat{};
    QByteArray json;
    if (index >= 0 && mz_zip_reader_file_stat(&zip, mz_uint(index), &stat) && stat.m_uncomp_size < 8 * 1024 * 1024) {
        json.resize(qsizetype(stat.m_uncomp_size));
        if (!mz_zip_reader_extract_to_mem(&zip, mz_uint(index), json.data(), size_t(json.size()), 0)) json.clear();
    }
    mz_zip_reader_end(&zip);
    const auto manifest = QJsonDocument::fromJson(json).object();
    if (manifest.value("formatVersion").toInt() != 1 || manifest.value("game").toString() != "minecraft") {
        finish(false, "packInvalid"); return;
    }
    const auto deps = manifest.value("dependencies").toObject();
    game = deps.value("minecraft").toString();
    QString kind = "Vanilla", version;
    if (deps.contains("fabric-loader")) { kind = "Fabric"; version = deps.value("fabric-loader").toString(); }
    else if (deps.contains("neoforge")) { kind = "NeoForge"; version = deps.value("neoforge").toString(); }
    else if (deps.contains("forge")) { kind = "Forge"; version = deps.value("forge").toString(); }
    else if (deps.contains("quilt-loader")) { finish(false, "packLoaderUnsupported"); return; }
    if (game.isEmpty()) { finish(false, "packInvalid"); return; }
    if (kind == "Forge" && !version.startsWith(game + "-")) version = game + "-" + version;
    packProfile = {{"name", manifest.value("name").toString(packTitle)}, {"minecraft", game},
                   {"loader", kind}, {"loaderVersion", version}};
    for (const auto& value : manifest.value("files").toArray()) {
        const auto file = value.toObject();
        if (file.value("env").toObject().value("client").toString() == "unsupported") continue;
        const QString path = file.value("path").toString();
        if (audioFile(path)) continue;
        const auto urls = file.value("downloads").toArray();
        if (urls.isEmpty() || !addJob(path, urls.first().toString(), file.value("fileSize").toVariant().toLongLong(), file.value("hashes").toObject())) {
            finish(false, "packInvalid"); return;
        }
    }
    startDownloads();
}
void Content::startDownloads() {
    count = jobs.size(); done = 0;
    emit progress(done, count);
    pump();
}
void Content::pump() {
    while (!failed && running < 4 && !jobs.isEmpty()) {
        const auto job = jobs.dequeue();
        ++running;
        catalog->get(job.url, this, [this, job](const QByteArray& data, int, const QString& error) {
            --running;
            if (!error.isEmpty() || data.isEmpty() || (job.size > 0 && data.size() != job.size) ||
                (job.sha1.size() == 20 && QCryptographicHash::hash(data, QCryptographicHash::Sha1) != job.sha1) ||
                (job.sha512.size() == 64 && QCryptographicHash::hash(data, QCryptographicHash::Sha512) != job.sha512) ||
                !writeFile(QDir(stage->path()).filePath(job.path), data)) failed = true;
            ++done;
            emit progress(done, count);
            pump();
        });
    }
    if (running == 0 && (failed || jobs.isEmpty())) {
        if (failed) finish(false, "contentFailed");
        else completeFiles();
    }
}
void Content::completeFiles() {
    if (pack) {
        mz_zip_archive zip{};
        if (!mz_zip_reader_init_mem(&zip, packArchive.constData(), size_t(packArchive.size()), 0)) {
            finish(false, "packInvalid"); return;
        }
        bool ok = true;
        for (const QString& prefix : {QString("overrides/"), QString("client-overrides/")}) {
            for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); ++i) {
                mz_zip_archive_file_stat stat{};
                if (!mz_zip_reader_file_stat(&zip, i, &stat) || stat.m_is_directory) continue;
                const QString name = QString::fromUtf8(stat.m_filename);
                if (!name.startsWith(prefix)) continue;
                const QString path = name.mid(prefix.size());
                if (audioFile(path)) continue;
                if (!safePath(path) || stat.m_uncomp_size > 128 * 1024 * 1024) { ok = false; break; }
                QByteArray bytes(qsizetype(stat.m_uncomp_size), Qt::Uninitialized);
                if (!mz_zip_reader_extract_to_mem(&zip, i, bytes.data(), size_t(bytes.size()), 0) ||
                    !writeFile(QDir(stage->path()).filePath(path), bytes)) { ok = false; break; }
            }
            if (!ok) break;
        }
        mz_zip_reader_end(&zip);
        if (!ok) { finish(false, "packInvalid"); return; }
        emit packReady(packProfile, stage->path());
        finish(true, "packInstalled");
        return;
    }
    const QString mods = destination;
    if (!QDir().mkpath(mods)) { finish(false, "contentFailed"); return; }
    for (const auto& path : paths) {
        const QString from = QDir(stage->path()).filePath(path);
        QString target = QDir(mods).filePath(QFileInfo(path).fileName());
        if (QFileInfo::exists(target) && resourcePack) {
            const QFileInfo original(target);
            int suffix = 2;
            while (QFileInfo::exists(target))
                target = QDir(mods).filePath(original.completeBaseName() + QString(" (%1).").arg(suffix++) + original.suffix());
        } else if (QFileInfo::exists(target)) continue;
        if (!QFile::copy(from, target)) { finish(false, "contentFailed"); return; }
    }
    finish(true, resourcePack ? "resourcePackInstalled" : "modInstalled");
}
