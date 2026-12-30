#pragma once

#include <QObject>
#include <QByteArray>
#include <QCache>
#include <QHash>
#include <QImage>
#include <QJsonObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

class Catalog : public QObject {
public:
    using Reply = std::function<void(const QByteArray&, int, const QString&)>;
    using ImageReply = std::function<void(const QImage&)>;
    explicit Catalog(const QString& cacheDirectory, QObject* parent = nullptr);
    QNetworkReply* get(const QUrl& url, QObject* context, Reply callback, bool cache = false);
    QNetworkReply* post(const QUrl& url, const QJsonObject& body, QObject* context, Reply callback);
    void getImage(const QUrl& url, QObject* context, ImageReply callback);
    static QImage decodeImage(const QByteArray& data);
    static QStringList minecraftVersions(const QByteArray& data);
    static QStringList loaderVersions(const QString& loader, const QString& minecraft, const QByteArray& data);
    static QStringList loaderUrls(const QString& loader, const QString& minecraft);
    static QString modFileId(const QString& path);
    static QUrl searchUrl(const QString& term, const QString& type, const QString& minecraft,
                          const QString& loader, const QString& sort, int offset);
private:
    struct ImageListener { QPointer<QObject> context; ImageReply callback; };
    QCache<QUrl, QImage> imageCache{16 * 1024 * 1024};
    QHash<QUrl, QVector<ImageListener>> imageRequests;
    QNetworkAccessManager* manager;
    QNetworkReply* send(const QUrl& url, const QByteArray* payload, QObject* context, Reply callback, bool cache);
};
