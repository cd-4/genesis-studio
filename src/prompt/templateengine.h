// SPDX-License-Identifier: MIT
#pragma once

#include <QString>
#include <QVariant>

namespace director {

// A small, logic-less Mustache subset for prompt templates:
//   {{name}} {{a.b.c}} {{.}}           variable (no HTML escaping: prompts are plain text)
//   {{#name}}...{{/name}}               section: repeats for lists, enters maps, shows if truthy
//   {{^name}}...{{/name}}               inverted section: shows if missing/empty/false
//   {{! comment }}                      dropped
// A section tag alone on its line removes that line, so templates stay readable.
class TemplateEngine
{
public:
    static QString render(const QString &tmpl, const QVariantMap &context, QString *error = nullptr);
};

} // namespace director
