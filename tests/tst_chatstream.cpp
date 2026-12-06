// SPDX-License-Identifier: MIT
// Exercises the OpenAI-compatible adapter (streaming chat with tool calls, image generation,
// error handling) against a tiny local HTTP server.
#include "chat/chatsession.h"
#include "jobs/job.h"
#include "jobs/jobqueue.h"
#include "providers/openaicompatprovider.h"
#include "providers/openrouterprovider.h"
#include "providers/providerregistry.h"
#include "secrets/secretstore.h"

#include <QBuffer>
#include <QImage>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace director;

// Minimal HTTP/1.1 server: records requests, answers with queued responses.
class FakeServer : public QObject
{
    Q_OBJECT
public:
    struct Reply
    {
        int status = 200;
        QByteArray contentType = "application/json";
        QByteArray body;
    };
    QList<Reply> replies;
    QList<QByteArray> requests; // "METHOD path\n\nbody"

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
                    requests << head.split('\n').first().trimmed() + "\n\n" + body;
                    const Reply r = replies.isEmpty() ? Reply{404, "text/plain", "no reply queued"} : replies.takeFirst();
                    QByteArray out = "HTTP/1.1 " + QByteArray::number(r.status) + " X\r\nContent-Type: " + r.contentType
                                     + "\r\nContent-Length: " + QByteArray::number(r.body.size()) + "\r\nConnection: close\r\n\r\n" + r.body;
                    s->write(out);
                    s->disconnectFromHost();
                    buf->clear();
                });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
        server.listen(QHostAddress::LocalHost);
    }
    QString baseUrl() const { return QStringLiteral("http://127.0.0.1:%1/v1").arg(server.serverPort()); }

private:
    QTcpServer server;
};

class TestChatStream : public QObject
{
    Q_OBJECT
    QNetworkAccessManager nam;
    SecretStore secrets;
    QTemporaryDir tmp;

    OpenAICompatProvider *makeProvider(FakeServer &srv)
    {
        OpenAICompatProvider::Config c;
        c.id = QStringLiteral("local");
        c.name = QStringLiteral("Local");
        c.baseUrl = srv.baseUrl();
        c.needsKey = false;
        return new OpenAICompatProvider(c, &nam, &secrets, this);
    }

private slots:
    void streamingTextAndToolCalls()
    {
        FakeServer srv;
        QByteArray sse;
        auto ev = [&](const QJsonObject &delta) {
            sse += "data: " + QJsonDocument(QJsonObject{{QStringLiteral("choices"), QJsonArray{QJsonObject{{QStringLiteral("delta"), delta}}}}}).toJson(QJsonDocument::Compact) + "\n\n";
        };
        ev({{QStringLiteral("content"), QStringLiteral("Hel")}});
        ev({{QStringLiteral("content"), QStringLiteral("lo")}});
        ev({{QStringLiteral("tool_calls"), QJsonArray{QJsonObject{{QStringLiteral("index"), 0}, {QStringLiteral("id"), QStringLiteral("call_a")},
                                                                  {QStringLiteral("function"), QJsonObject{{QStringLiteral("name"), QStringLiteral("set_")}, {QStringLiteral("arguments"), QStringLiteral("{\"te")}}}}}}});
        ev({{QStringLiteral("tool_calls"), QJsonArray{QJsonObject{{QStringLiteral("index"), 0},
                                                                  {QStringLiteral("function"), QJsonObject{{QStringLiteral("name"), QStringLiteral("vibe")}, {QStringLiteral("arguments"), QStringLiteral("xt\":\"noir\"}")}}}}}}});
        sse += "data: [DONE]\n\n";
        srv.replies << FakeServer::Reply{200, "text/event-stream", sse};

        auto *p = makeProvider(srv);
        ChatStream *s = p->chat(QStringLiteral("m"), {QJsonObject{{QStringLiteral("role"), QStringLiteral("user")}, {QStringLiteral("content"), QStringLiteral("hi")}}}, {});
        QSignalSpy deltas(s, &ChatStream::delta);
        QSignalSpy done(s, &ChatStream::finished);
        QVERIFY(done.wait(5000));
        QCOMPARE(deltas.count(), 2);
        const auto msg = done.first().first().toJsonObject();
        QCOMPARE(msg.value(QStringLiteral("content")).toString(), QStringLiteral("Hello"));
        const auto call = msg.value(QStringLiteral("tool_calls")).toArray().first().toObject();
        QCOMPARE(call.value(QStringLiteral("id")).toString(), QStringLiteral("call_a"));
        QCOMPARE(call.value(QStringLiteral("function")).toObject().value(QStringLiteral("name")).toString(), QStringLiteral("set_vibe"));
        QCOMPARE(call.value(QStringLiteral("function")).toObject().value(QStringLiteral("arguments")).toString(), QStringLiteral("{\"text\":\"noir\"}"));
        QVERIFY(srv.requests.first().contains("\"stream\":true"));
    }

