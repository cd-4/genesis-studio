// SPDX-License-Identifier: MIT
#include "project.h"

#include "cutlist.h"

#include "jsonio.h"
#include "slug.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>

#include <algorithm>

namespace director {

namespace {
const QString kName = QStringLiteral("name");
const QString kSlug = QStringLiteral("slug");
const QString kId = QStringLiteral("id");
const QString kSchema = QStringLiteral("schemaVersion");

QStringList subdirs(const QString &absDir)
{
    QDir d(absDir);
    return d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
}

QStringList jsonFiles(const QString &absDir)
{
    QDir d(absDir);
    return d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
}

QJsonObject withSchema(QJsonObject o)
{
    o.insert(kSchema, Project::SchemaVersion);
    return o;
}
} // namespace

Project::Project(QObject *parent)
    : QObject(parent)
{
}

bool Project::create(const QString &dir, const QString &name, QString *error)
{
    QDir d(dir);
    if (d.exists() && QFileInfo::exists(d.filePath(QLatin1String(MetaFile)))) {
        if (error)
            *error = tr("A project already exists in %1").arg(dir);
        return false;
    }
    if (!QDir().mkpath(dir)) {
        if (error)
            *error = tr("Cannot create folder %1").arg(dir);
        return false;
    }
    for (const char *sub : {"characters", "locations", "performances", "scenes", "audio/voice",
                            "vibe/refs", "chat", ".director"})
        d.mkpath(QLatin1String(sub));

    QJsonObject meta{
        {kName, name.isEmpty() ? d.dirName() : name},
        {kSchema, SchemaVersion},
        {QStringLiteral("aspectRatio"), QStringLiteral("16:9")},
        {QStringLiteral("defaults"), QJsonObject{}},
        {QStringLiteral("createdAt"), nowIso()},
    };
    QString err;
    if (!writeJsonObject(d.filePath(QLatin1String(MetaFile)), meta, &err)
        || !writeJsonObject(d.filePath(QStringLiteral("vibe.json")),
                            withSchema({{QStringLiteral("text"), QString()},
                                        {QStringLiteral("refs"), QJsonArray()}}),
                            &err)) {
        if (error)
            *error = err;
        return false;
    }
    QFile gitignore(d.filePath(QStringLiteral(".gitignore")));
    if (gitignore.open(QIODevice::WriteOnly))
        gitignore.write(".director/\n");
    return open(dir, error);
}

bool Project::open(const QString &dir, QString *error)
{
    const QString metaPath = QDir(dir).filePath(QLatin1String(MetaFile));
    QString err;
    const auto meta = readJsonObject(metaPath, &err);
    if (meta.isEmpty()) {
        if (error)
            *error = err.isEmpty() ? tr("%1 is not a Genesis Studio project").arg(dir) : err;
        return false;
    }
    if (meta.value(kSchema).toInt(1) > SchemaVersion) {
        if (error)
            *error = tr("This project was made with a newer version of Genesis Studio.");
        return false;
    }
    if (isOpen())
        close();
    m_root = QDir(dir).absolutePath();
    clearHistory();
    m_meta = meta;
    loadAll();
    emit opened();
    emit changed();
    return true;
}

void Project::close()
{
    if (!isOpen())
        return;
    m_root.clear();
    clearHistory();
    m_meta = {};
    m_vibe = {};
    m_characters.clear();
    m_outfits.clear();
    m_locations.clear();
    m_performances.clear();
    m_scenes.clear();
    m_takes.clear();
    m_edits.clear();
    emit closed();
    emit changed();
}

void Project::loadAll()
{
    m_vibe = readJsonObject(abs(QStringLiteral("vibe.json")));
    if (!m_vibe.contains(QStringLiteral("text")))
        m_vibe.insert(QStringLiteral("text"), QString());

    for (const QString &c : subdirs(abs(QStringLiteral("characters")))) {
        auto obj = readJsonObject(abs(QStringLiteral("characters/%1/character.json").arg(c)));
        if (obj.isEmpty())
            continue;
        obj.insert(kSlug, c);
        m_characters.insert(c, obj);
        for (const QString &o : subdirs(abs(QStringLiteral("characters/%1/outfits").arg(c)))) {
            auto oo = readJsonObject(
                abs(QStringLiteral("characters/%1/outfits/%2/outfit.json").arg(c, o)));
            if (oo.isEmpty())
                continue;
            oo.insert(kSlug, o);
            m_outfits.insert(key(c, o), oo);
        }
    }
    for (const QString &l : subdirs(abs(QStringLiteral("locations")))) {
        auto obj = readJsonObject(abs(QStringLiteral("locations/%1/location.json").arg(l)));
        if (obj.isEmpty())
            continue;
        obj.insert(kSlug, l);
        m_locations.insert(l, obj);
    }
    for (const QString &p : subdirs(abs(QStringLiteral("performances")))) {
        auto obj = readJsonObject(abs(QStringLiteral("performances/%1/performance.json").arg(p)));
        if (obj.isEmpty())
            continue;
        obj.insert(kSlug, p);
        m_performances.insert(p, obj);
    }
    for (const QString &s : subdirs(abs(QStringLiteral("scenes")))) {
        auto obj = readJsonObject(abs(QStringLiteral("scenes/%1/scene.json").arg(s)));
        if (obj.isEmpty())
            continue;
        obj.insert(kSlug, s);
        m_scenes.insert(s, obj);
        for (const QString &f : jsonFiles(abs(QStringLiteral("scenes/%1/takes").arg(s)))) {
            auto t = readJsonObject(abs(QStringLiteral("scenes/%1/takes/%2").arg(s, f)));
            if (t.isEmpty())
                continue;
            const QString id = QFileInfo(f).completeBaseName();
            t.insert(kId, id);
            m_takes.insert(key(s, id), t);
        }
        for (const QString &f : jsonFiles(abs(QStringLiteral("scenes/%1/edits").arg(s)))) {
            auto e = readJsonObject(abs(QStringLiteral("scenes/%1/edits/%2").arg(s, f)));
            if (e.isEmpty())
                continue;
            const QString id = QFileInfo(f).completeBaseName();
            e.insert(kId, id);
            m_edits.insert(key(s, id), e);
        }
    }
}

QString Project::abs(const QString &rel) const
{
    if (rel.isEmpty())
        return {};
    if (QDir::isAbsolutePath(rel))
        return rel;
    return QDir(m_root).filePath(rel);
}

QString Project::containedAbs(const QString &rel) const
{
    if (rel.isEmpty() || m_root.isEmpty())
        return {};
    QString path = QDir::cleanPath(QDir(m_root).absoluteFilePath(rel));
    const QFileInfo fi(path);
    if (fi.exists() && !fi.canonicalFilePath().isEmpty())
        path = fi.canonicalFilePath();
    QString root = QFileInfo(m_root).canonicalFilePath();
    if (root.isEmpty())
        root = QDir::cleanPath(m_root);
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    if (!path.startsWith(root + QLatin1Char('/'), cs))
        return {};
    return path;
}

bool Project::removeContained(const QString &rel)
{
    const QString path = containedAbs(rel);
    if (path.isEmpty() || !QFileInfo(path).isFile())
        return false;
    return trash(this->rel(path));
}

QString Project::rel(const QString &absPath) const
{
    if (absPath.isEmpty() || !QDir::isAbsolutePath(absPath))
        return absPath;
    const QString r = QDir(m_root).relativeFilePath(absPath);
    return r.startsWith(QLatin1String("..")) ? absPath : r;
}

QString Project::newFilePath(const QString &relDir, const QString &ext, const QString &stem) const
{
    QDir().mkpath(abs(relDir));
    const QString base = stem.isEmpty() ? timestampId() : slugify(stem);
    const QString cleanExt = ext.startsWith(QLatin1Char('.')) ? ext.mid(1) : ext;
    QString candidate = QStringLiteral("%1/%2.%3").arg(relDir, base, cleanExt);
    for (int i = 2; QFileInfo::exists(abs(candidate)); ++i)
        candidate = QStringLiteral("%1/%2-%3.%4").arg(relDir, base).arg(i).arg(cleanExt);
    return candidate;
}

QString Project::importFile(const QString &srcAbs, const QString &relDir, bool move,
                            const QString &stem)
{
    QFileInfo fi(srcAbs);
    if (!fi.exists()) {
        m_lastError = tr("File not found: %1").arg(srcAbs);
        return {};
    }
    const QString dest = newFilePath(relDir, fi.suffix().isEmpty() ? QStringLiteral("bin") : fi.suffix(),
                                     stem.isEmpty() ? fi.completeBaseName() : stem);
    bool ok = false;
    if (move)
        ok = QFile::rename(srcAbs, abs(dest));
    if (!ok)
        ok = QFile::copy(srcAbs, abs(dest));
    if (ok && move && QFileInfo::exists(srcAbs))
        QFile::remove(srcAbs);
    if (!ok) {
        m_lastError = tr("Cannot copy %1 into the project").arg(srcAbs);
        return {};
    }
    return dest;
}

bool Project::write(const QString &rel, const QJsonObject &obj)
{
    recordBefore(rel);
    QString err;
    const bool ok = writeJsonObject(abs(rel), obj, &err);
    if (!ok)
        m_lastError = err;
    recordAfter(rel);
    return ok;
}

bool Project::removeJsonFile(const QString &rel)
{
    recordBefore(rel);
    const bool ok = QFile::remove(abs(rel));
    recordAfter(rel);
    return ok;
}

bool Project::removeDir(const QString &rel)
{
    if (rel.isEmpty() || rel.contains(QLatin1String("..")))
        return false;
    return trash(rel);
}

bool Project::trash(const QString &rel)
{
    if (rel.isEmpty() || containedAbs(rel).isEmpty() || rel.startsWith(QLatin1String(".director")))
        return false;
    const QString to = QStringLiteral(".director/trash/%1-%2/%3").arg(timestampId()).arg(++m_trashCounter).arg(rel);
    QDir().mkpath(QFileInfo(abs(to)).absolutePath());
    if (!QDir().rename(abs(rel), abs(to))) {
        // Different volume or locked file: fall back to a plain delete (not undoable).
        const QFileInfo fi(abs(rel));
        return fi.isDir() ? QDir(abs(rel)).removeRecursively() : QFile::remove(abs(rel));
    }
    if (!m_replaying)
        openStep().moves.append({rel, to});
    return true;
}

// ---------------------------------------------------------------- undo / redo

Project::Step &Project::openStep()
{
    if (!m_step) {
        m_step = Step{};
        // Everything done during this event-loop turn belongs to the same step.
        QTimer::singleShot(0, this, &Project::endStep);
    }
    return *m_step;
}

void Project::recordBefore(const QString &rel)
{
    if (m_replaying || !isOpen())
        return;
    Step &step = openStep();
    for (const auto &f : step.files)
        if (f.rel == rel)
            return; // keep the oldest "before"
    FileChange c;
    c.rel = rel;
    QFile f(abs(rel));
    if (f.open(QIODevice::ReadOnly))
        c.before = f.readAll();
    step.files.append(c);
}

void Project::recordAfter(const QString &rel)
{
    if (m_replaying || !m_step)
        return;
    for (auto &c : m_step->files) {
        if (c.rel != rel)
            continue;
        QFile f(abs(rel));
        if (f.open(QIODevice::ReadOnly))
            c.after = f.readAll();
        else
            c.after.reset();
    }
}

void Project::setStepLabel(const QString &label)
{
    if (m_replaying || !isOpen())
        return;
    Step &step = openStep();
    if (step.label.isEmpty())
        step.label = label;
}

void Project::endStep()
{
    if (!m_step)
        return;
    Step step = *m_step;
    m_step.reset();
    // Drop no-op file changes (written with identical content).
    step.files.removeIf([](const FileChange &c) { return c.before == c.after; });
    if (step.isEmpty())
        return;
    m_undo.append(step);
    while (m_undo.size() > 200)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();
}

bool Project::canUndo() const
{
    return !m_undo.isEmpty() || (m_step && !m_step->isEmpty());
}

QString Project::undoLabel() const
{
    if (m_step && !m_step->isEmpty())
        return m_step->label;
    return m_undo.isEmpty() ? QString() : m_undo.last().label;
}

void Project::clearHistory()
{
    m_step.reset();
    m_undo.clear();
    m_redo.clear();
    emit historyChanged();
}

void Project::applyStep(const Step &step, bool forward)
{
    m_replaying = true;
    auto writeBytes = [this](const QString &rel, const std::optional<QByteArray> &bytes) {
        if (!bytes) {
            QFile::remove(abs(rel));
            return;
        }
        QDir().mkpath(QFileInfo(abs(rel)).absolutePath());
        QSaveFile f(abs(rel));
        if (f.open(QIODevice::WriteOnly)) {
            f.write(*bytes);
            f.commit();
        }
    };
    if (forward) {
        for (const auto &m : step.moves) {
            QDir().mkpath(QFileInfo(abs(m.to)).absolutePath());
            QDir().rename(abs(m.from), abs(m.to));
        }
        for (const auto &c : step.files)
            writeBytes(c.rel, c.after);
    } else {
        for (auto it = step.files.crbegin(); it != step.files.crend(); ++it)
            writeBytes(it->rel, it->before);
        for (auto it = step.moves.crbegin(); it != step.moves.crend(); ++it) {
            QDir().mkpath(QFileInfo(abs(it->from)).absolutePath());
            QDir().rename(abs(it->to), abs(it->from));
        }
    }
    m_replaying = false;
    reload();
}

bool Project::undo()
{
    endStep();
    if (m_undo.isEmpty())
        return false;
    const Step step = m_undo.takeLast();
    applyStep(step, false);
    m_redo.append(step);
    emit historyChanged();
    return true;
}

bool Project::redo()
{
    endStep();
    if (m_redo.isEmpty())
        return false;
    const Step step = m_redo.takeLast();
    applyStep(step, true);
    m_undo.append(step);
    emit historyChanged();
    return true;
}

void Project::reload()
{
    m_meta = readJsonObject(abs(QLatin1String(MetaFile)));
    m_vibe = {};
    m_characters.clear();
    m_outfits.clear();
    m_locations.clear();
    m_performances.clear();
    m_scenes.clear();
    m_takes.clear();
    m_edits.clear();
    loadAll();
    emit changed();
}

// ---------------------------------------------------------------- meta / vibe

void Project::setMeta(const QJsonObject &meta)
{
    m_meta = meta;
    m_meta.insert(kSchema, SchemaVersion);
    write(QLatin1String(MetaFile), m_meta);
    emit changed();
}

QString Project::defaultModel(const QString &capability) const
{
    return m_meta.value(QStringLiteral("defaults")).toObject().value(capability).toString();
}

void Project::setDefaultModel(const QString &capability, const QString &modelKey)
{
    auto defaults = m_meta.value(QStringLiteral("defaults")).toObject();
    defaults.insert(capability, modelKey);
    m_meta.insert(QStringLiteral("defaults"), defaults);
    setMeta(m_meta);
}

void Project::setVibe(const QJsonObject &vibe)
{
    m_vibe = withSchema(vibe);
    write(QStringLiteral("vibe.json"), m_vibe);
    emit changed();
}

// ---------------------------------------------------------------- characters

QList<QJsonObject> Project::characters() const
{
    QList<QJsonObject> out;
    for (auto it = m_characters.cbegin(); it != m_characters.cend(); ++it)
        out << character(it.key());
    std::sort(out.begin(), out.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a.value(kName).toString().compare(b.value(kName).toString(), Qt::CaseInsensitive) < 0;
    });
    return out;
}

