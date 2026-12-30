#pragma once

#include <QObject>
#include <QTemporaryDir>
#include <QUrl>
#include <memory>

class Catalog;
struct Instance;

class OptiFineInstaller : public QObject {
    Q_OBJECT
public:
    explicit OptiFineInstaller(Catalog* catalog, const QString& cache, QObject* parent = nullptr);
    void install(const Instance& instance, const QString& source, const QString& instanceDirectory);
    static QString runtimeDirectory(const QString& instanceDirectory, const QString& minecraft, const QString& edition);
    static QString profileId(const QString& runtime, const QString& minecraft, const QString& edition);
    static QUrl mirrorDownload(const QByteArray& page, const QString& filename);
    static QString installerFilename(const QString& minecraft, const QString& edition);
signals:
    void progress(int percent);
    void finished(bool success, const QString& messageKey, const QString& detail);
private:
    Catalog* catalog;
    QString cache, source, destination, game, edition, java;
    std::unique_ptr<QTemporaryDir> stage;
    void download(const QUrl& url);
    void runInstaller(const QByteArray& data);
    void finish(bool success, const QString& key = {}, const QString& detail = {});
};
