#include "Game.h"
#include "Launcher.h"
#include "OptiFineInstaller.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QImage>
#include <QMap>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUuid>
#include <miniz.h>

namespace {
QJsonObject readJson(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}
bool simpleName(const QString& value) {
    return !value.isEmpty() && value != "." && value != ".." && !value.contains('/') && !value.contains('\\');
}
QString osName() {
#ifdef Q_OS_WIN
    return "windows";
#elif defined(Q_OS_MACOS)
    return "osx";
#else
    return "linux";
#endif
}
bool ruleMatches(const QJsonObject& rule) {
    const auto os = rule.value("os").toObject();
    if (os.contains("name") && os.value("name").toString() != osName()) return false;
    if (os.contains("arch")) {
        // Mojang calls 32-bit Intel "x86"; an unanchored match would also accept "x86_64".
        QString arch = QSysInfo::currentCpuArchitecture();
        if (arch == "i386") arch = "x86";
        if (!QRegularExpression(QRegularExpression::anchoredPattern(os.value("arch").toString())).match(arch).hasMatch()) return false;
    }
    if (os.contains("version") && !QRegularExpression(os.value("version").toString()).match(QSysInfo::kernelVersion()).hasMatch()) return false;
    const auto features = rule.value("features").toObject();
    for (auto it = features.begin(); it != features.end(); ++it) if (it.value().toBool()) return false;
    return true;
}
bool allowed(const QJsonObject& object) {
    if (!object.contains("rules")) return true;
    bool result = false;
    for (const auto& value : object.value("rules").toArray()) {
        const auto rule = value.toObject();
        if (ruleMatches(rule)) result = rule.value("action").toString() == "allow";
    }
    return result;
}
QString versionJson(const QString& root, const QString& id) {
    return QDir(root).filePath("versions/" + id + "/" + id + ".json");
}
QString localFile(const QString& source, const QString& overlay, const QString& relative) {
    if (!overlay.isEmpty()) {
        const QString candidate = QDir(overlay).filePath(relative);
        if (QFileInfo::exists(candidate)) return candidate;
    }
    return QDir(source).filePath(relative);
}
QString mavenPath(const QString& coordinate) {
    const auto parts = coordinate.split(':');
    if (parts.size() < 3 || parts.size() > 4) return {};
    const auto versionParts = parts[2].split('@');
    const QString version = versionParts[0];
    QString group = parts[0];
    group.replace('.', '/');
    QString classifier = parts.size() == 4 ? "-" + parts[3] : QString();
    QString extension = "jar";
    if (parts.size() == 4 && parts[3].contains('@')) {
        const auto c = parts[3].split('@');
        classifier = "-" + c[0];
        extension = c.value(1, "jar");
    } else if (versionParts.size() > 1) extension = versionParts[1];
    return group + "/" + parts[1] + "/" + version + "/" + parts[1] + "-" + version + classifier + "." + extension;
}
bool relativePath(const QString& path) {
    return !path.isEmpty() && !QDir::isAbsolutePath(path) && !path.contains("..") && !path.contains(':') && !path.contains('\\');
}
bool extractNatives(const QString& archive, const QString& destination) {
    QFile file(archive);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QByteArray bytes = file.readAll();
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0)) return false;
    bool ok = true;
    for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&zip, i, &stat) || stat.m_is_directory) continue;
        const QString name = QString::fromUtf8(stat.m_filename);
        const QString base = QFileInfo(name).fileName();
        if (name.startsWith("META-INF/", Qt::CaseInsensitive) || !simpleName(base) ||
            !(base.endsWith(".dll", Qt::CaseInsensitive) || base.endsWith(".so", Qt::CaseInsensitive) ||
              base.contains(".so.", Qt::CaseInsensitive) || base.endsWith(".dylib", Qt::CaseInsensitive) ||
              base.endsWith(".jnilib", Qt::CaseInsensitive))) continue;
        if (stat.m_uncomp_size > 128 * 1024 * 1024) { ok = false; break; }
        QByteArray data(qsizetype(stat.m_uncomp_size), Qt::Uninitialized);
        if (!mz_zip_reader_extract_to_mem(&zip, i, data.data(), size_t(data.size()), 0)) { ok = false; break; }
        QSaveFile out(QDir(destination).filePath(base));
        if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) { ok = false; break; }
    }
    mz_zip_reader_end(&zip);
    return ok;
}
bool matchesLoader(const QJsonObject& profile, const Instance& instance) {
    if (profile.value("inheritsFrom").toString() != instance.minecraft) return false;
    const QString json = QString::fromUtf8(QJsonDocument(profile).toJson(QJsonDocument::Compact));
    const QString id = profile.value("id").toString();
    const bool type = instance.loader == "Fabric" ? json.contains("net.fabricmc:fabric-loader:") :
        instance.loader == "NeoForge" ? json.contains("net.neoforged:neoforge:") :
        instance.loader == "Forge" ? json.contains("net.minecraftforge:forge:") : false;
    return type && !id.isEmpty() && (instance.loaderVersion.isEmpty() || json.contains(instance.loaderVersion));
}
QString findProfile(const Instance& instance, const QString& root) {
    if (instance.loader == "Vanilla") return instance.minecraft;
    const QDir versions(QDir(root).filePath("versions"));
    for (const auto& dir : versions.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        const QString id = dir.fileName();
        if (matchesLoader(readJson(versionJson(root, id)), instance)) return id;
    }
    return {};
}
void appendArguments(QStringList& target, const QJsonArray& args) {
    for (const auto& value : args) {
        if (value.isString()) { target.append(value.toString()); continue; }
        const auto obj = value.toObject();
        if (!allowed(obj)) continue;
        const auto arg = obj.value("value");
        if (arg.isString()) target.append(arg.toString());
        else for (const auto& v : arg.toArray()) target.append(v.toString());
    }
}
int javaMajor(const QString& program) {
    QProcess process;
    process.start(program, {"-version"});
    if (!process.waitForStarted(10000) || !process.waitForFinished(10000)) return 0;
    const QString output = QString::fromLocal8Bit(process.readAllStandardError() + process.readAllStandardOutput());
    const auto match = QRegularExpression("version\\s+\"(?:1\\.)?(\\d+)").match(output);
    return match.hasMatch() ? match.captured(1).toInt() : 0;
}
QString javaName() {
#ifdef Q_OS_WIN
    return "java.exe";
#else
    return "java";
#endif
}
void addJavaHome(QVector<JavaRuntime>& result, const QString& home) {
    const QFileInfo program(QDir(home).filePath("bin/" + javaName()));
    if (!program.isFile() || !program.isExecutable()) return;
    // The "release" file avoids starting a JVM for every installed runtime.
    int major = 0;
    QFile release(QDir(home).filePath("release"));
    if (release.open(QIODevice::ReadOnly)) {
        const auto match = QRegularExpression("JAVA_VERSION=\"(?:1\\.)?(\\d+)").match(QString::fromUtf8(release.readAll()));
        if (match.hasMatch()) major = match.captured(1).toInt();
    }
    if (major == 0) major = javaMajor(program.absoluteFilePath());
    if (major > 0) result.append({program.absoluteFilePath(), major});
}
void addJavaHomes(QVector<JavaRuntime>& result, const QString& root) {
    for (const auto& entry : QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
#ifdef Q_OS_MACOS
        addJavaHome(result, entry.absoluteFilePath() + "/Contents/Home");
#endif
        addJavaHome(result, entry.absoluteFilePath());
    }
}
QString findJava(const Instance& instance, const QString& source, const QString& component, int required) {
    if (!instance.javaPath.isEmpty()) {
        if (instance.javaPath.contains('/') || instance.javaPath.contains('\\')) return instance.javaPath;
        const QString onPath = QStandardPaths::findExecutable(instance.javaPath);
        return onPath.isEmpty() ? instance.javaPath : onPath;
    }
    if (!component.isEmpty()) {
        QDirIterator iter(QDir(source).filePath("runtime"), {javaName()}, QDir::Files, QDirIterator::Subdirectories);
        while (iter.hasNext()) {
            const QString path = iter.next();
            if (path.contains("/" + component + "/", Qt::CaseInsensitive) && QFileInfo(path).isExecutable()) return path;
        }
    }
    const QString selected = Game::selectJava(Game::javaRuntimes(), required);
    // Falling back to PATH keeps the more helpful "Java is too old" message.
    return selected.isEmpty() ? QStandardPaths::findExecutable("java") : selected;
}
}