QJsonObject Project::character(const QString &slug) const
{
    auto c = m_characters.value(slug);
    if (c.isEmpty())
        return c;
    QJsonArray arr;
    for (const auto &o : outfits(slug))
        arr.append(o);
    c.insert(QStringLiteral("outfits"), arr);
    return c;
}

QString Project::addCharacter(const QString &name, const QString &description)
{
    const QString slug = uniqueSlug(name, [this](const QString &s) {
        return m_characters.contains(s) || QFileInfo::exists(abs(QStringLiteral("characters/") + s));
    });
    QJsonObject c{{kSlug, slug},
                  {kName, name},
                  {QStringLiteral("description"), description},
                  {QStringLiteral("aliases"), QJsonArray()},
                  {QStringLiteral("sheet"), QString()},
                  {QStringLiteral("history"), QJsonArray()},
                  {QStringLiteral("voice"), QJsonObject()},
                  {QStringLiteral("createdAt"), nowIso()}};
    saveCharacter(c);
    return slug;
}

void Project::saveCharacter(const QJsonObject &character)
{
    const QString slug = character.value(kSlug).toString();
    if (slug.isEmpty())
        return;
    QJsonObject c = character;
    c.remove(QStringLiteral("outfits"));
    m_characters.insert(slug, c);
    c.remove(kSlug);
    write(QStringLiteral("characters/%1/character.json").arg(slug), withSchema(c));
    emit changed();
}

