// SPDX-License-Identifier: MIT
#pragma once

#include "provider.h"

namespace director {

// Runway: video-to-video editing (Aleph) for graybox edits, and Act-Two character
// performance (a driving video of you acting, applied to a character image) for face mapping.
class RunwayProvider : public Provider
{
    Q_OBJECT
public:
    using Provider::Provider;

    QString id() const override { return QStringLiteral("runway"); }
    QString name() const override { return QStringLiteral("Runway"); }
    QString description() const override;
    QString keyUrl() const override { return QStringLiteral("https://dev.runwayml.com"); }
    QList<ModelInfo> builtInModels() const override;
    bool reportsBalance() const override { return true; }
    void fetchBalance(BalanceCallback done) override;

    void start(Job *job) override;
    void resume(Job *job) override;

private:
    net::Headers headers() const;
    void poll(Job *job);
};

} // namespace director
