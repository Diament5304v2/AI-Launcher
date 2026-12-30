#include "Catalog.h"
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QJsonDocument>
#include <QXmlStreamReader>
#include <algorithm>

Catalog::Catalog(const QString& cacheDirectory, QObject* parent) : QObject(parent) {
    manager = new QNetworkAccessManager(this);
    auto* disk = new QNetworkDiskCache(manager);
    disk->setCacheDirectory(cacheDirectory);
    disk->setMaximumCacheSize(32 * 1024 * 1024);
    manager->setCache(disk);
}
QNetworkReply* Catalog::send(const QUrl& url, const QByteArray* payload, QObject* context, Reply callback, bool cache) {
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "AI-Launcher/" APP_VERSION " (https://github.com/Diament5304v2/AI-Launcher)");
    request.setTransferTimeout(90000);
    if (!cache) request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    QNetworkReply* reply;
    if (payload) {
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        reply = manager->post(request, *payload);
    } else {
        reply = manager->get(request);
    }
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, context, [reply, callback = std::move(callback)] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString error = reply->error() == QNetworkReply::NoError ? QString() : reply->errorString();
        callback(reply->readAll(), status, error);
    });
    return reply;
}
QNetworkReply* Catalog::get(const QUrl& url, QObject* context, Reply callback, bool cache) {
    return send(url, nullptr, context, std::move(callback), cache);
}
QNetworkReply* Catalog::post(const QUrl& url, const QJsonObject& body, QObject* context, Reply callback) {
    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    return send(url, &payload, context, std::move(callback), false);
}
QUrl Catalog::searchUrl(const QString& term, const QString& type, const QString& minecraft,
                        const QString& loader, const QString& sort, int offset) {
    QJsonArray facets;
    facets.append(QJsonArray{QString("project_type:") + type});
    if (type == "mod" && !minecraft.isEmpty()) {
        facets.append(QJsonArray{QString("versions:") + minecraft});
        if (!loader.isEmpty() && loader.compare("Vanilla", Qt::CaseInsensitive) != 0)
            facets.append(QJsonArray{QString("categories:") + loader.toLower()});
    }
    QByteArray encoded("https://api.modrinth.com/v2/search?");
    if (!term.isEmpty()) encoded += "query=" + QUrl::toPercentEncoding(term) + "&";
    encoded += "facets=" + QUrl::toPercentEncoding(
        QString::fromUtf8(QJsonDocument(facets).toJson(QJsonDocument::Compact)));
    encoded += "&index=" + QUrl::toPercentEncoding(sort) + "&limit=12&offset=" + QByteArray::number(qMax(0, offset));
    return QUrl::fromEncoded(encoded, QUrl::StrictMode);
}
QStringList Catalog::minecraftVersions(const QByteArray& data) {
    QStringList result;
    const auto versions = QJsonDocument::fromJson(data).object().value("versions").toArray();
    for (const auto& value : versions) {
        const auto obj = value.toObject();
        if (obj.value("type").toString() == "release") result.append(obj.value("id").toString());
    }
    result.removeAll(QString());
    return result;
}
QStringList Catalog::loaderUrls(const QString& loader, const QString& minecraft) {
    if (loader == "Fabric")
        return {QString("https://meta.fabricmc.net/v2/versions/loader/%1").arg(QString::fromLatin1(QUrl::toPercentEncoding(minecraft)))};
    if (loader == "Forge") return {"https://maven.minecraftforge.net/net/minecraftforge/forge/maven-metadata.xml"};
    if (loader == "NeoForge") return {"https://maven.neoforged.net/releases/net/neoforged/neoforge/maven-metadata.xml"};
    return {};
}
QStringList Catalog::loaderVersions(const QString& loader, const QString& minecraft, const QByteArray& data) {
    QStringList result;
    if (loader == "Fabric") {
        for (const auto& value : QJsonDocument::fromJson(data).array()) {
            const auto obj = value.toObject().value("loader").toObject();
            if (obj.value("stable").toBool()) result.append(obj.value("version").toString());
        }
    } else {
        QString prefix;
        if (loader == "Forge") prefix = minecraft + "-";
        if (loader == "NeoForge") {
            const auto parts = minecraft.split('.');
            if (parts.size() >= 2 && parts[0] == "1") {
                if (parts[1].toInt() < 20 || (parts[1] == "20" && (parts.size() < 3 || parts[2].toInt() < 2))) return {};
                prefix = parts[1] + "." + (parts.size() > 2 ? parts[2] : "0") + ".";
            } else if (parts.size() >= 2 && parts[0].toInt() >= 26) {
                prefix = parts[0] + "." + parts[1] + ".";
            } else return {};
        }
        if (prefix.isEmpty()) return {};
        QXmlStreamReader xml(data);
        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isStartElement() && xml.name() == u"version") {
                const QString version = xml.readElementText();
                if (version.startsWith(prefix)) result.append(version);
            }
        }
        std::reverse(result.begin(), result.end());
    }
    result.removeAll(QString());
    result.removeDuplicates();
    return result;
}
QString Catalog::modFileId(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (!hash.addData(&file)) return {};
    return QString::fromLatin1(hash.result().toHex());
}
