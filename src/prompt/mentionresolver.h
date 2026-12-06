// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>

namespace director {

struct Mention
{
    QString character; // character slug
    QString outfit;    // outfit slug, empty = scene default / base sheet
    int start = 0;     // position in the source text
    int length = 0;
    bool explicitTag = false; // written as @Name rather than found as a plain name
};

// Finds characters referenced in free text:
//   @Bill            explicit, by slug, name (spaces removed) or alias
//   @Bill:courtroom  explicit with an outfit (slug or name)
//   Bill             implicit: whole-word, case-insensitive match on name or alias
class MentionResolver
{
public:
    // `characters` are project character objects (with "slug", "name", "aliases", "outfits").
    explicit MentionResolver(const QList<QJsonObject> &characters);

    // Every match, in text order (one character may appear several times).
    QList<Mention> find(const QString &text) const;

    // One entry per character, in order of first appearance. An explicit outfit anywhere wins.
    QList<Mention> cast(const QString &text) const;

    // Replaces @tags with the character's display name, so the model reads natural text.
    QString clean(const QString &text) const;

    QString resolveCharacter(const QString &token) const;
    QString resolveOutfit(const QString &character, const QString &token) const;

private:
    QList<QJsonObject> m_characters;
};

} // namespace director
