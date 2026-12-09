// SPDX-License-Identifier: MIT
#include "promptcomposer.h"

#include "../core/project.h"
#include "mentionresolver.h"
#include "templateengine.h"
#include "templatestore.h"

#include <QFileInfo>
#include <QObject>

namespace director {

namespace {
const QString kSlug = QStringLiteral("slug");
const QString kName = QStringLiteral("name");

QJsonObject refToJson(const RefImage &r)
{
    return {{QStringLiteral("path"), r.path},
            {QStringLiteral("role"), r.role},
            {QStringLiteral("label"), r.label}};
}

// Collects reference images in priority order and hands out "reference image N" numbers,
// stopping at the model's limit.
class RefCollector
{
public:
    RefCollector(PromptBundle &bundle, int max)
        : m_bundle(bundle)
        , m_max(max)
    {
    }

    // Returns the 1-based index, or 0 if the reference was dropped.
    int add(const QString &path, const QString &role, const QString &label)
    {
        if (path.isEmpty())
            return 0;
        for (int i = 0; i < m_bundle.refs.size(); ++i)
            if (m_bundle.refs[i].path == path)
                return i + 1;
        if (m_bundle.refs.size() >= m_max) {
            m_bundle.warnings << (m_max == 0
                ? QObject::tr("Reference \"%1\" was left out: this model takes no reference images, so it works from the prompt alone.").arg(label)
                : QObject::tr("Reference \"%1\" was left out: the model accepts at most %2 reference image(s).").arg(label).arg(m_max));
            return 0;
        }
        m_bundle.refs.append({path, role, label});
        return int(m_bundle.refs.size());
    }

private:
    PromptBundle &m_bundle;
    int m_max;
};
} // namespace

QJsonObject PromptBundle::toJson() const
{
    QJsonArray refArr;
    for (const auto &r : refs)
        refArr.append(refToJson(r));
    return {{QStringLiteral("template"), templateName},
            {QStringLiteral("text"), text},
            {QStringLiteral("refs"), refArr},
            {QStringLiteral("refVideo"), refVideo},
            {QStringLiteral("refVideoRole"), refVideoRole},
            {QStringLiteral("firstFrame"), firstFrame},
            {QStringLiteral("lastFrame"), lastFrame},
            {QStringLiteral("warnings"), QJsonArray::fromStringList(warnings)},
            {QStringLiteral("cast"), cast}};
}

PromptBundle PromptBundle::fromJson(const QJsonObject &o)
{
    PromptBundle b;
    b.templateName = o.value(QStringLiteral("template")).toString();
    b.text = o.value(QStringLiteral("text")).toString();
    for (const auto &v : o.value(QStringLiteral("refs")).toArray()) {
        const auto r = v.toObject();
        b.refs.append({r.value(QStringLiteral("path")).toString(),
                       r.value(QStringLiteral("role")).toString(),
                       r.value(QStringLiteral("label")).toString()});
    }
    b.refVideo = o.value(QStringLiteral("refVideo")).toString();
    b.refVideoRole = o.value(QStringLiteral("refVideoRole")).toString();
    b.firstFrame = o.value(QStringLiteral("firstFrame")).toString();
    b.lastFrame = o.value(QStringLiteral("lastFrame")).toString();
    for (const auto &w : o.value(QStringLiteral("warnings")).toArray())
        b.warnings << w.toString();
    b.cast = o.value(QStringLiteral("cast")).toArray();
    return b;
}

PromptComposer::PromptComposer(const Project &project, const TemplateStore &templates)
    : m_project(project)
    , m_templates(templates)
{
}

QString PromptComposer::render(const QString &templateName, const QVariantMap &ctx,
                               PromptBundle &bundle) const
{
    bundle.templateName = templateName;
    const QString tmpl = m_templates.load(templateName);
    if (tmpl.isEmpty()) {
        bundle.warnings << QObject::tr("Template %1 not found.").arg(templateName);
        return {};
    }
    QString error;
    const QString out = TemplateEngine::render(tmpl, ctx, &error);
    if (!error.isEmpty())
        bundle.warnings << QObject::tr("Template %1: %2").arg(templateName, error);
    return out;
}

QString PromptComposer::vibeText(const QJsonObject &scene) const
{
    QString vibe = m_project.vibe().value(QStringLiteral("text")).toString().trimmed();
    const QString extra = scene.value(QStringLiteral("vibeExtra")).toString().trimmed();
    if (!extra.isEmpty())
        vibe = vibe.isEmpty() ? extra : vibe + QStringLiteral("\n") + extra;
    return vibe;
}

QString PromptComposer::sheetFor(const QString &character, const QString &outfit) const
{
    if (!outfit.isEmpty()) {
        const QString s = m_project.outfit(character, outfit).value(QStringLiteral("sheet")).toString();
        if (!s.isEmpty())
            return s;
    }
    return m_project.character(character).value(QStringLiteral("sheet")).toString();
}

QJsonArray PromptComposer::resolveCast(const QJsonObject &scene) const
{
    QJsonArray out;
    QStringList seen;
    for (const auto &v : scene.value(QStringLiteral("cast")).toArray()) {
        const auto row = v.toObject();
        const QString c = row.value(QStringLiteral("character")).toString();
        if (c.isEmpty() || seen.contains(c) || m_project.character(c).isEmpty())
            continue;
        seen << c;
        out.append(QJsonObject{{QStringLiteral("character"), c},
                               {QStringLiteral("outfit"), row.value(QStringLiteral("outfit")).toString()},
                               {QStringLiteral("source"), QStringLiteral("cast")}});
    }
    const MentionResolver resolver(m_project.characters());
    // Mentions in the scene description and in the shot (a cut's description) both count.
    const QString text = scene.value(QStringLiteral("description")).toString() + QLatin1Char('\n') + scene.value(QStringLiteral("shot")).toString();
    for (const Mention &m : resolver.cast(text)) {
        const int idx = int(seen.indexOf(m.character));
        if (idx >= 0) {
            auto row = out[idx].toObject();
            if (row.value(QStringLiteral("outfit")).toString().isEmpty() && !m.outfit.isEmpty()) {
                row.insert(QStringLiteral("outfit"), m.outfit);
                out[idx] = row;
            }
            continue;
        }
        seen << m.character;
        out.append(QJsonObject{{QStringLiteral("character"), m.character},
                               {QStringLiteral("outfit"), m.outfit},
                               {QStringLiteral("source"), QStringLiteral("mention")}});
    }
    for (int i = 0; i < out.size(); ++i) {
        auto row = out[i].toObject();
        row.insert(kName, m_project.character(row.value(QStringLiteral("character")).toString())
                              .value(kName)
                              .toString());
        out[i] = row;
    }
    return out;
}

PromptBundle PromptComposer::composeScene(const QJsonObject &scene, const ModelLimits &limits) const
{
    PromptBundle b;
    RefCollector refs(b, limits.maxRefImages);
    const MentionResolver resolver(m_project.characters());
    b.cast = resolveCast(scene);

    // 1. Character sheets (highest priority).
    QVariantList cast;
    for (const auto &v : b.cast) {
        const auto row = v.toObject();
        const QString cslug = row.value(QStringLiteral("character")).toString();
        const QString oslug = row.value(QStringLiteral("outfit")).toString();
        const auto ch = m_project.character(cslug);
        const auto of = oslug.isEmpty() ? QJsonObject() : m_project.outfit(cslug, oslug);
        QVariantMap entry{{kName, ch.value(kName).toString()},
                          {QStringLiteral("description"), ch.value(QStringLiteral("description")).toString().trimmed()}};
        QString outfitText = of.value(QStringLiteral("prompt")).toString().trimmed();
        if (outfitText.isEmpty())
            outfitText = of.value(kName).toString();
        if (!outfitText.isEmpty())
            entry.insert(QStringLiteral("outfit"), outfitText);
        const QString sheet = sheetFor(cslug, oslug);
        QString label = ch.value(kName).toString();
        if (!of.isEmpty())
            label += QStringLiteral(" (%1)").arg(of.value(kName).toString());
        if (sheet.isEmpty()) {
            b.warnings << QObject::tr("%1 has no character sheet yet, so the model only gets a text description.").arg(label);
        } else {
            if (!oslug.isEmpty() && of.value(QStringLiteral("sheet")).toString().isEmpty())
                b.warnings << QObject::tr("Outfit sheet for %1 not generated; using the base sheet.").arg(label);
            if (const int idx = refs.add(sheet, QStringLiteral("character"), label))
                entry.insert(QStringLiteral("refIndex"), idx);
        }
        cast << entry;
    }

    // 2. Location references.
    QVariantMap ctx;
    const QString locSlug = scene.value(QStringLiteral("location")).toString();
    const auto loc = locSlug.isEmpty() ? QJsonObject() : m_project.location(locSlug);
    if (!loc.isEmpty()) {
        QStringList indices;
        const auto locRefs = loc.value(QStringLiteral("refs")).toArray();
        for (int i = 0; i < locRefs.size(); ++i) {
            const int idx = refs.add(locRefs[i].toString(), QStringLiteral("location"),
                                     QStringLiteral("%1 #%2").arg(loc.value(kName).toString()).arg(i + 1));
            if (idx)
                indices << QString::number(idx);
        }
        ctx.insert(QStringLiteral("location"),
                   QVariantMap{{kName, loc.value(kName).toString()},
                               {QStringLiteral("description"), loc.value(QStringLiteral("description")).toString().trimmed()},
                               {QStringLiteral("refIndices"), indices.join(QStringLiteral(", "))}});
    }

    // 3. Performances: reference video if the model takes one, else extracted pose frames.
    QVariantList performances;
    for (const auto &v : scene.value(QStringLiteral("performances")).toArray()) {
        const auto row = v.toObject();
        const auto perf = m_project.performance(row.value(QStringLiteral("performance")).toString());
        if (perf.isEmpty())
            continue;
        const QString who = m_project.character(row.value(QStringLiteral("character")).toString())
                                .value(kName)
                                .toString();
        const QString whoText = who.isEmpty() ? QObject::tr("The main character") : who;
        if (limits.acceptsRefVideo && b.refVideo.isEmpty()) {
            b.refVideo = perf.value(QStringLiteral("video")).toString();
            b.refVideoRole = QStringLiteral("performance");
            performances << QVariantMap{{QStringLiteral("character"), whoText},
                                        {QStringLiteral("source"), QObject::tr("the attached reference video")}};
            continue;
        }
        QStringList idx;
        for (const auto &f : perf.value(QStringLiteral("frames")).toArray()) {
            if (const int i = refs.add(f.toString(), QStringLiteral("pose"),
                                       QObject::tr("%1 pose").arg(perf.value(kName).toString())))
                idx << QString::number(i);
        }
        if (!idx.isEmpty()) {
            performances << QVariantMap{{QStringLiteral("character"), whoText},
                                        {QStringLiteral("source"), QObject::tr("the poses in reference image(s) %1").arg(idx.join(QStringLiteral(", ")))}};
        } else {
            b.warnings << QObject::tr("Performance \"%1\" was not sent: this model does not accept a reference video. Extract pose frames to use it.")
                              .arg(perf.value(kName).toString());
        }
    }

    // 4. Vibe reference images (lowest priority).
    for (const auto &r : m_project.vibe().value(QStringLiteral("refs")).toArray())
        refs.add(r.toString(), QStringLiteral("vibe"), QObject::tr("Vibe reference"));

    QVariantList dialogue;
    for (const auto &v : scene.value(QStringLiteral("dialogue")).toArray()) {
        const auto d = v.toObject();
        const QString line = d.value(QStringLiteral("line")).toString().trimmed();
        if (line.isEmpty())
            continue;
        dialogue << QVariantMap{{QStringLiteral("character"),
                                 m_project.character(d.value(QStringLiteral("character")).toString()).value(kName).toString()},
                                {QStringLiteral("line"), line}};
    }

    // 5. First / last frame control.
    const auto params = scene.value(QStringLiteral("params")).toObject();
    b.firstFrame = params.value(QStringLiteral("firstFrame")).toString();
    b.lastFrame = params.value(QStringLiteral("lastFrame")).toString();
    if (!b.firstFrame.isEmpty() && !limits.firstFrame) {
        b.warnings << QObject::tr("This model cannot start on a given first frame; it will be ignored.");
        b.firstFrame.clear();
    }
    if (!b.lastFrame.isEmpty() && !limits.lastFrame) {
        b.warnings << QObject::tr("This model cannot end on a given last frame; it will be ignored.");
        b.lastFrame.clear();
    }
    ctx.insert(QStringLiteral("startFrame"), !b.firstFrame.isEmpty());
    ctx.insert(QStringLiteral("endFrame"), !b.lastFrame.isEmpty());
    ctx.insert(QStringLiteral("hasFrames"), !b.firstFrame.isEmpty() || !b.lastFrame.isEmpty());

    ctx.insert(QStringLiteral("vibe"), vibeText(scene));
    ctx.insert(QStringLiteral("cast"), cast);
    ctx.insert(QStringLiteral("scene"), resolver.clean(scene.value(QStringLiteral("description")).toString().trimmed()));
    ctx.insert(QStringLiteral("shot"), resolver.clean(scene.value(QStringLiteral("shot")).toString().trimmed()));
    ctx.insert(QStringLiteral("dialogue"), dialogue);
    ctx.insert(QStringLiteral("hasDialogue"), !dialogue.isEmpty());
    ctx.insert(QStringLiteral("performances"), performances);
    ctx.insert(QStringLiteral("hasPerformances"), !performances.isEmpty());

    if (scene.value(QStringLiteral("description")).toString().trimmed().isEmpty()
        && scene.value(QStringLiteral("shot")).toString().trimmed().isEmpty())
        b.warnings << QObject::tr("The scene has no description.");
    if (vibeText(scene).isEmpty())
        b.warnings << QObject::tr("No vibe is set for this project.");

    const QString tmpl = scene.value(QStringLiteral("template")).toString();
    b.text = render(tmpl.isEmpty() ? QStringLiteral("scene.video.tmpl") : tmpl, ctx, b);
    return b;
}

PromptBundle PromptComposer::composeCharacterSheet(const QString &character, const ModelLimits &limits) const
{
    PromptBundle b;
    RefCollector refs(b, limits.maxRefImages);
    const auto ch = m_project.character(character);
    if (ch.isEmpty()) {
        b.warnings << QObject::tr("Unknown character %1").arg(character);
        return b;
    }
    if (ch.value(QStringLiteral("description")).toString().trimmed().isEmpty())
        b.warnings << QObject::tr("Describe how %1 looks first.").arg(ch.value(kName).toString());
    // Optional user-supplied inspiration images for the character.
    for (const auto &r : ch.value(QStringLiteral("inspiration")).toArray())
        refs.add(r.toString(), QStringLiteral("inspiration"), QObject::tr("Inspiration"));
    for (const auto &r : m_project.vibe().value(QStringLiteral("refs")).toArray())
        refs.add(r.toString(), QStringLiteral("vibe"), QObject::tr("Vibe reference"));
    b.cast.append(QJsonObject{{QStringLiteral("character"), character}, {kName, ch.value(kName)}});
    b.text = render(QStringLiteral("character.sheet.tmpl"),
                    {{QStringLiteral("vibe"), vibeText()},
                     {kName, ch.value(kName).toString()},
                     {QStringLiteral("description"), ch.value(QStringLiteral("description")).toString().trimmed()}},
                    b);
    return b;
}

PromptBundle PromptComposer::composeOutfit(const QString &character, const QString &outfit,
                                           const ModelLimits &limits) const
{
    PromptBundle b;
    RefCollector refs(b, limits.maxRefImages);
    const auto ch = m_project.character(character);
    const auto of = m_project.outfit(character, outfit);
    if (ch.isEmpty() || of.isEmpty()) {
        b.warnings << QObject::tr("Unknown character or outfit.");
        return b;
    }
    const QString base = ch.value(QStringLiteral("sheet")).toString();
    if (base.isEmpty())
        b.warnings << QObject::tr("Generate or import %1's base sheet first: outfits are edits of it.").arg(ch.value(kName).toString());
    else
        refs.add(base, QStringLiteral("character"), ch.value(kName).toString());
    QString outfitText = of.value(QStringLiteral("prompt")).toString().trimmed();
    if (outfitText.isEmpty())
        outfitText = of.value(kName).toString();
    b.cast.append(QJsonObject{{QStringLiteral("character"), character},
                              {QStringLiteral("outfit"), outfit},
                              {kName, ch.value(kName)}});
    b.text = render(QStringLiteral("character.outfit.tmpl"),
                    {{QStringLiteral("vibe"), vibeText()},
                     {kName, ch.value(kName).toString()},
                     {QStringLiteral("outfit"), outfitText}},
                    b);
    return b;
}

PromptBundle PromptComposer::composeLocation(const QString &location, const ModelLimits &limits) const
{
    PromptBundle b;
    RefCollector refs(b, limits.maxRefImages);
    const auto loc = m_project.location(location);
    if (loc.isEmpty()) {
        b.warnings << QObject::tr("Unknown location %1").arg(location);
        return b;
    }
    for (const auto &r : m_project.vibe().value(QStringLiteral("refs")).toArray())
        refs.add(r.toString(), QStringLiteral("vibe"), QObject::tr("Vibe reference"));
    b.text = render(QStringLiteral("location.image.tmpl"),
                    {{QStringLiteral("vibe"), vibeText()},
                     {kName, loc.value(kName).toString()},
                     {QStringLiteral("description"), loc.value(QStringLiteral("description")).toString().trimmed()}},
                    b);
    return b;
}

PromptBundle PromptComposer::composeGrayboxEdit(const QJsonObject &scene, const QJsonObject &edit,
                                                const QString &maskedVideo, const ModelLimits &limits) const
{
    PromptBundle b;
    RefCollector refs(b, limits.maxRefImages);
    b.refVideo = maskedVideo;
    b.refVideoRole = QStringLiteral("graybox");
    if (!limits.acceptsRefVideo)
        b.warnings << QObject::tr("The selected model does not accept an input video, so it cannot edit a grayboxed take.");
    b.cast = resolveCast(scene);
    QVariantList cast;
    for (const auto &v : b.cast) {
        const auto row = v.toObject();
        const QString c = row.value(QStringLiteral("character")).toString();
        QVariantMap entry{{kName, row.value(kName).toString()}};
        if (const int idx = refs.add(sheetFor(c, row.value(QStringLiteral("outfit")).toString()),
                                     QStringLiteral("character"), row.value(kName).toString()))
            entry.insert(QStringLiteral("refIndex"), idx);
        cast << entry;
    }
    const QString instruction = edit.value(QStringLiteral("instruction")).toString().trimmed();
    if (instruction.isEmpty())
        b.warnings << QObject::tr("Describe what should appear in the gray regions.");
    const MentionResolver resolver(m_project.characters());
    b.text = render(QStringLiteral("edit.graybox.tmpl"),
                    {{QStringLiteral("vibe"), vibeText(scene)},
                     {QStringLiteral("instruction"), resolver.clean(instruction)},
                     {QStringLiteral("cast"), cast},
                     {QStringLiteral("hasCast"), !cast.isEmpty()}},
                    b);
    return b;
}

PromptBundle PromptComposer::composeExtend(const QJsonObject &scene, const QString &takeVideo,
                                           const QString &instruction, const ModelLimits &limits) const
{
    PromptBundle b;
    RefCollector refs(b, limits.maxRefImages);
    b.refVideo = takeVideo;
    b.refVideoRole = QStringLiteral("extend");
    if (!limits.acceptsRefVideo)
        b.warnings << QObject::tr("The selected model does not take an input video, so it cannot extend this clip.");
    b.cast = resolveCast(scene);
    QVariantList cast;
    for (const auto &v : b.cast) {
        const auto row = v.toObject();
        QVariantMap entry{{kName, row.value(kName).toString()}};
        if (const int idx = refs.add(sheetFor(row.value(QStringLiteral("character")).toString(), row.value(QStringLiteral("outfit")).toString()),
                                     QStringLiteral("character"), row.value(kName).toString()))
            entry.insert(QStringLiteral("refIndex"), idx);
        cast << entry;
    }
    const MentionResolver resolver(m_project.characters());
    const QString what = resolver.clean(instruction.trimmed());
    b.text = render(QStringLiteral("extend.video.tmpl"),
                    {{QStringLiteral("vibe"), vibeText(scene)},
                     {QStringLiteral("instruction"), what},
                     {QStringLiteral("scene"), resolver.clean(scene.value(QStringLiteral("description")).toString().trimmed())},
                     {QStringLiteral("cast"), cast},
                     {QStringLiteral("hasCast"), !cast.isEmpty()}},
                    b);
    return b;
}

QString PromptComposer::chatSystemPrompt(const QString &currentScene) const
{
    QVariantList chars, locs, scenes;
    for (const auto &c : m_project.characters()) {
        QStringList outfits;
        for (const auto &o : c.value(QStringLiteral("outfits")).toArray())
            outfits << QStringLiteral("%1 (id: %2)").arg(o.toObject().value(kName).toString(),
                                                        o.toObject().value(kSlug).toString());
        chars << QVariantMap{{kName, c.value(kName).toString()},
                             {kSlug, c.value(kSlug).toString()},
                             {QStringLiteral("outfits"), outfits.join(QStringLiteral(", "))},
                             {QStringLiteral("description"), c.value(QStringLiteral("description")).toString()}};
    }
    for (const auto &l : m_project.locations())
        locs << QVariantMap{{kName, l.value(kName).toString()},
                            {kSlug, l.value(kSlug).toString()},
                            {QStringLiteral("description"), l.value(QStringLiteral("description")).toString()}};
    for (const auto &s : m_project.scenes())
        scenes << QVariantMap{{QStringLiteral("title"), s.value(QStringLiteral("title")).toString()},
                              {kSlug, s.value(kSlug).toString()},
                              {QStringLiteral("description"), s.value(QStringLiteral("description")).toString()}};
    PromptBundle scratch;
    return render(QStringLiteral("chat.system.tmpl"),
                  {{QStringLiteral("project"), m_project.name()},
                   {QStringLiteral("vibe"), vibeText()},
                   {QStringLiteral("characters"), chars},
                   {QStringLiteral("locations"), locs},
                   {QStringLiteral("scenes"), scenes},
                   {QStringLiteral("currentScene"), currentScene}},
                  scratch);
}

} // namespace director
