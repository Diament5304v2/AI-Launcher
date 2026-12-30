#pragma once

#include <QObject>
#include <QByteArray>
#include <QJsonObject>
#include <QStringList>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QUrl;

class Catalog : public QObject {
public:
    using Reply = std::function<void(const QByteArray&, int, const QString&)>;
    explicit Catalog(const QString& cacheDirectory, QObject* parent = nullptr);
    QNetworkReply* get(const QUrl& url, QObject* context, Reply callback, bool cache = false);
    QNetworkReply* post(const QUrl& url, const QJsonObject& body, QObject* context, Reply callback);
    static QStringList minecraftVersions(const QByteArray& data);
    static QStringList loaderVersions(const QString& loader, const QString& minecraft, const QByteArray& data);
    static QStringList loaderUrls(const QString& loader, const QString& minecraft);
    static QString modFileId(const QString& path);
    static QUrl searchUrl(const QString& term, const QString& type, const QString& minecraft,
                          const QString& loader, const QString& sort, int offset);
private:
    QNetworkAccessManager* manager;
    QNetworkReply* send(const QUrl& url, const QByteArray* payload, QObject* context, Reply callback, bool cache);
};
