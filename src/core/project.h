// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QString>

namespace director {

// A Director project is a plain folder of JSON files and media (see docs/project-format.md).
//
//   project.json                       name, defaults, aspect ratio
//   vibe.json  vibe/refs/*             the vibe injected into every prompt
//   characters/<c>/character.json      + history/*.png (generated sheets)
//   characters/<c>/outfits/<o>/outfit.json  + history/*.png
//   locations/<l>/location.json        + refs/*
//   performances/<p>/performance.json  + the reference video
//   scenes/<s>/scene.json              + takes/<t>.json|.mp4, edits/<e>.json
//   audio/voice/*                      generated speech
//   chat/history.jsonl                 assistant conversation
//   .director/                         cache and job queue (safe to delete)
//
// Paths inside JSON are always relative to the project root.
class Project : public QObject
{
    Q_OBJECT
public:
    static constexpr int SchemaVersion = 1;
    static constexpr auto MetaFile = "project.json";

    explicit Project(QObject *parent = nullptr);

    bool create(const QString &dir, const QString &name, QString *error = nullptr);
    bool open(const QString &dir, QString *error = nullptr);
    void close();
    bool isOpen() const { return !m_root.isEmpty(); }
    QString root() const { return m_root; }
    QString name() const { return m_meta.value(QStringLiteral("name")).toString(); }

    QString abs(const QString &rel) const;
    // Like abs(), but only for paths that resolve inside the project (after following "..",
    // absolute paths and symlinks). Returns an empty string otherwise. Use this for anything
    // that came from JSON before deleting or uploading it: project folders can be shared.
    QString containedAbs(const QString &rel) const;
    bool removeContained(const QString &rel);
    QString rel(const QString &absPath) const;
    // Unique relative path for a new file in `relDir`, e.g. ("characters/bill/history", "png").
    QString newFilePath(const QString &relDir, const QString &ext, const QString &stem = {}) const;
    // Copies (or moves) an external file into the project; returns the relative path.
    QString importFile(const QString &srcAbs, const QString &relDir, bool move = false,
                       const QString &stem = {});

    // project.json -----------------------------------------------------------
    QJsonObject meta() const { return m_meta; }
    void setMeta(const QJsonObject &meta);
    QString defaultModel(const QString &capability) const;
    void setDefaultModel(const QString &capability, const QString &modelKey);

    // vibe ---------------------------------------------------------------------
    QJsonObject vibe() const { return m_vibe; }
    void setVibe(const QJsonObject &vibe);

    // characters + outfits ---------------------------------------------------------
    QList<QJsonObject> characters() const; // each includes an "outfits" array
    QJsonObject character(const QString &slug) const;
    QString addCharacter(const QString &name, const QString &description = {});
    void saveCharacter(const QJsonObject &character); // "outfits" key ignored
    bool removeCharacter(const QString &slug);

    QList<QJsonObject> outfits(const QString &character) const;
    QJsonObject outfit(const QString &character, const QString &slug) const;
    QString addOutfit(const QString &character, const QString &name, const QString &prompt = {});
    void saveOutfit(const QString &character, const QJsonObject &outfit);
    bool removeOutfit(const QString &character, const QString &slug);

    // locations (the "setting" section) ---------------------------------------
    QList<QJsonObject> locations() const;
    QJsonObject location(const QString &slug) const;
    QString addLocation(const QString &name, const QString &description = {});
    void saveLocation(const QJsonObject &location);
    bool removeLocation(const QString &slug);

    // performances (face/body reference videos) -------------------------------------
    QList<QJsonObject> performances() const;
    QJsonObject performance(const QString &slug) const;
    QString addPerformance(const QString &name, const QString &videoAbs);
    void savePerformance(const QJsonObject &performance);
    bool removePerformance(const QString &slug);

    // scenes, takes, edits ---------------------------------------------------------
    QList<QJsonObject> scenes() const; // sorted by "order"; each includes "takes" and "edits"
    QJsonObject scene(const QString &slug) const;
    QString addScene(const QString &title, const QString &description = {});
    void saveScene(const QJsonObject &scene); // "takes"/"edits" keys ignored
    bool removeScene(const QString &slug);
    void moveScene(const QString &slug, int newIndex);

    QList<QJsonObject> takes(const QString &scene) const;
    QJsonObject take(const QString &scene, const QString &id) const;
    // Moves `videoAbs` into scenes/<scene>/takes/ and writes the sidecar. Returns the take id.
    QString addTake(const QString &scene, const QString &videoAbs, QJsonObject sidecar);
    void saveTake(const QString &scene, const QJsonObject &take);
    bool removeTake(const QString &scene, const QString &id);

    QList<QJsonObject> edits(const QString &scene) const;
    QJsonObject edit(const QString &scene, const QString &id) const;
    QString addEdit(const QString &scene, const QString &takeId);
    void saveEdit(const QString &scene, const QJsonObject &edit);
    bool removeEdit(const QString &scene, const QString &id);

    QString lastError() const { return m_lastError; }

signals:
    void changed();
    void opened();
    void closed();

private:
    bool write(const QString &rel, const QJsonObject &obj);
    void loadAll();
    static QString key(const QString &a, const QString &b) { return a + QLatin1Char('/') + b; }
    bool removeDir(const QString &rel);

    QString m_root;
    QString m_lastError;
    QJsonObject m_meta;
    QJsonObject m_vibe;
    QMap<QString, QJsonObject> m_characters;
    QMap<QString, QJsonObject> m_outfits; // "char/outfit"
    QMap<QString, QJsonObject> m_locations;
    QMap<QString, QJsonObject> m_performances;
    QMap<QString, QJsonObject> m_scenes;
    QMap<QString, QJsonObject> m_takes; // "scene/take"
    QMap<QString, QJsonObject> m_edits; // "scene/edit"
};

} // namespace director