bool Project::removeCharacter(const QString &slug)
{
    if (!m_characters.remove(slug))
        return false;
    for (auto it = m_outfits.begin(); it != m_outfits.end();) {
        if (it.key().startsWith(slug + QLatin1Char('/')))
            it = m_outfits.erase(it);
        else
            ++it;
    }
    removeDir(QStringLiteral("characters/") + slug);
    emit changed();
    return true;
}

QList<QJsonObject> Project::outfits(const QString &character) const
{
    QList<QJsonObject> out;
    const QString prefix = character + QLatin1Char('/');
    for (auto it = m_outfits.cbegin(); it != m_outfits.cend(); ++it)
        if (it.key().startsWith(prefix))
            out << it.value();
    std::sort(out.begin(), out.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a.value(QStringLiteral("createdAt")).toString()
               < b.value(QStringLiteral("createdAt")).toString();
    });
    return out;
}

QJsonObject Project::outfit(const QString &character, const QString &slug) const
{
    return m_outfits.value(key(character, slug));
}

QString Project::addOutfit(const QString &character, const QString &name, const QString &prompt)
{
    if (!m_characters.contains(character))
        return {};
    const QString slug = uniqueSlug(name, [&](const QString &s) {
        return m_outfits.contains(key(character, s));
    });
    saveOutfit(character, {{kSlug, slug},
                           {kName, name},
                           {QStringLiteral("prompt"), prompt},
                           {QStringLiteral("sheet"), QString()},
                           {QStringLiteral("history"), QJsonArray()},
                           {QStringLiteral("createdAt"), nowIso()}});
    return slug;
}

