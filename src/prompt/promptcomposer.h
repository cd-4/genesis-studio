// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace director {

class Project;
class TemplateStore;

struct RefImage
{
    QString path;  // relative to the project root
    QString role;  // "character", "location", "pose", "vibe", "source"
    QString label; // human readable, e.g. "Bill (Courtroom)"
};

// Everything that is sent for one generation. Saved with the result so it can be reproduced.
struct PromptBundle
{
    QString templateName;
    QString text;
    QList<RefImage> refs; // ordered: refs[0] is "reference image 1"
    QString refVideo;     // relative path, optional
    QString refVideoRole; // "performance", "graybox", "extend"
    QString firstFrame;   // relative path: the video must start on this image
    QString lastFrame;    // relative path: the video must end on this image
    QStringList warnings;
    QJsonArray cast; // [{character, outfit, name}]

    QJsonObject toJson() const;
    static PromptBundle fromJson(const QJsonObject &o);
};

struct ModelLimits
{
    int maxRefImages = 8;
    bool acceptsRefVideo = false;
    bool firstFrame = true;
    bool lastFrame = true;
};

// Turns project data and a template into a PromptBundle. Pure: never touches the network.
class PromptComposer
{
public:
    PromptComposer(const Project &project, const TemplateStore &templates);

    // Main video prompt (VIBE / CHARACTERS / SETTING / SCENE).
    PromptBundle composeScene(const QJsonObject &scene, const ModelLimits &limits) const;
    // Character sheet for the base look.
    PromptBundle composeCharacterSheet(const QString &character, const ModelLimits &limits) const;
    // Outfit variant: edits the base sheet.
    PromptBundle composeOutfit(const QString &character, const QString &outfit,
                               const ModelLimits &limits) const;
    PromptBundle composeLocation(const QString &location, const ModelLimits &limits) const;
    // Graybox edit of a take; `maskedVideo` is the rendered gray video (relative path).
    PromptBundle composeGrayboxEdit(const QJsonObject &scene, const QJsonObject &edit,
                                    const QString &maskedVideo, const ModelLimits &limits) const;
    // Continue `take` (relative video path) with what should happen next.
    PromptBundle composeExtend(const QJsonObject &scene, const QString &takeVideo, const QString &instruction,
                               const ModelLimits &limits) const;
    QString chatSystemPrompt(const QString &currentScene = {}) const;

    // The effective cast of a scene: explicit cast rows merged with @mentions/names in the text.
    QJsonArray resolveCast(const QJsonObject &scene) const;
    // Sheet to use for a character in an outfit (outfit sheet, else base sheet). Relative path.
    QString sheetFor(const QString &character, const QString &outfit) const;
    QString vibeText(const QJsonObject &scene = {}) const;

private:
    QString render(const QString &templateName, const QVariantMap &ctx, PromptBundle &bundle) const;

    const Project &m_project;
    const TemplateStore &m_templates;
};

} // namespace director
