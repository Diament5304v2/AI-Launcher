#pragma once
#include <QObject>
#include <QByteArray>
#include <QJsonObject>
#include <QQueue>
#include <QSet>
#include <memory>
#include <QTemporaryDir>
#include <QUrl>

class Catalog;

class Content : public QObject {
    Q_OBJECT
public:
    explicit Content(Catalog* catalog, const QString& cache, QObject* parent = nullptr);
    bool busy() const { return active; }
    int completed() const { return done; }
    int total() const { return count; }
    void installMod(const QString& project, const QString& minecraft, const QString& loader, const QString& modsDirectory);
    void installPack(const QString& project, const QString& title);
    void installResourcePack(const QString& project, const QString& minecraft, const QString& directory);
    static QUrl versionUrl(const QString& project, const QString& minecraft, const QString& loader = {});
signals:
    void progress(int completed, int total);
    void packReady(const QJsonObject& profile, const QString& directory);
    void finished(bool success, const QString& messageKey);
private:
    struct Job { QString path; QUrl url; qint64 size = 0; QByteArray sha1, sha512; };
    struct Dependency { QString project, version; };
    Catalog* catalog;
    QString cache, game, loader, destination, packTitle;
    bool active = false, pack = false, resourcePack = false, failed = false;
    int running = 0, done = 0, count = 0;
    QQueue<Job> jobs;
    QQueue<Dependency> dependencies;
    QSet<QString> resolved, paths;
    QByteArray packArchive;
    QJsonObject packProfile;
    std::unique_ptr<QTemporaryDir> stage;
    bool begin(bool isPack);
    void finish(bool success, const QString& key);
    void resolveProject(const QString& project);
    void resolveVersion(const QString& version);
    void acceptModVersion(const QJsonObject& version);
    void nextDependency();
    void resolvePack(const QString& project);
    void resolveResourcePack(const QString& project);
    void readPack(const QByteArray& data);
    bool addJob(const QString& path, const QString& url, qint64 size, const QJsonObject& hashes);
    void startDownloads();
    void pump();
    void completeFiles();
};
