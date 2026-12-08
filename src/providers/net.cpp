// SPDX-License-Identifier: MIT
#include "net.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeDatabase>
#include <QNetworkReply>
#include <QPointer>
#include <QSaveFile>

namespace director::net {

QJsonObject Response::json() const
{
    return QJsonDocument::fromJson(body).object();
}

QString Response::errorMessage() const
{
    const auto j = json();
    QString msg;
    const auto err = j.value(QStringLiteral("error"));
    if (err.isObject())
        msg = err.toObject().value(QStringLiteral("message")).toString();
    else if (err.isString())
        msg = err.toString();
    if (msg.isEmpty())
        msg = j.value(QStringLiteral("message")).toString();
    if (msg.isEmpty()) {
        const auto detail = j.value(QStringLiteral("detail"));
        if (detail.isString())
            msg = detail.toString();
        else if (detail.isObject())
            msg = detail.toObject().value(QStringLiteral("message")).toString();
        else if (detail.isArray())
            msg = QString::fromUtf8(QJsonDocument(detail.toArray()).toJson(QJsonDocument::Compact));
    }
    if (msg.isEmpty() && !body.isEmpty() && !contentType.startsWith(QLatin1String("video"))
        && !contentType.startsWith(QLatin1String("image")) && !contentType.startsWith(QLatin1String("audio")))
        msg = QString::fromUtf8(body.left(400)).trimmed();
    if (msg.isEmpty())
        msg = networkError;
    if (status > 0)
        return QStringLiteral("HTTP %1: %2").arg(status).arg(msg);
    return msg.isEmpty() ? QStringLiteral("Network error") : msg;
}

QNetworkRequest request(const QUrl &url, const Headers &headers, int timeoutMs)
{
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("GenesisStudio/0.1"));
    req.setTransferTimeout(timeoutMs);
    for (const auto &[k, v] : headers)
        req.setRawHeader(k, v);
    return req;
}

void onFinished(QNetworkReply *reply, QObject *context, std::function<void(const Response &)> cb)
{
    QPointer<QObject> guard(context);
    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, guard, cb = std::move(cb)] {
        Response r;
        r.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        r.body = reply->readAll();
        r.contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
        if (reply->error() != QNetworkReply::NoError && r.status == 0)
            r.networkError = reply->errorString();
        else if (reply->error() != QNetworkReply::NoError && r.body.isEmpty())
            r.networkError = reply->errorString();
        reply->deleteLater();
        if (guard)
            cb(r);
    });
}

QString mimeFor(const QString &path)
{
    static QMimeDatabase db;
    return db.mimeTypeForFile(path).name();
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

QString base64File(const QString &path)
{
    return QString::fromLatin1(readFile(path).toBase64());
}

QString dataUri(const QString &path)
{
    return QStringLiteral("data:%1;base64,%2").arg(mimeFor(path), base64File(path));
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(bytes);
    return f.commit();
}

QString extForMime(const QString &mime)
{
    static QMimeDatabase db;
    const QString suffix = db.mimeTypeForName(mime).preferredSuffix();
    if (!suffix.isEmpty())
        return suffix;
    if (mime.contains(QLatin1String("png"))) return QStringLiteral("png");
    if (mime.contains(QLatin1String("jpeg"))) return QStringLiteral("jpg");
    if (mime.contains(QLatin1String("webp"))) return QStringLiteral("webp");
    if (mime.contains(QLatin1String("mp4"))) return QStringLiteral("mp4");
    if (mime.contains(QLatin1String("mpeg"))) return QStringLiteral("mp3");
    if (mime.contains(QLatin1String("wav"))) return QStringLiteral("wav");
    return QStringLiteral("bin");
}

QByteArray decodeDataUri(const QString &uri, QString *ext)
{
    if (!uri.startsWith(QLatin1String("data:")))
        return {};
    const int comma = uri.indexOf(QLatin1Char(','));
    if (comma < 0)
        return {};
    const QString header = uri.mid(5, comma - 5);
    const QString mime = header.section(QLatin1Char(';'), 0, 0);
    if (ext)
        *ext = extForMime(mime.isEmpty() ? QStringLiteral("application/octet-stream") : mime);
    const QByteArray payload = uri.mid(comma + 1).toLatin1();
    if (header.contains(QLatin1String("base64")))
        return QByteArray::fromBase64(payload);
    return QByteArray::fromPercentEncoding(payload);
}

} // namespace director::net
