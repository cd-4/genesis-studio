// SPDX-License-Identifier: MIT
#include "mentionresolver.h"

#include "../core/slug.h"

#include <QJsonArray>
#include <QRegularExpression>

#include <algorithm>

namespace director {

namespace {
QString squash(const QString &s)
{
    QString out;
    for (const QChar c : s)
        if (c.isLetterOrNumber())
            out += c.toLower();
    return out;
}
} // namespace

MentionResolver::MentionResolver(const QList<QJsonObject> &characters)
    : m_characters(characters)
{
}

QString MentionResolver::resolveCharacter(const QString &token) const
{
    const QString t = squash(token);
    if (t.isEmpty())
        return {};
    for (const auto &c : m_characters) {
        if (squash(c.value(QStringLiteral("slug")).toString()) == t
            || squash(c.value(QStringLiteral("name")).toString()) == t)
            return c.value(QStringLiteral("slug")).toString();
    }
    for (const auto &c : m_characters)
        for (const auto &a : c.value(QStringLiteral("aliases")).toArray())
            if (squash(a.toString()) == t)
                return c.value(QStringLiteral("slug")).toString();
    return {};
}

QString MentionResolver::resolveOutfit(const QString &character, const QString &token) const
{
    const QString t = squash(token);
    for (const auto &c : m_characters) {
        if (c.value(QStringLiteral("slug")).toString() != character)
            continue;
        for (const auto &ov : c.value(QStringLiteral("outfits")).toArray()) {
            const auto o = ov.toObject();
            if (squash(o.value(QStringLiteral("slug")).toString()) == t
                || squash(o.value(QStringLiteral("name")).toString()) == t)
                return o.value(QStringLiteral("slug")).toString();
        }
        // Allow prefix matches ("courtroom" -> "courtroom-attire").
        for (const auto &ov : c.value(QStringLiteral("outfits")).toArray()) {
            const auto o = ov.toObject();
            if (!t.isEmpty() && squash(o.value(QStringLiteral("name")).toString()).startsWith(t))
                return o.value(QStringLiteral("slug")).toString();
        }
    }
    return {};
}

QList<Mention> MentionResolver::find(const QString &text) const
{
    QList<Mention> out;
    QList<QPair<int, int>> taken; // ranges already claimed by explicit tags

    static const QRegularExpression tagRe(
        QStringLiteral(R"(@([\p{L}\p{N}_\-]+)(?::([\p{L}\p{N}_\-]+))?)"));
    for (auto it = tagRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        const QString slug = resolveCharacter(m.captured(1));
        if (slug.isEmpty())
            continue;
        Mention mention;
        mention.character = slug;
        mention.outfit = m.hasCaptured(2) ? resolveOutfit(slug, m.captured(2)) : QString();
        mention.start = int(m.capturedStart());
        mention.length = int(m.capturedLength());
        mention.explicitTag = true;
        out << mention;
        taken << qMakePair(mention.start, mention.start + mention.length);
    }

    auto overlaps = [&](int s, int e) {
        return std::any_of(taken.cbegin(), taken.cend(),
                           [&](const auto &r) { return s < r.second && e > r.first; });
    };

    // Implicit names. Longer names first so "Bill Junior" beats "Bill".
    struct Name
    {
        QString text;
        QString slug;
    };
    QList<Name> names;
    for (const auto &c : m_characters) {
        const QString slug = c.value(QStringLiteral("slug")).toString();
        names << Name{c.value(QStringLiteral("name")).toString(), slug};
        for (const auto &a : c.value(QStringLiteral("aliases")).toArray())
            names << Name{a.toString(), slug};
    }
    std::sort(names.begin(), names.end(),
              [](const Name &a, const Name &b) { return a.text.size() > b.text.size(); });
    for (const auto &n : names) {
        if (n.text.trimmed().size() < 2)
            continue;
        const QRegularExpression re(
            QStringLiteral(R"((?<![\p{L}\p{N}@])%1(?![\p{L}\p{N}]))")
                .arg(QRegularExpression::escape(n.text.trimmed())),
            QRegularExpression::CaseInsensitiveOption);
        for (auto it = re.globalMatch(text); it.hasNext();) {
            const auto m = it.next();
            const int s = int(m.capturedStart()), e = int(m.capturedEnd());
            if (overlaps(s, e))
                continue;
            Mention mention;
            mention.character = n.slug;
            mention.start = s;
            mention.length = e - s;
            out << mention;
            taken << qMakePair(s, e);
        }
    }
    std::sort(out.begin(), out.end(),
              [](const Mention &a, const Mention &b) { return a.start < b.start; });
    return out;
}

QList<Mention> MentionResolver::cast(const QString &text) const
{
    QList<Mention> out;
    for (const Mention &m : find(text)) {
        auto it = std::find_if(out.begin(), out.end(),
                               [&](const Mention &x) { return x.character == m.character; });
        if (it == out.end())
            out << m;
        else if (it->outfit.isEmpty() && !m.outfit.isEmpty())
            it->outfit = m.outfit;
    }
    return out;
}

QString MentionResolver::clean(const QString &text) const
{
    QString out = text;
    const auto mentions = find(text);
    for (auto it = mentions.crbegin(); it != mentions.crend(); ++it) {
        if (!it->explicitTag)
            continue;
        QString name;
        for (const auto &c : m_characters)
            if (c.value(QStringLiteral("slug")).toString() == it->character)
                name = c.value(QStringLiteral("name")).toString();
        out.replace(it->start, it->length, name);
    }
    return out;
}

} // namespace director