void Project::saveOutfit(const QString &character, const QJsonObject &outfit)
{
    const QString slug = outfit.value(kSlug).toString();
    if (slug.isEmpty() || !m_characters.contains(character))
        return;
    m_outfits.insert(key(character, slug), outfit);
    QJsonObject o = outfit;
    o.remove(kSlug);
    write(QStringLiteral("characters/%1/outfits/%2/outfit.json").arg(character, slug), withSchema(o));
    emit changed();
}

bool Project::removeOutfit(const QString &character, const QString &slug)
{
    if (!m_outfits.remove(key(character, slug)))
        return false;
    removeDir(QStringLiteral("characters/%1/outfits/%2").arg(character, slug));
    emit changed();
    return true;
}

// ---------------------------------------------------------------- locations

QList<QJsonObject> Project::locations() const
{
    auto out = m_locations.values();
    std::sort(out.begin(), out.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a.value(kName).toString().compare(b.value(kName).toString(), Qt::CaseInsensitive) < 0;
    });
    return out;
}

QJsonObject Project::location(const QString &slug) const
{
    return m_locations.value(slug);
}

QString Project::addLocation(const QString &name, const QString &description)
{
    const QString slug = uniqueSlug(name, [this](const QString &s) {
        return m_locations.contains(s) || QFileInfo::exists(abs(QStringLiteral("locations/") + s));
    });
    saveLocation({{kSlug, slug},
                  {kName, name},
                  {QStringLiteral("description"), description},
                  {QStringLiteral("refs"), QJsonArray()},
                  {QStringLiteral("createdAt"), nowIso()}});
    return slug;
}

