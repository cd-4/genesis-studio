// SPDX-License-Identifier: MIT
#include "slug.h"

namespace director {

QString slugify(const QString &text)
{
    const QString normalized = text.normalized(QString::NormalizationForm_KD);
    QString out;
    bool dash = false;
    for (const QChar c : normalized) {
        if (c.isLetterOrNumber() && c.unicode() < 128) {
            out += c.toLower();
            dash = false;
        } else if (c.category() == QChar::Mark_NonSpacing) {
            continue; // drop accents: é -> e
        } else if (!out.isEmpty() && !dash) {
            out += QLatin1Char('-');
            dash = true;
        }
    }
    while (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    if (out.size() > 48)
        out = out.left(48);
    while (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    return out.isEmpty() ? QStringLiteral("untitled") : out;
}

QString uniqueSlug(const QString &base, const std::function<bool(const QString &)> &taken)
{
    const QString root = slugify(base);
    if (!taken(root))
        return root;
    for (int i = 2;; ++i) {
        const QString candidate = QStringLiteral("%1-%2").arg(root).arg(i);
        if (!taken(candidate))
            return candidate;
    }
}

} // namespace director
