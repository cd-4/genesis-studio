// SPDX-License-Identifier: MIT
#include "templateengine.h"

#include <QList>
#include <QRegularExpression>

namespace director {

namespace {

struct Node
{
    enum Kind { Text, Var, Section, Inverted } kind = Text;
    QString text; // literal text, or the tag name
    QList<Node> children;
};

// Removes the newline after standalone section/comment tags ("{{#x}}\n") and the indentation
// before them, the usual Mustache "standalone tag" rule.
QString stripStandalone(const QString &tmpl)
{
    // A line holding nothing but one section/inverted/closing/comment tag vanishes entirely
    // (indentation and newline); only the tag itself is kept for the parser.
    static const QRegularExpression standalone(QStringLiteral(R"(^[ \t]*(\{\{[#^/!][^}]*\}\})[ \t]*\r?$)"));
    const QStringList lines = tmpl.split(QLatin1Char('\n'));
    QString out;
    out.reserve(tmpl.size());
    for (int i = 0; i < lines.size(); ++i) {
        const auto m = standalone.match(lines[i]);
        if (m.hasMatch()) {
            out += m.captured(1);
            continue;
        }
        out += lines[i];
        if (i + 1 < lines.size())
            out += QLatin1Char('\n');
    }
    return out;
}

bool parse(const QString &src, int &pos, QList<Node> &out, const QString &closing, QString *error)
{
    while (pos < src.size()) {
        const int open = src.indexOf(QLatin1String("{{"), pos);
        if (open < 0) {
            out.append({Node::Text, src.mid(pos), {}});
            pos = src.size();
            break;
        }
        if (open > pos)
            out.append({Node::Text, src.mid(pos, open - pos), {}});
        const int close = src.indexOf(QLatin1String("}}"), open + 2);
        if (close < 0) {
            if (error)
                *error = QStringLiteral("Unclosed tag at offset %1").arg(open);
            return false;
        }
        const QString tag = src.mid(open + 2, close - open - 2).trimmed();
        pos = close + 2;
        if (tag.isEmpty())
            continue;
        const QChar sigil = tag.at(0);
        const QString name = tag.mid(1).trimmed();
        if (sigil == QLatin1Char('!'))
            continue;
        if (sigil == QLatin1Char('/')) {
            if (name != closing) {
                if (error)
                    *error = QStringLiteral("Unexpected {{/%1}}").arg(name);
                return false;
            }
            return true;
        }
        if (sigil == QLatin1Char('#') || sigil == QLatin1Char('^')) {
            Node n{sigil == QLatin1Char('#') ? Node::Section : Node::Inverted, name, {}};
            if (!parse(src, pos, n.children, name, error))
                return false;
            out.append(n);
            continue;
        }
        out.append({Node::Var, tag, {}});
    }
    if (!closing.isEmpty()) {
        if (error)
            *error = QStringLiteral("Missing {{/%1}}").arg(closing);
        return false;
    }
    return true;
}

QVariant lookup(const QList<QVariant> &stack, const QString &name)
{
    if (name == QLatin1String("."))
        return stack.isEmpty() ? QVariant() : stack.last();
    const QStringList parts = name.split(QLatin1Char('.'));
    for (int i = stack.size() - 1; i >= 0; --i) {
        const QVariant &frame = stack.at(i);
        if (frame.typeId() != QMetaType::QVariantMap)
            continue;
        const QVariantMap map = frame.toMap();
        if (!map.contains(parts.first()))
            continue;
        QVariant v = map.value(parts.first());
        for (int p = 1; p < parts.size(); ++p)
            v = v.toMap().value(parts.at(p));
        return v;
    }
    return {};
}

bool truthy(const QVariant &v)
{
    if (!v.isValid() || v.isNull())
        return false;
    switch (v.typeId()) {
    case QMetaType::Bool:
        return v.toBool();
    case QMetaType::QString:
        return !v.toString().trimmed().isEmpty();
    case QMetaType::QVariantList:
        return !v.toList().isEmpty();
    case QMetaType::QStringList:
        return !v.toStringList().isEmpty();
    case QMetaType::QVariantMap:
        return !v.toMap().isEmpty();
    case QMetaType::Int:
    case QMetaType::Double:
    case QMetaType::LongLong:
        return v.toDouble() != 0;
    default:
        return true;
    }
}

QString toText(const QVariant &v)
{
    if (v.typeId() == QMetaType::QStringList)
        return v.toStringList().join(QStringLiteral(", "));
    if (v.typeId() == QMetaType::QVariantList) {
        QStringList parts;
        for (const auto &x : v.toList())
            parts << x.toString();
        return parts.join(QStringLiteral(", "));
    }
    if (v.typeId() == QMetaType::Double) {
        const double d = v.toDouble();
        if (d == double(qint64(d)))
            return QString::number(qint64(d));
    }
    return v.toString();
}

void renderNodes(const QList<Node> &nodes, QList<QVariant> &stack, QString &out)
{
    for (const Node &n : nodes) {
        switch (n.kind) {
        case Node::Text:
            out += n.text;
            break;
        case Node::Var:
            out += toText(lookup(stack, n.text));
            break;
        case Node::Inverted:
            if (!truthy(lookup(stack, n.text)))
                renderNodes(n.children, stack, out);
            break;
        case Node::Section: {
            const QVariant v = lookup(stack, n.text);
            if (!truthy(v))
                break;
            QVariantList items;
            if (v.typeId() == QMetaType::QVariantList)
                items = v.toList();
            else if (v.typeId() == QMetaType::QStringList)
                for (const auto &s : v.toStringList())
                    items << s;
            if (!items.isEmpty()) {
                for (int i = 0; i < items.size(); ++i) {
                    QVariant item = items.at(i);
                    if (item.typeId() == QMetaType::QVariantMap) {
                        auto m = item.toMap();
                        m.insert(QStringLiteral("@index"), i + 1);
                        m.insert(QStringLiteral("@first"), i == 0);
                        m.insert(QStringLiteral("@last"), i == items.size() - 1);
                        item = m;
                    }
                    stack.append(item);
                    renderNodes(n.children, stack, out);
                    stack.removeLast();
                }
            } else {
                stack.append(v);
                renderNodes(n.children, stack, out);
                stack.removeLast();
            }
            break;
        }
        }
    }
}

} // namespace

QString TemplateEngine::render(const QString &tmpl, const QVariantMap &context, QString *error)
{
    const QString src = stripStandalone(tmpl);
    QList<Node> nodes;
    int pos = 0;
    if (!parse(src, pos, nodes, QString(), error))
        return {};
    QList<QVariant> stack{context};
    QString out;
    renderNodes(nodes, stack, out);
    // Collapse runs of 3+ newlines that empty sections leave behind.
    static const QRegularExpression blank(QStringLiteral("\n{3,}"));
    out.replace(blank, QStringLiteral("\n\n"));
    return out.trimmed() + QLatin1Char('\n');
}

} // namespace director