void Project::saveLocation(const QJsonObject &location)
{
    const QString slug = location.value(kSlug).toString();
    if (slug.isEmpty())
        return;
    m_locations.insert(slug, location);
    QJsonObject o = location;
    o.remove(kSlug);
    write(QStringLiteral("locations/%1/location.json").arg(slug), withSchema(o));
    emit changed();
}

bool Project::removeLocation(const QString &slug)
{
    if (!m_locations.remove(slug))
        return false;
    removeDir(QStringLiteral("locations/") + slug);
    emit changed();
    return true;
}

// ---------------------------------------------------------------- performances

QList<QJsonObject> Project::performances() const
{
    auto out = m_performances.values();
    std::sort(out.begin(), out.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a.value(kName).toString().compare(b.value(kName).toString(), Qt::CaseInsensitive) < 0;
    });
    return out;
}

QJsonObject Project::performance(const QString &slug) const
{
    return m_performances.value(slug);
}

QString Project::addPerformance(const QString &name, const QString &videoAbs)
{
    const QString slug = uniqueSlug(name, [this](const QString &s) {
        return m_performances.contains(s)
               || QFileInfo::exists(abs(QStringLiteral("performances/") + s));
    });
    QString video;
    if (!videoAbs.isEmpty()) {
        video = importFile(videoAbs, QStringLiteral("performances/") + slug, false,
                           QStringLiteral("source"));
        if (video.isEmpty())
            return {};
    }
    savePerformance({{kSlug, slug},
                     {kName, name},
                     {QStringLiteral("video"), video},
                     {QStringLiteral("in"), 0.0},
                     {QStringLiteral("out"), -1.0},
                     {QStringLiteral("character"), QString()},
                     {QStringLiteral("notes"), QString()},
                     {QStringLiteral("createdAt"), nowIso()}});
    return slug;
}

