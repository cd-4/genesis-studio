// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <functional>
#include <memory>

// Minimal HTTP/1.1 server for tests. Answers either from a queue of canned replies or from a
// handler that sees each request; records every request as "METHOD path\n<headers>\n\nbody".
class FakeServer : public QObject
{
public:
    struct Reply
    {
        int status = 200;
        QByteArray contentType = "application/json";
        QByteArray body;
        QByteArray extraHeaders; // "Name: value\r\n" lines
    };
    QList<Reply> replies;
    QList<QByteArray> requests;
    std::function<Reply(const QByteArray &method, const QByteArray &path, const QByteArray &headers, const QByteArray &body)> handler;

    FakeServer()
    {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (auto *s = server.nextPendingConnection()) {
                auto buf = std::make_shared<QByteArray>();
                connect(s, &QTcpSocket::readyRead, this, [this, s, buf] {
                    *buf += s->readAll();
                    const int headerEnd = buf->indexOf("\r\n\r\n");
                    if (headerEnd < 0)
                        return;
                    const QByteArray head = buf->left(headerEnd);
                    int len = 0;
                    for (const QByteArray &line : head.split('\n'))
                        if (line.toLower().startsWith("content-length:"))
                            len = line.mid(15).trimmed().toInt();
                    if (buf->size() < headerEnd + 4 + len)
                        return;
                    const QByteArray body = buf->mid(headerEnd + 4, len);
                    const QList<QByteArray> first = head.split('\n').first().trimmed().split(' ');
                    requests << head.split('\n').first().trimmed() + "\n" + head + "\n\n" + body;
                    Reply r;
                    if (handler)
                        r = handler(first.value(0), first.value(1), head, body);
                    else
                        r = replies.isEmpty() ? Reply{404, "text/plain", "no reply queued", {}} : replies.takeFirst();
                    s->write("HTTP/1.1 " + QByteArray::number(r.status) + " X\r\nContent-Type: " + r.contentType + "\r\n" + r.extraHeaders
                             + "Content-Length: " + QByteArray::number(r.body.size()) + "\r\nConnection: close\r\n\r\n" + r.body);
                    s->disconnectFromHost();
                    buf->clear();
                });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
        server.listen(QHostAddress::LocalHost);
    }
    QString base() const { return QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()); }
    QString baseUrl() const { return base() + QStringLiteral("/v1"); }

private:
    QTcpServer server;
};
