// SPDX-License-Identifier: MIT
// MCP client, MCP provider (tools as models, schema mapping, async status polling), OAuth
// helpers, and the Runware task builder, against a local fake server.
#include "fakeserver.h"
#include "jobs/job.h"
#include "mcp/mcpauth.h"
#include "mcp/mcpclient.h"
#include "providers/mcpprovider.h"
#include "providers/elevenlabsprovider.h"
#include "providers/openrouterprovider.h"
#include "providers/runwareprovider.h"
#include "providers/runwayprovider.h"
#include "secrets/secretstore.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace director;

namespace {
QByteArray pngBytes()
{
    QImage img(4, 4, QImage::Format_RGB32);
    img.fill(Qt::green);
    QByteArray png;
    QBuffer b(&png);
    b.open(QIODevice::WriteOnly);
    img.save(&b, "PNG");
    return png;
}

QByteArray rpc(int id, const QJsonObject &result)
{
    return QJsonDocument(QJsonObject{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")}, {QStringLiteral("id"), id}, {QStringLiteral("result"), result}})
        .toJson(QJsonDocument::Compact);
}

// A tiny MCP server: two generation tools (one sync, one async + status tool).
struct FakeMcp
{
    FakeServer srv;
    int statusCalls = 0;
    QJsonObject lastArgs;
    bool sse = false;
    bool requireAuth = false;

    FakeMcp()
    {
        srv.handler = [this](const QByteArray &method, const QByteArray &path, const QByteArray &headers, const QByteArray &body) -> FakeServer::Reply {
            if (method == "GET" && path == "/files/out.mp4")
                return {200, "video/mp4", "fake-video-bytes", {}};
            // Header names are case-insensitive (Qt 6.8 sends them in lowercase).
            if (requireAuth && !headers.toLower().contains("authorization: bearer good"))
                return {401, "application/json", "{}", "WWW-Authenticate: Bearer resource_metadata=\"" + srv.base().toUtf8() + "/.well-known/oauth-protected-resource\"\r\n"};
            const auto msg = QJsonDocument::fromJson(body).object();
            const QString m = msg.value(QStringLiteral("method")).toString();
            const int id = msg.value(QStringLiteral("id")).toInt(-1);
            if (id < 0)
                return {202, "application/json", {}, {}};
            QJsonObject result;
            if (m == QLatin1String("initialize")) {
                result = {{QStringLiteral("protocolVersion"), QStringLiteral("2025-06-18")}, {QStringLiteral("capabilities"), QJsonObject{}}};
            } else if (m == QLatin1String("tools/list")) {
                auto schema = [](QJsonObject props) { return QJsonObject{{QStringLiteral("type"), QStringLiteral("object")}, {QStringLiteral("properties"), props}}; };
                result = {{QStringLiteral("tools"), QJsonArray{
                    QJsonObject{{QStringLiteral("name"), QStringLiteral("generate_image")}, {QStringLiteral("description"), QStringLiteral("Generate an image")},
                                {QStringLiteral("inputSchema"), schema({{QStringLiteral("prompt"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
                                                                         {QStringLiteral("reference_images"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")}}},
                                                                         {QStringLiteral("aspect_ratio"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("enum"), QJsonArray{QStringLiteral("16:9"), QStringLiteral("1:1")}}}}})}},
                    QJsonObject{{QStringLiteral("name"), QStringLiteral("generate_video")}, {QStringLiteral("description"), QStringLiteral("Text to video")},
                                {QStringLiteral("inputSchema"), schema({{QStringLiteral("prompt"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
                                                                         {QStringLiteral("duration"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
                                                                         {QStringLiteral("first_frame"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}}})}},
                    QJsonObject{{QStringLiteral("name"), QStringLiteral("check_generation_status")}, {QStringLiteral("description"), QStringLiteral("Status of a generation")},
                                {QStringLiteral("inputSchema"), schema({{QStringLiteral("generation_id"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}}})}}}}};
            } else if (m == QLatin1String("tools/call")) {
                const auto p = msg.value(QStringLiteral("params")).toObject();
                const QString tool = p.value(QStringLiteral("name")).toString();
                lastArgs = p.value(QStringLiteral("arguments")).toObject();
                auto text = [](const QString &t) { return QJsonArray{QJsonObject{{QStringLiteral("type"), QStringLiteral("text")}, {QStringLiteral("text"), t}}}; };
                if (tool == QLatin1String("generate_image"))
                    result = {{QStringLiteral("content"), QJsonArray{QJsonObject{{QStringLiteral("type"), QStringLiteral("image")},
                                                                                 {QStringLiteral("data"), QString::fromLatin1(pngBytes().toBase64())},
                                                                                 {QStringLiteral("mimeType"), QStringLiteral("image/png")}}}}};
                else if (tool == QLatin1String("generate_video"))
                    result = {{QStringLiteral("content"), text(QStringLiteral("Started."))},
                              {QStringLiteral("structuredContent"), QJsonObject{{QStringLiteral("generation_id"), QStringLiteral("gen_123456")}}}};
                else if (tool == QLatin1String("check_generation_status"))
                    result = ++statusCalls < 2
                        ? QJsonObject{{QStringLiteral("content"), text(QStringLiteral("Still rendering"))}, {QStringLiteral("structuredContent"), QJsonObject{{QStringLiteral("status"), QStringLiteral("processing")}}}}
                        : QJsonObject{{QStringLiteral("content"), text(QStringLiteral("Done: ") + srv.base() + QStringLiteral("/files/out.mp4"))}};
            }
            const QByteArray payload = rpc(id, result);
            if (sse)
                return {200, "text/event-stream", "event: message\ndata: " + payload + "\n\n", "Mcp-Session-Id: s1\r\n"};
            return {200, "application/json", payload, "Mcp-Session-Id: s1\r\n"};
        };
    }
    QString url() const { return srv.base() + QStringLiteral("/mcp"); }
};
} // namespace

namespace {
// Sends every request to a local fake server instead of the real API (path kept).
class RedirectNam : public QNetworkAccessManager
{
public:
    QString base;
protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &req, QIODevice *data) override
    {
        QNetworkRequest r(req);
        QUrl u(base);
        u.setPath(req.url().path());
        u.setQuery(req.url().query());
        r.setUrl(u);
        return QNetworkAccessManager::createRequest(op, r, data);
    }
};
} // namespace

class TestMcp : public QObject
{
    Q_OBJECT
    QNetworkAccessManager nam;
    SecretStore secrets;
    QTemporaryDir tmp;

    McpProvider *provider(FakeMcp &mcp, const QString &id = QStringLiteral("fake"))
    {
        McpProvider::Config c;
        c.id = id;
        c.name = QStringLiteral("Fake MCP");
        c.url = mcp.url();
        return new McpProvider(c, &nam, &secrets, this);
    }

private slots:
    void clientJsonAndSse()
    {
        for (bool sse : {false, true}) {
            FakeMcp mcp;
            mcp.sse = sse;
            McpClient client(&nam);
            client.setEndpoint(QUrl(mcp.url()));
            McpClient::Reply got;
            bool done = false;
            client.listTools(this, [&](const McpClient::Reply &r) { got = r; done = true; });
            QTRY_VERIFY_WITH_TIMEOUT(done, 5000);
            QVERIFY2(got.error.isEmpty(), qPrintable(got.error));
            QCOMPARE(got.result.value(QStringLiteral("tools")).toArray().size(), 3);
            // initialize, notifications/initialized, tools/list; the session id is echoed back.
            QTRY_VERIFY_WITH_TIMEOUT(mcp.srv.requests.size() >= 3, 2000);
            QVERIFY(mcp.srv.requests.last().toLower().contains("mcp-session-id: s1"));
        }
    }

    void authRequiredIsReported()
    {
        FakeMcp mcp;
        mcp.requireAuth = true;
        McpClient client(&nam);
        client.setEndpoint(QUrl(mcp.url()));
        McpClient::Reply got;
        bool done = false;
        client.listTools(this, [&](const McpClient::Reply &r) { got = r; done = true; });
        QTRY_VERIFY_WITH_TIMEOUT(done, 5000);
        QVERIFY(got.authRequired);
        QVERIFY(got.resourceMetadata.endsWith(QLatin1String("/.well-known/oauth-protected-resource")));

        client.setAccessToken(QStringLiteral("good"));
        done = false;
        client.listTools(this, [&](const McpClient::Reply &r) { got = r; done = true; });
        QTRY_VERIFY_WITH_TIMEOUT(done, 5000);
        QVERIFY(got.error.isEmpty());
    }

    void toolsBecomeModels()
    {
        FakeMcp mcp;
        auto *p = provider(mcp);
        QSignalSpy spy(p, &Provider::modelsChanged);
        p->refreshModels();
        QVERIFY(spy.wait(5000));
        const auto models = p->models();
        QCOMPARE(models.size(), 3);
        QVERIFY(p->model(QStringLiteral("generate_image")).has(Cap::Image));
        QVERIFY(p->model(QStringLiteral("generate_image")).has(Cap::ImageEdit));
        QVERIFY(p->model(QStringLiteral("generate_video")).has(Cap::Video));
        QVERIFY(p->model(QStringLiteral("generate_video")).firstFrame);
        QVERIFY(p->model(QStringLiteral("check_generation_status")).caps.isEmpty());
        QVERIFY(p->ready()); // an open server needs no sign-in
    }

    void syncImageTool()
    {
        FakeMcp mcp;
        auto *p = provider(mcp);
        QSignalSpy spy(p, &Provider::modelsChanged);
        p->refreshModels();
        QVERIFY(spy.wait(5000));

        const QString ref = tmp.filePath(QStringLiteral("ref.png"));
        QFile f(ref);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(pngBytes());
        f.close();
        Job job;
        job.model = QStringLiteral("generate_image");
        job.outputDir = tmp.filePath(QStringLiteral("out1"));
        job.request = {{QStringLiteral("capability"), QStringLiteral("image")},
                       {QStringLiteral("prompt"), QStringLiteral("a green square")},
                       {QStringLiteral("refs"), QJsonArray{ref}},
                       {QStringLiteral("params"), QJsonObject{{QStringLiteral("aspectRatio"), QStringLiteral("4:3")}}}};
        QSignalSpy fin(&job, &Job::finished);
        p->start(&job);
        QVERIFY(fin.wait(5000));
        QCOMPARE(job.status(), Job::Status::Succeeded);
        QCOMPARE(QImage(job.outputs().first()).pixelColor(1, 1), QColor(Qt::green));
        QCOMPARE(mcp.lastArgs.value(QStringLiteral("prompt")).toString(), QStringLiteral("a green square"));
        QVERIFY(mcp.lastArgs.value(QStringLiteral("reference_images")).toArray().first().toString().startsWith(QLatin1String("data:image/png;base64,")));
        QVERIFY(!mcp.lastArgs.contains(QStringLiteral("aspect_ratio"))); // 4:3 is not in the enum
    }

    void asyncVideoToolIsPolled()
    {
        FakeMcp mcp;
        auto *p = provider(mcp);
        QSignalSpy spy(p, &Provider::modelsChanged);
        p->refreshModels();
        QVERIFY(spy.wait(5000));
        Job job;
        job.model = QStringLiteral("generate_video");
        job.outputDir = tmp.filePath(QStringLiteral("out2"));
        job.request = {{QStringLiteral("capability"), QStringLiteral("video")},
                       {QStringLiteral("prompt"), QStringLiteral("a walk")},
                       {QStringLiteral("params"), QJsonObject{{QStringLiteral("duration"), 6}}}};
        QSignalSpy fin(&job, &Job::finished);
        p->start(&job);
        QVERIFY(fin.wait(40000));
        QVERIFY2(job.status() == Job::Status::Succeeded, qPrintable(job.error()));
        QCOMPARE(mcp.lastArgs.value(QStringLiteral("generation_id")).toString(), QStringLiteral("gen_123456"));
        QFile out(job.outputs().first());
        QVERIFY(out.open(QIODevice::ReadOnly));
        QCOMPARE(out.readAll(), QByteArray("fake-video-bytes"));
        QCOMPARE(mcp.statusCalls, 2);
    }

    void durationMappedToStringSchema()
    {
        Job job;
        job.request = {{QStringLiteral("capability"), QStringLiteral("video")}, {QStringLiteral("prompt"), QStringLiteral("x")},
                       {QStringLiteral("params"), QJsonObject{{QStringLiteral("duration"), 6}}}};
        const QJsonObject schema{{QStringLiteral("properties"), QJsonObject{{QStringLiteral("duration"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
                                                                            {QStringLiteral("negative_prompt"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}}}}};
        const auto args = McpProvider::mapArguments(schema, &job);
        QCOMPARE(args.value(QStringLiteral("duration")).toString(), QStringLiteral("6s"));
        QVERIFY(!args.contains(QStringLiteral("negative_prompt")));
    }

    void mediaExtraction()
    {
        const QJsonObject r{{QStringLiteral("content"), QJsonArray{
            QJsonObject{{QStringLiteral("type"), QStringLiteral("text")}, {QStringLiteral("text"), QStringLiteral("See https://cdn.example.com/a/clip.mp4?sig=1 and https://example.com/page")}},
            QJsonObject{{QStringLiteral("type"), QStringLiteral("resource_link")}, {QStringLiteral("uri"), QStringLiteral("https://cdn.example.com/b.png")}}}}};
        const auto media = McpProvider::extractMedia(r);
        QCOMPARE(media.size(), 2);
        QVERIFY(media[0].value(QStringLiteral("url")).toString().contains(QLatin1String("clip.mp4")) || media[1].value(QStringLiteral("url")).toString().contains(QLatin1String("clip.mp4")));
        QCOMPARE(McpProvider::findTaskId({{QStringLiteral("content"), QJsonArray{QJsonObject{{QStringLiteral("type"), QStringLiteral("text")}, {QStringLiteral("text"), QStringLiteral("Your job id: abc_12345")}}}}}),
                 QStringLiteral("abc_12345"));
    }

    void pkceAndExpiry()
    {
        // RFC 7636, appendix B.
        QCOMPARE(McpAuth::challengeFor("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"), QStringLiteral("E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"));
        const QByteArray v = McpAuth::newVerifier();
        QVERIFY(v.size() >= 43 && v.size() <= 128);
        QVERIFY(McpAuth::expired({{QStringLiteral("expires_at"), 1000.0}}));
        QVERIFY(!McpAuth::expired({{QStringLiteral("access_token"), QStringLiteral("x")}})); // no expiry known
    }

    void balances()
    {
        qputenv("DIRECTOR_SECRETS_MEMORY", "1"); // never touch the real keychain
        FakeServer srv;
        QByteArray runwareBody;
        srv.handler = [&](const QByteArray &method, const QByteArray &path, const QByteArray &, const QByteArray &body) -> FakeServer::Reply {
            if (path == "/v1" && method == "POST") {
                runwareBody = body;
                return {200, "application/json", R"({"data":[{"taskType":"accountManagement","balance":12.3456,"usage":{"last30Days":{"credits":4.5,"requests":10}}}]})", {}};
            }
            if (path == "/v1/organization")
                return {200, "application/json", R"({"creditBalance":1500,"tier":{"maxMonthlyCreditSpend":10000}})", {}};
            if (path == "/v1/user/subscription")
                return {200, "application/json", R"({"character_count":9500,"character_limit":10000,"next_character_count_reset_unix":0})", {}};
            if (path == "/api/v1/key")
                return {200, "application/json", R"({"data":{"limit":null,"limit_remaining":null,"usage":3.25}})", {}};
            return {404, "text/plain", "nope", {}};
        };
        RedirectNam rnam;
        rnam.base = srv.base();
        SecretStore keys;
        for (const char *k : {"runware", "runway", "elevenlabs", "openrouter"})
            keys.set(QString::fromLatin1(k), QStringLiteral("test-key"));

        const auto fetch = [](Provider &p) {
            QJsonObject out;
            bool got = false;
            p.fetchBalance([&](const QJsonObject &r) { out = r; got = true; });
            [&] { QTRY_VERIFY_WITH_TIMEOUT(got, 5000); }();
            return out;
        };
        RunwareProvider runware(&rnam, &keys);
        QVERIFY(runware.reportsBalance());
        auto b = fetch(runware);
        QCOMPARE(b.value(QStringLiteral("text")).toString(), QStringLiteral("$12.35"));
        QVERIFY(b.value(QStringLiteral("detail")).toString().contains(QLatin1String("4.50")));
        const auto task = QJsonDocument::fromJson(runwareBody).array().at(0).toObject();
        QCOMPARE(task.value(QStringLiteral("taskType")).toString(), QStringLiteral("accountManagement"));
        QCOMPARE(task.value(QStringLiteral("operation")).toString(), QStringLiteral("getDetails"));

        RunwayProvider runway(&rnam, &keys);
        b = fetch(runway);
        QVERIFY(b.value(QStringLiteral("text")).toString().contains(QLatin1String("credits")));
        QCOMPARE(b.value(QStringLiteral("amount")).toDouble(), 1500.0);

        ElevenLabsProvider eleven(&rnam, &keys);
        b = fetch(eleven);
        QCOMPARE(b.value(QStringLiteral("amount")).toDouble(), 500.0);
        QVERIFY(b.value(QStringLiteral("low")).toBool()); // under 10% left

        OpenRouterProvider router(&rnam, &keys);
        b = fetch(router);
        QVERIFY(b.value(QStringLiteral("text")).toString().contains(QLatin1String("3.25")));

        // A failing service reports an error instead of a balance.
        srv.handler = [](const QByteArray &, const QByteArray &, const QByteArray &, const QByteArray &) {
            return FakeServer::Reply{401, "application/json", R"({"error":"bad key"})", {}};
        };
        b = fetch(runway);
        QVERIFY(b.contains(QStringLiteral("error")));
        QVERIFY(!b.contains(QStringLiteral("text")));
    }

    void runwareTasks()
    {
        RunwareProvider p(&nam, &secrets);
        const QString img = tmp.filePath(QStringLiteral("f.png"));
        QFile f(img);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(pngBytes());
        f.close();
        Job job;
        job.model = QStringLiteral("google:3@2");
        job.request = {{QStringLiteral("capability"), QStringLiteral("video")}, {QStringLiteral("prompt"), QStringLiteral("shot")},
                       {QStringLiteral("refs"), QJsonArray{img}},
                       {QStringLiteral("params"), QJsonObject{{QStringLiteral("duration"), 8}, {QStringLiteral("firstFrame"), img}, {QStringLiteral("aspectRatio"), QStringLiteral("9:16")}}}};
        const auto task = p.buildTask(&job, QStringLiteral("u1"));
        QCOMPARE(task.value(QStringLiteral("taskType")).toString(), QStringLiteral("videoInference"));
        QCOMPARE(task.value(QStringLiteral("deliveryMethod")).toString(), QStringLiteral("async"));
        QCOMPARE(task.value(QStringLiteral("width")).toInt(), 720);
        const auto inputs = task.value(QStringLiteral("inputs")).toObject();
        QCOMPARE(inputs.value(QStringLiteral("frameImages")).toArray().first().toObject().value(QStringLiteral("frame")).toString(), QStringLiteral("first"));
        QVERIFY(!inputs.contains(QStringLiteral("referenceImages"))); // not allowed together with frames

        Job image;
        image.model = QStringLiteral("google:4@3");
        image.request = {{QStringLiteral("capability"), QStringLiteral("imageEdit")}, {QStringLiteral("prompt"), QStringLiteral("sheet")}, {QStringLiteral("refs"), QJsonArray{img}}};
        const auto it = p.buildTask(&image, QStringLiteral("u2"));
        QCOMPARE(it.value(QStringLiteral("taskType")).toString(), QStringLiteral("imageInference"));
        QCOMPARE(it.value(QStringLiteral("inputs")).toObject().value(QStringLiteral("referenceImages")).toArray().size(), 1);

        Job voice;
        voice.model = QStringLiteral("minimax:speech@2.8");
        voice.request = {{QStringLiteral("capability"), QStringLiteral("voice")}, {QStringLiteral("params"), QJsonObject{{QStringLiteral("text"), QStringLiteral("Hi")}, {QStringLiteral("voiceId"), QStringLiteral("v1")}}}};
        const auto vt = p.buildTask(&voice, QStringLiteral("u3"));
        QCOMPARE(vt.value(QStringLiteral("speech")).toObject().value(QStringLiteral("voice")).toString(), QStringLiteral("v1"));

        // MiniMax requires a voice: a default is filled in.
        Job noVoice;
        noVoice.model = QStringLiteral("minimax:speech@2.8");
        noVoice.request = {{QStringLiteral("capability"), QStringLiteral("voice")}, {QStringLiteral("params"), QJsonObject{{QStringLiteral("text"), QStringLiteral("Hi")}}}};
        QVERIFY(!p.buildTask(&noVoice, QStringLiteral("u4")).value(QStringLiteral("speech")).toObject().value(QStringLiteral("voice")).toString().isEmpty());

        // Per-model sizes: Nano Banana only takes its own list.
        QCOMPARE(it.value(QStringLiteral("width")).toInt(), 1376);
        QCOMPARE(it.value(QStringLiteral("height")).toInt(), 768);

        // Veo: extending is 7 s, reference images force 8 s.
        Job extend;
        extend.model = QStringLiteral("google:3@3");
        extend.request = {{QStringLiteral("capability"), QStringLiteral("videoExtend")}, {QStringLiteral("prompt"), QStringLiteral("more")},
                          {QStringLiteral("refVideo"), img}, {QStringLiteral("params"), QJsonObject{{QStringLiteral("duration"), 4}}}};
        const auto et = p.buildTask(&extend, QStringLiteral("u5"));
        QCOMPARE(et.value(QStringLiteral("duration")).toInt(), 7);
        QVERIFY(!et.contains(QStringLiteral("width"))); // Runware rejects a size when extending
        QVERIFY(et.value(QStringLiteral("inputs")).toObject().contains(QStringLiteral("video")));

        // Kling O1 video edit: the input sets size and length, and the sound is kept.
        Job edit;
        edit.model = QStringLiteral("klingai:kling@o1-standard");
        edit.request = {{QStringLiteral("capability"), QStringLiteral("videoEdit")}, {QStringLiteral("prompt"), QStringLiteral("bare feet")},
                        {QStringLiteral("refVideo"), img}, {QStringLiteral("params"), QJsonObject{{QStringLiteral("duration"), 4}}}};
        const auto vet = p.buildTask(&edit, QStringLiteral("u6"));
        QCOMPARE(vet.value(QStringLiteral("taskType")).toString(), QStringLiteral("videoInference"));
        QVERIFY(!vet.contains(QStringLiteral("duration")));
        QVERIFY(!vet.contains(QStringLiteral("width")));
        QVERIFY(vet.value(QStringLiteral("inputs")).toObject().contains(QStringLiteral("video")));
        QVERIFY(vet.value(QStringLiteral("providerSettings")).toObject().value(QStringLiteral("klingai")).toObject()
                    .value(QStringLiteral("keepOriginalSound")).toBool());

        // Seedance 2.5 edits in place: the clip as inputs.video, operation "edit", the source's
        // length ("auto"), and a prompt addressing it as @Video1.
        Job seedEdit;
        seedEdit.model = QStringLiteral("bytedance:seedance@2.5");
        seedEdit.request = {{QStringLiteral("capability"), QStringLiteral("videoEdit")},
                            {QStringLiteral("prompt"), QStringLiteral("Edit the attached video. Gray marks the change.")},
                            {QStringLiteral("refVideo"), img}, {QStringLiteral("params"), QJsonObject{{QStringLiteral("duration"), 2}}}};
        const auto st = p.buildTask(&seedEdit, QStringLiteral("u7"));
        const auto sin = st.value(QStringLiteral("inputs")).toObject();
        QVERIFY(sin.contains(QStringLiteral("video")));
        QVERIFY(!sin.contains(QStringLiteral("referenceVideos")));
        QVERIFY(!st.contains(QStringLiteral("width")));
        QCOMPARE(st.value(QStringLiteral("resolution")).toString(), QStringLiteral("720p"));
        QCOMPARE(st.value(QStringLiteral("duration")).toString(), QStringLiteral("auto"));
        QCOMPARE(st.value(QStringLiteral("settings")).toObject().value(QStringLiteral("operation")).toString(), QStringLiteral("edit"));
        QCOMPARE(st.value(QStringLiteral("positivePrompt")).toString(), QStringLiteral("Edit @Video1: Gray marks the change."));

        // Kling 3 Pro takes reference images only for motion control: sheets are not sent.
        Job kling;
        kling.model = QStringLiteral("klingai:kling-video@3-pro");
        kling.request = {{QStringLiteral("capability"), QStringLiteral("video")}, {QStringLiteral("prompt"), QStringLiteral("ride")},
                         {QStringLiteral("refs"), QJsonArray{img, img}}, {QStringLiteral("params"), QJsonObject{{QStringLiteral("duration"), 7}}}};
        const auto kt = p.buildTask(&kling, QStringLiteral("u8"));
        QVERIFY(!kt.value(QStringLiteral("inputs")).toObject().contains(QStringLiteral("referenceImages")));
        QCOMPARE(kt.value(QStringLiteral("duration")).toInt(), 7);
        QCOMPARE(kt.value(QStringLiteral("width")).toInt(), 1920);

        // Kling 3 Omni Pro: references and one frame together, at most 6 references then.
        Job omni;
        omni.model = QStringLiteral("klingai:kling-video@o3-pro");
        QJsonArray eight;
        for (int i = 0; i < 8; ++i)
            eight.append(img);
        omni.request = {{QStringLiteral("capability"), QStringLiteral("video")}, {QStringLiteral("prompt"), QStringLiteral("ride")},
                        {QStringLiteral("refs"), eight},
                        {QStringLiteral("params"), QJsonObject{{QStringLiteral("firstFrame"), img}, {QStringLiteral("lastFrame"), img}}}};
        const auto oin = p.buildTask(&omni, QStringLiteral("u9")).value(QStringLiteral("inputs")).toObject();
        QCOMPARE(oin.value(QStringLiteral("referenceImages")).toArray().size(), 6);
        QCOMPARE(oin.value(QStringLiteral("frameImages")).toArray().size(), 1);
        omni.request.insert(QStringLiteral("params"), QJsonObject{});
        QCOMPARE(p.buildTask(&omni, QStringLiteral("u10")).value(QStringLiteral("inputs")).toObject()
                     .value(QStringLiteral("referenceImages")).toArray().size(), 7);

        // Seedance 2.0 has no edit mode, so it is not offered for edits.
        QVERIFY(!p.models().isEmpty());
        for (const ModelInfo &m : p.models())
            if (m.id == QLatin1String("bytedance:seedance@2.0"))
                QVERIFY(!m.caps.contains(Cap::VideoEdit));

        // An unsupported-size error (as Runware sends it) picks the closest supported size.
        const QString err = QStringLiteral("Unsupported use of width/height parameters. Supported values are: '512x512', '1024x1024', "
                                           "'2048x2048', '632x424', '1264x848', '600x448', '1200x896', '448x600', '896x1200', "
                                           "'384x688', '768x1376', '688x384', '1376x768', '2752x1536', '784x336', '1584x672'.");
        QCOMPARE(RunwareProvider::closestSupportedSize(err, {1344, 768}), QSize(1376, 768));
        QCOMPARE(RunwareProvider::closestSupportedSize(err, {768, 1344}), QSize(768, 1376));
        QCOMPARE(RunwareProvider::closestSupportedSize(err, {1024, 1024}), QSize(1024, 1024));
        QVERIFY(RunwareProvider::closestSupportedSize(QStringLiteral("no sizes"), {1, 1}).isEmpty());
    }
};

QTEST_MAIN(TestMcp)
#include "tst_mcp.moc"