void Project::savePerformance(const QJsonObject &performance)
{
    const QString slug = performance.value(kSlug).toString();
    if (slug.isEmpty())
        return;
    m_performances.insert(slug, performance);
    QJsonObject o = performance;
    o.remove(kSlug);
    write(QStringLiteral("performances/%1/performance.json").arg(slug), withSchema(o));
    emit changed();
}

bool Project::removePerformance(const QString &slug)
{
    if (!m_performances.remove(slug))
        return false;
    removeDir(QStringLiteral("performances/") + slug);
    emit changed();
    return true;
}

// ---------------------------------------------------------------- scenes

QList<QJsonObject> Project::scenes() const
{
    QList<QJsonObject> out;
    for (auto it = m_scenes.cbegin(); it != m_scenes.cend(); ++it)
        out << scene(it.key());
    std::stable_sort(out.begin(), out.end(), [](const QJsonObject &a, const QJsonObject &b) {
        const double oa = a.value(QStringLiteral("order")).toDouble();
        const double ob = b.value(QStringLiteral("order")).toDouble();
        if (oa != ob)
            return oa < ob;
        return a.value(kSlug).toString() < b.value(kSlug).toString();
    });
    return out;
}

QJsonObject Project::scene(const QString &slug) const
{
    auto s = m_scenes.value(slug);
    if (s.isEmpty())
        return s;
    QJsonArray takeArr, editArr;
    for (const auto &t : takes(slug))
        takeArr.append(t);
    for (const auto &e : edits(slug))
        editArr.append(e);
    s.insert(QStringLiteral("takes"), takeArr);
    s.insert(QStringLiteral("edits"), editArr);
    return s;
}

QString Project::addScene(const QString &title, const QString &description)
{
    double maxOrder = 0;
    for (const auto &s : m_scenes)
        maxOrder = std::max(maxOrder, s.value(QStringLiteral("order")).toDouble());
    const QString slug = uniqueSlug(title, [this](const QString &s) {
        return m_scenes.contains(s) || QFileInfo::exists(abs(QStringLiteral("scenes/") + s));
    });
    saveScene({{kSlug, slug},
               {QStringLiteral("title"), title},
               {QStringLiteral("description"), description},
               {QStringLiteral("cast"), QJsonArray()},
               {QStringLiteral("location"), QString()},
               {QStringLiteral("performances"), QJsonArray()},
               {QStringLiteral("dialogue"), QJsonArray()},
               {QStringLiteral("audio"), QJsonArray()},
               {QStringLiteral("model"), QString()},
               {QStringLiteral("params"), QJsonObject()},
               {QStringLiteral("selectedTake"), QString()},
               {QStringLiteral("order"), maxOrder + 1},
               {QStringLiteral("createdAt"), nowIso()}});
    return slug;
}

void Project::saveScene(const QJsonObject &scene)
{
    const QString slug = scene.value(kSlug).toString();
    if (slug.isEmpty())
        return;
    QJsonObject s = scene;
    s.remove(QStringLiteral("takes"));
    s.remove(QStringLiteral("edits"));
    m_scenes.insert(slug, s);
    s.remove(kSlug);
    write(QStringLiteral("scenes/%1/scene.json").arg(slug), withSchema(s));
    emit changed();
}

