#pragma once

#include <QJsonObject>
#include <QMainWindow>
#include <QHash>
#include <QJsonArray>
#include <QSet>
#include <QVector>
#include <QStringList>
#include <QTemporaryDir>
#include <QPointer>
#include <memory>

class QVBoxLayout;
class QWidget;
class Catalog;
class Updater;
class Content;
class QProcess;
class QCloseEvent;
class QTimer;

struct Instance {
    QString id, name, minecraft, loader, loaderVersion, javaPath;
    int ramMb = 2048;
};

class LauncherStore {
public:
    explicit LauncherStore(const QString& dataRoot = {});
    QString root() const { return rootPath; }
    QString language() const { return locale; }
    QStringList offlineAccounts() const { return accounts; }
    QString activeAccount() const { return active; }
    QString minecraftDirectory() const { return minecraftRoot; }
    QString githubCli() const { return ghPath; }
    bool setPaths(const QString& minecraft, const QString& github, QString& error);
    bool setAccounts(const QStringList& names, const QString& selected, QString& error);
    const QVector<Instance>& instances() const { return profiles; }
    bool setLanguage(const QString& language, QString& error);
    bool saveInstance(Instance instance, QString& error);
    bool removeInstance(const QString& id, QString& error);
    QString instancePath(const QString& id) const;
    QString loadError() const { return startupError; }
private:
    QString rootPath, locale = "en", startupError;
    QStringList accounts;
    QString active;
    QString minecraftRoot, ghPath;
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
protected:
    void closeEvent(QCloseEvent* event) override;
private:
    LauncherStore store;
    Catalog* catalog;
    Updater* updater;
    Content* content;
    QProcess* gameProcess = nullptr;
    std::unique_ptr<QTemporaryDir> gameNatives;
    bool gamePreparing = false;
    Translator trn;
    QString page = "instances";
    QString builtPage;
    QVector<QPair<QString, QString>> logs;
    QVBoxLayout* body = nullptr;
    QString modInstance, downloading;
    QStringList updateQueue;
    int modGeneration = 0, downloadPercent = 0;
    bool checkingMods = false;
    QHash<QString, QJsonObject> modUpdates;
    QSet<QString> checkedMods;
    bool browserOpen = false, browserLoading = false, packSaved = false;
    bool browserCompatible = true;
    QTimer* browserTimer = nullptr;
    QPointer<QWidget> browserResultsWidget;
    QString browserQuery, browserType = "mod", browserSort = "relevance", browserError;
    int browserOffset = 0, browserTotal = 0, browserGeneration = 0;
    QJsonArray browserHits;
    void rebuild();
    void navigate(const QString& destination);
    void showInstances();
    void showMods();
    void showBrowser();
    void showResourcePacks();
    void deleteResourcePack(QString path);
    void renderBrowserResults();
    void searchBrowser();
    void installBrowserProject(const QJsonObject& project);
    void installOptiFine();
    void setAccountSkin();
    void installSkinPack();
    void showAccounts();
    void showLogs();
    void showSettings();
    void refreshUpdaterWidgets();
    void playGame(Instance instance);
    void finishGame(QProcess* process);
    void resetModChecks();
    void importMods();
    void toggleMod(const QString& path);
    void deleteMod(QString path);
    void checkMods();
    void updateMod(const QString& path);
    void startNextUpdate();
    QString modsDirectory() const;
    void editInstance(const Instance* existing = nullptr);
    void removeInstance(Instance instance);
    void notifyError(const QString& detail);
    void installDownloadedUpdate(const QString& path);
    bool confirm(const QString& title, const QString& question);
    void addLog(const QString& key, const QString& value = {});
    QString t(const QString& key) const { return trn.get(key); }
    void heading(const QString& title, const QString& subtitle);
    QWidget* panel();
};
