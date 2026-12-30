#pragma once
#include <QObject>
#include <QJsonObject>

class Catalog;

class Updater : public QObject {
    Q_OBJECT
public:
    enum State { Idle, Checking, Current, Available, Downloading, Failed };
    explicit Updater(Catalog* catalog, const QString& cacheDirectory, QObject* parent = nullptr);
    State state() const { return currentState; }
    QString version() const { return releaseTag; }
    QString statusKey() const { return messageKey; }
    int progress() const { return percent; }
    void check(const QString& githubCli);
    void download();
    static bool isNewer(const QString& tag, const QString& installed);
signals:
    void changed();
    void progressChanged(int percent);
    void installerReady(const QString& path);
private:
    Catalog* catalog;
    QString cache, cli, releaseTag, assetName, assetUrl;
    QString messageKey = "updateIdle";
    State currentState = Idle;
    bool viaCli = false;
    int percent = 0;
    void setState(State state, const QString& key);
    void acceptRelease(const QJsonObject& release, bool privateRelease);
    void checkWithCli();
    void setProgress(int value);
};