bool Project::removeScene(const QString &slug)
{
    if (!m_scenes.remove(slug))
        return false;
    const QString prefix = slug + QLatin1Char('/');
    for (auto *map : {&m_takes, &m_edits})
        for (auto it = map->begin(); it != map->end();)
            it = it.key().startsWith(prefix) ? map->erase(it) : std::next(it);
    removeDir(QStringLiteral("scenes/") + slug);
    emit changed();
    return true;
}

void Project::moveScene(const QString &slug, int newIndex)
{
    auto list = scenes();
    const auto it = std::find_if(list.begin(), list.end(), [&](const QJsonObject &s) {
        return s.value(kSlug).toString() == slug;
    });
    if (it == list.end())
        return;
    const QJsonObject moving = *it;
    list.erase(it);
    newIndex = std::clamp(newIndex, 0, int(list.size()));
    list.insert(newIndex, moving);
    for (int i = 0; i < list.size(); ++i) {
        auto s = m_scenes.value(list[i].value(kSlug).toString());
        if (s.value(QStringLiteral("order")).toDouble() != i + 1) {
            s.insert(QStringLiteral("order"), i + 1);
            QJsonObject o = s;
            o.remove(kSlug);
            m_scenes.insert(s.value(kSlug).toString(), s);
            write(QStringLiteral("scenes/%1/scene.json").arg(s.value(kSlug).toString()),
                  withSchema(o));
        }
    }
    emit changed();
}

QList<QJsonObject> Project::takes(const QString &scene) const
{
    QList<QJsonObject> out;
    const QString prefix = scene + QLatin1Char('/');
    for (auto it = m_takes.cbegin(); it != m_takes.cend(); ++it)
        if (it.key().startsWith(prefix))
            out << it.value();
    return out; // ids are take-001, take-002, ... so map order is creation order
}

QJsonObject Project::take(const QString &scene, const QString &id) const
{
    return m_takes.value(key(scene, id));
}

