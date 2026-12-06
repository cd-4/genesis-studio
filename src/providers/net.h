// SPDX-License-Identifier: MIT
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QNetworkRequest>
#include <QPair>
#include <QString>
#include <QUrl>
#include <functional>

class QNetworkReply;
class QObject;

namespace director::net {

using Headers = QList<QPair<QByteArray, QByteArray>>;

struct Response
{
    int status = 0;
    QByteArray body;
    QString networkError;
    QString contentType;

    bool ok() const { return networkError.isEmpty() && status >= 200 && status < 300; }
    QJsonObject json() const;
    // Best effort human-readable error: JSON error.message / message / detail, or raw text.
    QString errorMessage() const;
};

QNetworkRequest request(const QUrl &url, const Headers &headers, int timeoutMs = 120000);

// Calls `cb` once the reply finishes, unless `context` was destroyed first. Deletes the reply.
void onFinished(QNetworkReply *reply, QObject *context, std::function<void(const Response &)> cb);

QString mimeFor(const QString &path);
QByteArray readFile(const QString &path);
QString base64File(const QString &path);
QString dataUri(const QString &path);
bool writeFile(const QString &path, const QByteArray &bytes);
// "data:image/png;base64,AAAA" -> bytes, and the extension for the mime type.
QByteArray decodeDataUri(const QString &uri, QString *ext = nullptr);
QString extForMime(const QString &mime);

} // namespace director::net
