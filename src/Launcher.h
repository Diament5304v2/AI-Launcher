#pragma once

#include <QJsonObject>
#include <QMainWindow>
#include <QVector>
#include <QStringList>

class QVBoxLayout;
class QWidget;

struct Instance {
    QString id, name, minecraft, loader, loaderVersion, javaPath;
    int ramMb = 2048;
};

class LauncherStore {
public:
    explicit LauncherStore(const QString& dataRoot = {});
    QString root() const { return rootPath; }
    QString language() const { return locale; }
    const QVector<Instance>& instances() const { return profiles; }
    bool setLanguage(const QString& language, QString& error);
    bool saveInstance(Instance instance, QString& error);
    bool removeInstance(const QString& id, QString& error);
    QString instancePath(const QString& id) const;
    QString loadError() const { return startupError; }
private:
    QString rootPath, locale = "en", startupError;
    QVector<Instance> profiles;
    bool configReadable = true, profilesReadable = true;
    bool writeConfig(QString& error) const;
    bool writeProfiles(const QVector<Instance>& items, QString& error) const;
};

class Translator {
public:
    void setLanguage(const QString& language);
    QString get(const QString& key) const;
private:
    QJsonObject strings;
};

class LauncherWindow : public QMainWindow {
public:
    explicit LauncherWindow(QWidget* parent = nullptr, const QString& dataRoot = {});
private:
    LauncherStore store;
    Translator trn;
    QString page = "instances";
    QVector<QPair<QString, QString>> logs;
    QVBoxLayout* body = nullptr;
    void rebuild();
    void navigate(const QString& destination);
    void showInstances();
    void showMods();
    void showAccounts();
    void showLogs();
    void showSettings();
    void editInstance(const Instance* existing = nullptr);
    void removeInstance(const Instance& instance);
    void notifyError(const QString& detail);
    void addLog(const QString& key, const QString& value = {});
    QString t(const QString& key) const { return trn.get(key); }
    void heading(const QString& title, const QString& subtitle);
    QWidget* panel();
};