QVector<JavaRuntime> Game::javaRuntimes() {
    QVector<JavaRuntime> result;
    // Runtimes shipped inside the AppImage come first.
    addJavaHomes(result, QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../lib/ai-launcher/jre"));
    const QString home = qEnvironmentVariable("JAVA_HOME");
    if (!home.isEmpty()) addJavaHome(result, home);
#ifdef Q_OS_WIN
    const QString programs = qEnvironmentVariable("ProgramFiles");
    if (!programs.isEmpty())
        for (const char* vendor : {"Java", "Eclipse Adoptium", "Microsoft", "Zulu", "BellSoft"})
            addJavaHomes(result, QDir(programs).filePath(vendor));
#elif defined(Q_OS_MACOS)
    addJavaHomes(result, "/Library/Java/JavaVirtualMachines");
#else
    addJavaHomes(result, "/usr/lib/jvm");
#endif
    const QString onPath = QStandardPaths::findExecutable("java");
    if (!onPath.isEmpty()) {
        const int major = javaMajor(onPath);
        if (major > 0) result.append({onPath, major});
    }
    return result;
}
QString Game::selectJava(const QVector<JavaRuntime>& runtimes, int required) {
    const JavaRuntime* best = nullptr;
    for (const auto& runtime : runtimes) {
        if (runtime.major < required) continue;
        if (!best || runtime.major < best->major) best = &runtime;
    }
    return best ? best->path : QString();
}
QString Game::defaultMinecraftDirectory() {
#ifdef Q_OS_WIN
    const QString roaming = qEnvironmentVariable("APPDATA");
    return QDir(roaming.isEmpty() ? QDir::homePath() : roaming).filePath(".minecraft");
#elif defined(Q_OS_MACOS)
    return QDir::home().filePath("Library/Application Support/minecraft");
#else
    return QDir::home().filePath(".minecraft");
#endif
}
QString Game::javaExecutable(const Instance& instance, const QString& source) {
    const auto version = readJson(versionJson(source, instance.minecraft));
    const auto java = version.value("javaVersion").toObject();
    return findJava(instance, source, java.value("component").toString(), java.value("majorVersion").toInt(8));
}
QString Game::offlineUuid(const QString& username) {
    QByteArray bytes = QCryptographicHash::hash(("OfflinePlayer:" + username).toUtf8(), QCryptographicHash::Md5);
    bytes[6] = char((quint8(bytes[6]) & 0x0f) | 0x30);
    bytes[8] = char((quint8(bytes[8]) & 0x3f) | 0x80);
    return QUuid::fromRfc4122(bytes).toString(QUuid::Id128);
}
QString Game::createSkinPack(const QString& source, const QString& minecraft,
                             const QString& skinPath, const QString& instanceDirectory) {
    if (!simpleName(minecraft)) return "skinPackVersion";
    const QImage skin(skinPath);
    if (skin.size() != QSize(64, 64)) return "skinPackSize";
    QFile jar(QDir(source).filePath("versions/" + minecraft + "/" + minecraft + ".jar"));
    if (!jar.open(QIODevice::ReadOnly)) return "skinPackVersion";
    const QByteArray bytes = jar.readAll();
    mz_zip_archive reader{};
    if (!mz_zip_reader_init_mem(&reader, bytes.constData(), size_t(bytes.size()), 0)) return "skinPackVersion";
    QByteArray metadata;
    const int index = mz_zip_reader_locate_file(&reader, "version.json", nullptr, 0);
    mz_zip_archive_file_stat stat{};
    if (index >= 0 && mz_zip_reader_file_stat(&reader, mz_uint(index), &stat) && stat.m_uncomp_size < 1024 * 1024) {
        metadata.resize(qsizetype(stat.m_uncomp_size));
        if (!mz_zip_reader_extract_to_mem(&reader, mz_uint(index), metadata.data(), size_t(metadata.size()), 0)) metadata.clear();
    }
    const auto format = QJsonDocument::fromJson(metadata).object().value("pack_version").toObject();
    const int major = format.value("resource_major").toInt();
    const int minor = format.value("resource_minor").toInt();
    QStringList textures;
    for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&reader); ++i) {
        mz_zip_archive_file_stat entry{};
        if (!mz_zip_reader_file_stat(&reader, i, &entry) || entry.m_is_directory) continue;
        const QString name = QString::fromUtf8(entry.m_filename);
        if (QRegularExpression("^assets/minecraft/textures/entity/player/(wide|slim)/[a-z_]+\\.png$").match(name).hasMatch())
            textures.append(name);
    }
    mz_zip_reader_end(&reader);
    if (major < 65 || textures.isEmpty()) return "skinPackVersion";
    const QJsonArray version{major, minor};
    const QJsonObject pack{{"description", "AI Launcher local skin"}, {"min_format", version}, {"max_format", version}};
    const QByteArray meta = QJsonDocument(QJsonObject{{"pack", pack}}).toJson();
    QFile image(skinPath);
    if (!image.open(QIODevice::ReadOnly)) return "skinInvalid";
    const QByteArray png = image.readAll();
    mz_zip_archive writer{};
    if (!mz_zip_writer_init_heap(&writer, 0, 0)) return "skinPackFailed";
    bool ok = mz_zip_writer_add_mem(&writer, "pack.mcmeta", meta.constData(), size_t(meta.size()), MZ_DEFAULT_COMPRESSION);
    for (const auto& texture : textures) {
        const auto name = texture.toUtf8();
        if (!mz_zip_writer_add_mem(&writer, name.constData(), png.constData(), size_t(png.size()), MZ_DEFAULT_COMPRESSION)) ok = false;
    }
    void* buffer = nullptr;
    size_t size = 0;
    if (ok) ok = mz_zip_writer_finalize_heap_archive(&writer, &buffer, &size);
    mz_zip_writer_end(&writer);
    if (!ok) { if (buffer) mz_free(buffer); return "skinPackFailed"; }
    const QString folder = QDir(instanceDirectory).filePath("resourcepacks");
    const QString output = QDir(folder).filePath("AI-Launcher-Skin.zip");
    QSaveFile file(output);
    ok = QDir().mkpath(folder) && file.open(QIODevice::WriteOnly) &&
         file.write(static_cast<const char*>(buffer), qint64(size)) == qint64(size) && file.commit();
    mz_free(buffer);
    return ok ? QString() : QString("skinPackFailed");
}
GamePlan Game::prepare(const Instance& instance, const QString& source, const QString& gameDir,
                       const QString& username, const QString& nativesDir, bool checkJava) {
    GamePlan plan;
    plan.workingDirectory = gameDir;
    if (!simpleName(instance.minecraft)) { plan.error = "gameProfileMissing"; return plan; }
    const QString overlay = instance.loader == "OptiFine"
        ? OptiFineInstaller::runtimeDirectory(gameDir, instance.minecraft, instance.loaderVersion) : QString();
    const QString profileId = instance.loader == "OptiFine"
        ? OptiFineInstaller::profileId(overlay, instance.minecraft, instance.loaderVersion) : findProfile(instance, source);
    if (!simpleName(profileId)) { plan.error = "gameProfileMissing"; plan.detail = instance.minecraft; return plan; }
    QVector<QJsonObject> chain;
    QSet<QString> seen;
    QString id = profileId;
    while (!id.isEmpty()) {
        if (!simpleName(id) || seen.contains(id) || chain.size() >= 12) { plan.error = "gameProfileInvalid"; return plan; }
        seen.insert(id);
        auto obj = overlay.isEmpty() ? QJsonObject() : readJson(versionJson(overlay, id));
        if (obj.isEmpty()) obj = readJson(versionJson(source, id));
        if (obj.isEmpty()) { plan.error = "gameProfileMissing"; plan.detail = id; return plan; }
        chain.prepend(obj);
        id = obj.value("inheritsFrom").toString();
    }
    QJsonObject merged;
    QJsonArray libraries;
    QStringList jvm, game;
    for (const auto& obj : chain) {
        for (auto it = obj.begin(); it != obj.end(); ++it)
            if (it.key() != "libraries" && it.key() != "arguments") merged.insert(it.key(), it.value());
        for (const auto& lib : obj.value("libraries").toArray()) libraries.append(lib);
        const auto args = obj.value("arguments").toObject();
        appendArguments(jvm, args.value("jvm").toArray());
        appendArguments(game, args.value("game").toArray());
    }
    const QString mainClass = merged.value("mainClass").toString();
    if (mainClass.isEmpty()) { plan.error = "gameProfileInvalid"; return plan; }
    const QString baseId = chain.first().value("id").toString(instance.minecraft);
    const QString jarId = merged.value("jar").toString(baseId);
    if (!simpleName(jarId)) { plan.error = "gameProfileInvalid"; return plan; }
    const QString jar = localFile(source, overlay, "versions/" + jarId + "/" + jarId + ".jar");
    if (!QFileInfo::exists(jar)) { plan.error = "gameFilesMissing"; plan.detail = jar; return plan; }
    const QString assets = QDir(source).filePath("assets");
    const QString assetIndex = merged.value("assetIndex").toObject().value("id").toString(merged.value("assets").toString());
    if (!assetIndex.isEmpty() && (!simpleName(assetIndex) || !QFileInfo::exists(QDir(assets).filePath("indexes/" + assetIndex + ".json")))) {
        plan.error = "gameFilesMissing"; plan.detail = assetIndex; return plan;
    }
    QStringList classpath;
    QMap<QString, QString> artifacts;
    QStringList order, nativeArchives;
    for (const auto& value : libraries) {
        const auto lib = value.toObject();
        if (!allowed(lib)) continue;
        const QString coordinate = lib.value("name").toString();
        const auto downloads = lib.value("downloads").toObject();
        const auto artifact = downloads.value("artifact").toObject();
        QString path = artifact.value("path").toString();
        if (path.isEmpty() && !coordinate.isEmpty()) path = mavenPath(coordinate);
        if (!path.isEmpty()) {
            if (!relativePath(path)) { plan.error = "gameProfileInvalid"; return plan; }
            const QString full = localFile(source, overlay, "libraries/" + path);
            if (!QFileInfo::exists(full)) { plan.error = "gameFilesMissing"; plan.detail = full; return plan; }
            const auto parts = coordinate.split(':');
            const QString key = parts.size() >= 3 ? parts[0] + ":" + parts[1] + (parts.size() > 3 ? ":" + parts[3] : "") : path;
            if (!artifacts.contains(key)) order.append(key);
            artifacts.insert(key, full);
            if (coordinate.contains("natives-", Qt::CaseInsensitive) || path.contains("-natives-")) nativeArchives.append(full);
        }
        const QString classifier = lib.value("natives").toObject().value(osName()).toString()
            .replace("${arch}", QSysInfo::WordSize == 64 ? "64" : "32");
        if (!classifier.isEmpty()) {
            const QString nativePath = downloads.value("classifiers").toObject().value(classifier).toObject().value("path").toString();
            if (!relativePath(nativePath)) { plan.error = "gameProfileInvalid"; return plan; }
            const QString full = localFile(source, overlay, "libraries/" + nativePath);
            if (!QFileInfo::exists(full)) { plan.error = "gameFilesMissing"; plan.detail = full; return plan; }
            nativeArchives.append(full);
        }
    }
    for (const auto& key : order) classpath.append(artifacts.value(key));
    classpath.append(jar);
    nativeArchives.removeDuplicates();
    for (const auto& archive : nativeArchives) {
        if (!extractNatives(archive, nativesDir)) { plan.error = "nativeExtractFailed"; plan.detail = archive; return plan; }
    }
    const auto javaVersion = merged.value("javaVersion").toObject();
    const int requiredJava = javaVersion.value("majorVersion").toInt(8);
    plan.java = findJava(instance, source, javaVersion.value("component").toString(), requiredJava);
    if (plan.java.isEmpty() || !QFileInfo::exists(plan.java)) { plan.error = "javaMissing"; plan.detail = QString::number(requiredJava); return plan; }
    if (checkJava && javaMajor(plan.java) < requiredJava) { plan.error = "javaWrong"; plan.detail = QString::number(requiredJava); return plan; }
    if (game.isEmpty()) game = QProcess::splitCommand(merged.value("minecraftArguments").toString());
    const QString cp = classpath.join(QDir::listSeparator());
    const QMap<QString, QString> variables = {
        {"natives_directory", nativesDir}, {"launcher_name", "AI Launcher"}, {"launcher_version", APP_VERSION},
        {"classpath", cp}, {"classpath_separator", QString(QDir::listSeparator())},
        {"library_directory", QDir(source).filePath("libraries")}, {"version_name", profileId},
        {"game_directory", gameDir}, {"assets_root", assets}, {"assets_index_name", assetIndex},
        {"game_assets", QDir(assets).filePath("virtual/" + assetIndex)}, {"auth_player_name", username},
        {"auth_uuid", offlineUuid(username)}, {"auth_access_token", "0"}, {"auth_session", "token:0:" + offlineUuid(username)},
        {"user_type", "legacy"}, {"user_properties", "{}"}, {"version_type", merged.value("type").toString("release")},
        {"clientid", ""}, {"auth_xuid", ""}, {"resolution_width", "854"}, {"resolution_height", "480"}
    };
    auto expand = [&](QStringList& list) {
        for (auto& arg : list) {
            for (auto it = variables.begin(); it != variables.end(); ++it) arg.replace("${" + it.key() + "}", it.value());
            if (arg.contains("${")) return false;
        }
        return true;
    };
    if (!expand(jvm) || !expand(game)) { plan.error = "gameProfileInvalid"; return plan; }
    if (!jvm.contains("-cp") && !jvm.contains("-classpath")) jvm << "-cp" << cp;
    bool nativeOption = false;
    for (const auto& arg : jvm) if (arg.startsWith("-Djava.library.path=")) nativeOption = true;
    if (!nativeOption) jvm.prepend("-Djava.library.path=" + nativesDir);
    plan.arguments << QString("-Xmx%1M").arg(instance.ramMb) << jvm << mainClass << game;
    return plan;
}