int Project::highestTakeNumber(const QString &scene) const
{
    static const QRegularExpression re(QStringLiteral("^take-(\\d+)"));
    int highest = 0;
    const auto consider = [&](const QString &name) {
        const auto m = re.match(name);
        if (m.hasMatch())
            highest = std::max(highest, m.captured(1).toInt());
    };
    const QString prefix = scene + QLatin1Char('/');
    for (auto it = m_takes.begin(); it != m_takes.end(); ++it)
        if (it.key().startsWith(prefix))
            consider(it.key().mid(prefix.size()));
    const QString takesDir = QStringLiteral("scenes/%1/takes").arg(scene);
    for (const QString &f : QDir(abs(takesDir)).entryList(QDir::Files))
        consider(f);
    // Deleted takes wait in .director/trash/<step>/scenes/<scene>/takes until the undo history goes.
    const QDir trash(abs(QStringLiteral(".director/trash")));
    for (const QString &step : trash.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        for (const QString &f : QDir(trash.filePath(step + QLatin1Char('/') + takesDir)).entryList(QDir::Files))
            consider(f);
    return highest;
}

QString Project::addTake(const QString &scene, const QString &videoAbs, QJsonObject sidecar)
{
    if (!m_scenes.contains(scene))
        return {};
    // Take numbers only go up: a deleted take's number is never given to a newer take. The scene
    // remembers the next number; older projects fall back to the highest number ever used (the
    // takes, their files and the deleted ones waiting in the trash).
    int n = std::max(m_scenes.value(scene).value(QStringLiteral("nextTake")).toInt(1), highestTakeNumber(scene) + 1);
    QString id;
    do {
        id = QStringLiteral("take-%1").arg(n++, 3, 10, QLatin1Char('0'));
    } while (m_takes.contains(key(scene, id))
             || QFileInfo::exists(abs(QStringLiteral("scenes/%1/takes/%2.json").arg(scene, id))));
    QString video;
    if (!videoAbs.isEmpty()) {
        video = importFile(videoAbs, QStringLiteral("scenes/%1/takes").arg(scene), true, id);
        if (video.isEmpty())
            return {};
    }
    sidecar.insert(kId, id);
    sidecar.insert(QStringLiteral("video"), video);
    if (!sidecar.contains(QStringLiteral("createdAt")))
        sidecar.insert(QStringLiteral("createdAt"), nowIso());
    // A take belongs to a cut: the one asked for, else the cut being worked on.
    const auto s = m_scenes.value(scene);
    const QString cut = SceneCuts::indexOf(SceneCuts::list(s), sidecar.value(QStringLiteral("cut")).toString()) >= 0
        ? sidecar.value(QStringLiteral("cut")).toString()
        : SceneCuts::current(s);
    sidecar.insert(QStringLiteral("cut"), cut);
    saveTake(scene, sidecar);
    QJsonObject updated = s;
    if (SceneCuts::find(s, cut).value(QStringLiteral("selectedTake")).toString().isEmpty())
        updated = SceneCuts::choose(s, cut, id);
    updated.insert(QStringLiteral("nextTake"), n);
    saveScene(updated);
    return id;
}

void Project::saveTake(const QString &scene, const QJsonObject &take)
{
    const QString id = take.value(kId).toString();
    if (id.isEmpty())
        return;
    m_takes.insert(key(scene, id), take);
    QJsonObject o = take;
    o.remove(kId);
    write(QStringLiteral("scenes/%1/takes/%2.json").arg(scene, id), withSchema(o));
    emit changed();
}

bool Project::removeTake(const QString &scene, const QString &id)
{
    const auto t = m_takes.take(key(scene, id));
    if (t.isEmpty())
        return false;
    removeJsonFile(QStringLiteral("scenes/%1/takes/%2.json").arg(scene, id));
    const QString video = t.value(QStringLiteral("video")).toString();
    if (!video.isEmpty())
        removeContained(video);
    // If it was its cut's chosen take, the cut's latest remaining take takes its place.
    const auto s = m_scenes.value(scene);
    const QString cut = SceneCuts::of(s, t);
    if (SceneCuts::find(s, cut).value(QStringLiteral("selectedTake")).toString() == id
        || s.value(QStringLiteral("selectedTake")).toString() == id) {
        QString next;
        for (const auto &r : takes(scene))
            if (SceneCuts::of(s, r) == cut)
                next = r.value(kId).toString();
        auto updated = SceneCuts::choose(s, cut, next);
        if (updated.value(QStringLiteral("selectedTake")).toString() == id)
            updated.insert(QStringLiteral("selectedTake"), next);
        saveScene(updated);
    }
    emit changed();
    return true;
}

QList<QJsonObject> Project::edits(const QString &scene) const
{
    QList<QJsonObject> out;
    const QString prefix = scene + QLatin1Char('/');
    for (auto it = m_edits.cbegin(); it != m_edits.cend(); ++it)
        if (it.key().startsWith(prefix))
            out << it.value();
    return out;
}

QJsonObject Project::edit(const QString &scene, const QString &id) const
{
    return m_edits.value(key(scene, id));
}

QString Project::addEdit(const QString &scene, const QString &takeId)
{
    if (!m_scenes.contains(scene))
        return {};
    int n = 1;
    QString id;
    do {
        id = QStringLiteral("edit-%1").arg(n++, 3, 10, QLatin1Char('0'));
    } while (m_edits.contains(key(scene, id)));
    saveEdit(scene, {{kId, id},
                     {QStringLiteral("take"), takeId},
                     {QStringLiteral("instruction"), QString()},
                     {QStringLiteral("tracks"), QJsonArray()},
                     {QStringLiteral("rendered"), QString()},
                     {QStringLiteral("createdAt"), nowIso()}});
    return id;
}

void Project::saveEdit(const QString &scene, const QJsonObject &edit)
{
    const QString id = edit.value(kId).toString();
    if (id.isEmpty())
        return;
    m_edits.insert(key(scene, id), edit);
    QJsonObject o = edit;
    o.remove(kId);
    write(QStringLiteral("scenes/%1/edits/%2.json").arg(scene, id), withSchema(o));
    emit changed();
}

bool Project::removeEdit(const QString &scene, const QString &id)
{
    const auto e = m_edits.take(key(scene, id));
    if (e.isEmpty())
        return false;
    removeJsonFile(QStringLiteral("scenes/%1/edits/%2.json").arg(scene, id));
    const QString rendered = e.value(QStringLiteral("rendered")).toString();
    if (!rendered.isEmpty())
        removeContained(rendered);
    emit changed();
    return true;
}

} // namespace director
