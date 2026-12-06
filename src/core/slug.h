// SPDX-License-Identifier: MIT
#pragma once

#include <QString>
#include <functional>

namespace director {

// "Bill O'Reilly Jr." -> "bill-o-reilly-jr". Never returns an empty string.
QString slugify(const QString &text);

// Returns `slugify(base)`, or `slug-2`, `slug-3`, ... until `taken(slug)` is false.
QString uniqueSlug(const QString &base, const std::function<bool(const QString &)> &taken);

} // namespace director
