// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace director {

namespace Cap {
inline const QString Chat = QStringLiteral("chat");
inline const QString Image = QStringLiteral("image");         // text (+ optional refs) -> image
inline const QString ImageEdit = QStringLiteral("imageEdit"); // image + instruction -> image
inline const QString Video = QStringLiteral("video");         // text (+ refs) -> video
inline const QString VideoEdit = QStringLiteral("videoEdit"); // input video + instruction -> video
inline const QString MotionRef = QStringLiteral("motionRef"); // driving performance video -> video
inline const QString VideoExtend = QStringLiteral("videoExtend"); // continue an existing clip
inline const QString Voice = QStringLiteral("voice");         // text -> speech
inline const QString Stt = QStringLiteral("stt");             // speech -> text
inline QStringList all() { return {Chat, Image, ImageEdit, Video, VideoEdit, VideoExtend, MotionRef, Voice, Stt}; }
} // namespace Cap

struct ModelInfo
{
    QString provider;
    QString id;
    QString name;
    QStringList caps;
    int maxRefImages = 0;
    bool acceptsRefVideo = false;
    QStringList aspectRatios;
    QList<int> durations; // seconds; empty = provider default
    QString notes;
    bool custom = false; // added by the user
    bool firstFrame = false; // can start the video on a given image
    bool lastFrame = false;  // can end the video on a given image

    ModelInfo &frames(bool first, bool last)
    {
        firstFrame = first;
        lastFrame = last;
        return *this;
    }

    QString key() const { return provider + QLatin1Char(':') + id; }
    bool has(const QString &cap) const { return caps.contains(cap); }
    QJsonObject toJson() const;
    static ModelInfo fromJson(const QJsonObject &o);
};

// "provider:model/id" -> {"provider", "model/id"}
inline QPair<QString, QString> splitModelKey(const QString &key)
{
    const int i = key.indexOf(QLatin1Char(':'));
    return i < 0 ? qMakePair(QString(), key) : qMakePair(key.left(i), key.mid(i + 1));
}

} // namespace director