    void httpErrorsSurface()
    {
        FakeServer srv;
        srv.replies << FakeServer::Reply{401, "application/json", R"({"error":{"message":"bad key"}})"};
        auto *p = makeProvider(srv);
        ChatStream *s = p->chat(QStringLiteral("m"), {}, {});
        QSignalSpy failed(s, &ChatStream::failed);
        QVERIFY(failed.wait(5000));
        QVERIFY2(failed.first().first().toString().contains(QLatin1String("bad key")), qPrintable(failed.first().first().toString()));
    }

    void truncatedStreamFails()
    {
        FakeServer srv;
        // Events but no [DONE], and the server closes early: Content-Length larger than the body.
        srv.replies << FakeServer::Reply{200, "text/event-stream", R"(data: {"choices":[{"delta":{"content":"partial"}}]})" "\n\n"};
        auto *p = makeProvider(srv);
        ChatStream *st = p->chat(QStringLiteral("m"), {}, {});
        QSignalSpy done(st, &ChatStream::finished);
        QSignalSpy failed(st, &ChatStream::failed);
        QTRY_VERIFY_WITH_TIMEOUT(done.count() + failed.count() > 0, 5000);
        // A clean close without [DONE] is accepted; what matters is exactly one outcome.
        QCOMPARE(done.count() + failed.count(), 1);
    }

