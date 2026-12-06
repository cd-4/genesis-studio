// SPDX-License-Identifier: MIT
#include "media/mediaservice.h"

#include <QDir>
#include <QImage>
#include <QJsonArray>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace director;

namespace {
bool waitTask(MediaTask *t, int ms = 120000)
{
    if (!t->isDone()) {
        QSignalSpy spy(t, &MediaTask::finished);
        spy.wait(ms);
    }
    if (!t->succeeded())
        qWarning() << "media task failed:" << t->error();
    return t->succeeded();
}
} // namespace

class TestMedia : public QObject
{
    Q_OBJECT
    QTemporaryDir m_tmp;
    MediaService m_media;
    QString m_clip;

private slots:
    void initTestCase()
    {
        if (!MediaService::available())
            QSKIP("ffmpeg/ffprobe not installed");
        m_clip = m_tmp.filePath(QStringLiteral("clip.mp4"));
        QVERIFY(waitTask(m_media.testVideo(m_clip, 2, 320, 180)));
    }

    void probe()
    {
        const auto info = m_media.probe(m_clip);
        QVERIFY2(info.ok, qPrintable(info.error));
        QCOMPARE(info.width, 320);
        QCOMPARE(info.height, 180);
        QVERIFY(info.hasAudio);
        QVERIFY(qAbs(info.duration - 2.0) < 0.2);
        QVERIFY(qAbs(info.fps - 24) < 0.5);
        QVERIFY(!m_media.probe(m_tmp.filePath(QStringLiteral("missing.mp4"))).ok);
    }

    void thumbnail()
    {
        const QString png = m_tmp.filePath(QStringLiteral("thumb.png"));
        QVERIFY(m_media.thumbnail(m_clip, png, 0.5, 160));
        QCOMPARE(QImage(png).width(), 160);
    }

    void grayboxRender()
    {
        GrayTrack cover;
        cover.id = QStringLiteral("c");
        cover.keys = {{0, QRectF(0.25, 0.25, 0.5, 0.5)}};
        const QString out = m_tmp.filePath(QStringLiteral("gray.mp4"));
        QVERIFY(waitTask(m_media.renderGraybox(m_clip, {cover}, out)));
        const auto info = m_media.probe(out);
        QVERIFY(info.ok);
        QCOMPARE(info.width, 320);
        QVERIFY(info.hasAudio); // audio is carried over
        // The center of a frame must be mid-gray.
        const QString png = m_tmp.filePath(QStringLiteral("gray.png"));
        QVERIFY(m_media.thumbnail(out, png, 1.0, 320));
        const QColor c = QImage(png).pixelColor(160, 90);
        QVERIFY2(qAbs(c.red() - 128) < 10 && qAbs(c.green() - 128) < 10 && qAbs(c.blue() - 128) < 10,
                 qPrintable(QStringLiteral("center pixel %1").arg(c.name())));
    }

    void extractFrames()
    {
        const QString dir = m_tmp.filePath(QStringLiteral("frames"));
        QVERIFY(waitTask(m_media.extractFrames(m_clip, 3, 0, -1, dir)));
        QCOMPARE(QDir(dir).entryList({QStringLiteral("*.png")}).size(), 3);
    }

    void exportTimeline()
    {
        const QString other = m_tmp.filePath(QStringLiteral("other.mp4"));
        QVERIFY(waitTask(m_media.testVideo(other, 1, 640, 640))); // different size and aspect
        const QString out = m_tmp.filePath(QStringLiteral("film.mp4"));
        QJsonArray clips{QJsonObject{{QStringLiteral("path"), m_clip}, {QStringLiteral("in"), 0.5}, {QStringLiteral("out"), 1.5}},
                         QJsonObject{{QStringLiteral("path"), other}, {QStringLiteral("in"), 0.0}, {QStringLiteral("out"), -1.0}}};
        QJsonArray voice{QJsonObject{{QStringLiteral("path"), other}, {QStringLiteral("start"), 0.2}}};
        QVERIFY(waitTask(m_media.exportTimeline(clips, voice, out, 640, 360, 24)));
        const auto info = m_media.probe(out);
        QVERIFY(info.ok);
        QCOMPARE(info.width, 640);
        QCOMPARE(info.height, 360);
        QVERIFY(info.hasAudio);
        QVERIFY2(qAbs(info.duration - 2.0) < 0.25, qPrintable(QString::number(info.duration)));
    }

    void missingFfmpegFailsGracefully()
    {
        MediaTask *t = m_media.renderGraybox(m_tmp.filePath(QStringLiteral("nope.mp4")), {}, m_tmp.filePath(QStringLiteral("x.mp4")));
        QVERIFY(!waitTask(t, 5000));
    }
};

QTEST_MAIN(TestMedia)
#include "tst_media.moc"