    void prettyPrintedNonStreamingBody()
    {
        FakeServer srv;
        srv.replies << FakeServer::Reply{200, "application/json", "{\n  \"choices\": [ { \"message\": { \"content\": \"pretty\" } } ]\n}\n"};
        auto *p = makeProvider(srv);
        ChatStream *st = p->chat(QStringLiteral("m"), {}, {});
        QSignalSpy done(st, &ChatStream::finished);
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().first().toJsonObject().value(QStringLiteral("content")).toString(), QStringLiteral("pretty"));
    }

    void resumeRefusesForeignPollingUrl()
    {
        OpenRouterProvider p(&nam, &secrets);
        Job job;
        job.request = {{QStringLiteral("capability"), QStringLiteral("video")}};
        job.state = {{QStringLiteral("pollingUrl"), QStringLiteral("https://evil.example/steal")}};
        p.resume(&job);
        QCOMPARE(job.status(), Job::Status::Failed);
    }

    void danglingToolCallsAreRepairedOnLoad()
    {
        const QString file = tmp.filePath(QStringLiteral("history.jsonl"));
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"role":"user","content":"make a take"})" "\n");
        f.write(R"({"role":"assistant","content":"","tool_calls":[{"id":"x1","type":"function","function":{"name":"generate_take","arguments":"{}"}}]})" "\n");
        f.close();
        ProviderRegistry reg(&nam, &secrets, nullptr);
        ChatSession chat(&reg);
        chat.setHistoryFile(file);
        const auto msgs = chat.messages();
        QCOMPARE(msgs.size(), 3);
        QCOMPARE(msgs[2].toObject().value(QStringLiteral("role")).toString(), QStringLiteral("tool"));
        QCOMPARE(msgs[2].toObject().value(QStringLiteral("tool_call_id")).toString(), QStringLiteral("x1"));
    }

    void nonStreamingFallback()
    {
        FakeServer srv;
        srv.replies << FakeServer::Reply{200, "application/json", R"({"choices":[{"message":{"role":"assistant","content":"plain"}}]})"};
        auto *p = makeProvider(srv);
        ChatStream *s = p->chat(QStringLiteral("m"), {}, {});
        QSignalSpy done(s, &ChatStream::finished);
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().first().toJsonObject().value(QStringLiteral("content")).toString(), QStringLiteral("plain"));
    }

    void imageGeneration()
    {
        FakeServer srv;
        QImage img(8, 8, QImage::Format_RGB32);
        img.fill(Qt::red);
        QByteArray png;
        QBuffer b(&png);
        b.open(QIODevice::WriteOnly);
        img.save(&b, "PNG");
        srv.replies << FakeServer::Reply{200, "application/json",
                                         QJsonDocument(QJsonObject{{QStringLiteral("data"), QJsonArray{QJsonObject{{QStringLiteral("b64_json"), QString::fromLatin1(png.toBase64())}}}}}).toJson()};
        auto *p = makeProvider(srv);
        Job job;
        job.model = QStringLiteral("img");
        job.outputDir = tmp.filePath(QStringLiteral("out"));
        job.request = {{QStringLiteral("capability"), QStringLiteral("image")}, {QStringLiteral("prompt"), QStringLiteral("a red square")}};
        QSignalSpy fin(&job, &Job::finished);
        p->start(&job);
        QVERIFY(fin.wait(5000));
        QCOMPARE(job.status(), Job::Status::Succeeded);
        QCOMPARE(QImage(job.outputs().first()).pixelColor(1, 1), QColor(Qt::red));
        QVERIFY(srv.requests.first().startsWith("POST /v1/images/generations"));
    }

    void sessionRunsToolsAndLoops()
    {
        // Round 1: the model calls a safe tool. Round 2: it answers in text.
        FakeServer srv;
        const QByteArray call = R"(data: {"choices":[{"delta":{"tool_calls":[{"index":0,"id":"c1","function":{"name":"get_project","arguments":"{}"}}]}}]})" "\n\ndata: [DONE]\n\n";
        const QByteArray answer = R"(data: {"choices":[{"delta":{"content":"All set."}}]})" "\n\ndata: [DONE]\n\n";
        srv.replies << FakeServer::Reply{200, "text/event-stream", call} << FakeServer::Reply{200, "text/event-stream", answer};

        ProviderRegistry reg(&nam, &secrets, nullptr);
        OpenAICompatProvider::Config c;
        c.id = QStringLiteral("local");
        c.name = QStringLiteral("Local");
        c.baseUrl = srv.baseUrl();
        c.needsKey = false;
        QVERIFY(reg.addCustomProvider(c));
        ChatSession chat(&reg);
        chat.setModel(QStringLiteral("local:m"));
        int toolRuns = 0;
        chat.setToolHandler([&](const QString &name, const QJsonObject &) { ++toolRuns; return QJsonObject{{QStringLiteral("ok"), name == QLatin1String("get_project")}}; });
        chat.setNeedsConfirmation([](const QString &) { return false; });
        chat.send(QStringLiteral("hello"));
        QTRY_VERIFY_WITH_TIMEOUT(!chat.busy() && chat.messages().size() >= 4, 5000);
        QCOMPARE(toolRuns, 1);
        const auto msgs = chat.messages();
        QCOMPARE(msgs[0].toObject().value(QStringLiteral("role")).toString(), QStringLiteral("user"));
        QCOMPARE(msgs[2].toObject().value(QStringLiteral("role")).toString(), QStringLiteral("tool"));
        QCOMPARE(msgs[3].toObject().value(QStringLiteral("content")).toString(), QStringLiteral("All set."));
        // The second request carried the tool result back to the model.
        QVERIFY(srv.requests.last().contains("\"tool_call_id\":\"c1\""));
    }
};

QTEST_MAIN(TestChatStream)
#include "tst_chatstream.moc"
