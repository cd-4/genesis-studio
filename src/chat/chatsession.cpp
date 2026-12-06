// SPDX-License-Identifier: MIT
#include "chatsession.h"

#include "../core/jsonio.h"
#include "../providers/provider.h"
#include "../providers/providerregistry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>

namespace director {

namespace {
constexpr int kMaxToolRounds = 8;
}

ChatSession::ChatSession(ProviderRegistry *registry, QObject *parent)
    : QObject(parent)
    , m_registry(registry)
{
}

void ChatSession::setHistoryFile(const QString &path)
{
    stop();
    m_inflight = 0;
    // Record unanswered confirmations as declined so the saved history stays valid.
    declineAllPending();
    m_historyFile = path;
    m_messages = {};
    m_pending = {};
    m_streaming.clear();
    m_error.clear();
    QFile f(path);
    if (!path.isEmpty() && f.open(QIODevice::ReadOnly)) {
        for (const QByteArray &line : f.readAll().split('\n')) {
            const auto doc = QJsonDocument::fromJson(line);
            if (doc.isObject())
                m_messages.append(doc.object());
        }
        f.close();
        repairDanglingCalls();
    }
    emit changed();
}

void ChatSession::declineAllPending()
{
    const auto pending = m_pending;
    m_pending = {};
    for (const auto &c : pending) {
        const auto call = c.toObject();
        append({{QStringLiteral("role"), QStringLiteral("tool")},
                {QStringLiteral("tool_call_id"), call.value(QStringLiteral("id")).toString()},
                {QStringLiteral("name"), call.value(QStringLiteral("function")).toObject().value(QStringLiteral("name")).toString()},
                {QStringLiteral("content"), QStringLiteral("{\"declined\":true,\"message\":\"The user did not confirm this action.\"}")}});
    }
}

void ChatSession::repairDanglingCalls()
{
    // Chat APIs reject a history where an assistant tool call has no tool result (e.g. the app
    // quit while a paid call waited for confirmation). Add "interrupted" results for those.
    QSet<QString> answered;
    for (const auto &v : m_messages)
        if (v.toObject().value(QStringLiteral("role")).toString() == QLatin1String("tool"))
            answered.insert(v.toObject().value(QStringLiteral("tool_call_id")).toString());
    bool changedAny = false;
    for (int i = 0; i < m_messages.size(); ++i) {
        const auto calls = m_messages[i].toObject().value(QStringLiteral("tool_calls")).toArray();
        int insertAt = i + 1;
        while (insertAt < m_messages.size() && m_messages[insertAt].toObject().value(QStringLiteral("role")).toString() == QLatin1String("tool"))
            ++insertAt;
        for (const auto &c : calls) {
            const QString id = c.toObject().value(QStringLiteral("id")).toString();
            if (answered.contains(id))
                continue;
            m_messages.insert(insertAt++, QJsonObject{{QStringLiteral("role"), QStringLiteral("tool")},
                                                      {QStringLiteral("tool_call_id"), id},
                                                      {QStringLiteral("name"), c.toObject().value(QStringLiteral("function")).toObject().value(QStringLiteral("name")).toString()},
                                                      {QStringLiteral("content"), QStringLiteral("{\"interrupted\":true}")}});
            answered.insert(id);
            changedAny = true;
        }
    }
    if (changedAny)
        saveAll();
}

void ChatSession::append(const QJsonObject &msg)
{
    m_messages.append(msg);
    if (!m_historyFile.isEmpty()) {
        QDir().mkpath(QFileInfo(m_historyFile).absolutePath());
        QFile f(m_historyFile);
        if (f.open(QIODevice::Append))
            f.write(QJsonDocument(msg).toJson(QJsonDocument::Compact) + '\n');
    }
    emit changed();
}

void ChatSession::saveAll()
{
    if (m_historyFile.isEmpty())
        return;
    QDir().mkpath(QFileInfo(m_historyFile).absolutePath());
    QSaveFile f(m_historyFile);
    if (!f.open(QIODevice::WriteOnly))
        return;
    for (const auto &m : m_messages)
        f.write(QJsonDocument(m.toObject()).toJson(QJsonDocument::Compact) + '\n');
    f.commit();
}

void ChatSession::send(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty() || busy())
        return;
    // A new message implicitly declines anything still waiting for confirmation.
    declineAllPending();
    m_anyApproved = false;
    m_error.clear();
    m_rounds = 0;
    append({{QStringLiteral("role"), QStringLiteral("user")}, {QStringLiteral("content"), t}});
    runModel();
}

void ChatSession::runModel()
{
    const auto [pid, mid] = splitModelKey(m_model);
    Provider *p = m_registry->provider(pid);
    if (!p || mid.isEmpty()) {
        m_error = tr("Choose a chat model first (Preferences → Default models).");
        emit error(m_error);
        emit changed();
        return;
    }
    if (!p->ready()) {
        m_error = tr("Add an API key for %1 in Preferences → Providers.").arg(p->name());
        emit error(m_error);
        emit changed();
        return;
    }
    QJsonArray msgs;
    if (m_system)
        msgs.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("system")}, {QStringLiteral("content"), m_system()}});
    for (const auto &m : m_messages) {
        auto o = m.toObject();
        o.remove(QStringLiteral("display")); // UI-only fields
        msgs.append(o);
    }
    ChatStream *s = p->chat(mid, msgs, m_toolsFn ? m_toolsFn() : m_tools);
    if (!s) {
        m_error = tr("%1 does not support chat.").arg(p->name());
        emit error(m_error);
        emit changed();
        return;
    }
    m_stream = s;
    m_streaming.clear();
    connect(s, &ChatStream::delta, this, [this](const QString &d) {
        m_streaming += d;
        emit changed();
    });
    connect(s, &ChatStream::finished, this, [this, s](const QJsonObject &msg) {
        s->deleteLater();
        m_stream = nullptr;
        m_streaming.clear();
        handleAssistant(msg);
    });
    connect(s, &ChatStream::failed, this, [this, s](const QString &err) {
        s->deleteLater();
        m_stream = nullptr;
        m_streaming.clear();
        m_error = err;
        emit error(err);
        emit changed();
    });
    emit changed();
}

void ChatSession::handleAssistant(const QJsonObject &msg)
{
    QJsonObject clean = msg;
    if (clean.value(QStringLiteral("tool_calls")).toArray().isEmpty())
        clean.remove(QStringLiteral("tool_calls"));
    append(clean);
    const auto calls = msg.value(QStringLiteral("tool_calls")).toArray();
    if (calls.isEmpty())
        return;
    bool executedAny = false;
    for (const auto &cv : calls) {
        const auto call = cv.toObject();
        const QString name = call.value(QStringLiteral("function")).toObject().value(QStringLiteral("name")).toString();
        if (m_needsConfirm && m_needsConfirm(name)) {
            m_pending.append(call);
        } else {
            execute(call);
            executedAny = true;
        }
    }
    m_anyApproved = executedAny;
    emit changed();
    maybeContinue();
}

void ChatSession::maybeContinue()
{
    // Ask the model again once every call of the batch is answered (and something ran).
    if (!m_pending.isEmpty() || m_inflight > 0 || m_stream)
        return;
    const bool any = m_anyApproved;
    m_anyApproved = false;
    if (any && ++m_rounds < kMaxToolRounds)
        runModel();
}

void ChatSession::execute(const QJsonObject &call)
{
    const auto fn = call.value(QStringLiteral("function")).toObject();
    const QString name = fn.value(QStringLiteral("name")).toString();
    QJsonParseError pe;
    const auto argsDoc = QJsonDocument::fromJson(fn.value(QStringLiteral("arguments")).toString().toUtf8(), &pe);
    const QString callId = call.value(QStringLiteral("id")).toString();
    QJsonObject result;
    if (pe.error == QJsonParseError::NoError && m_asyncHandler) {
        QPointer<ChatSession> self(this);
        const QString file = m_historyFile;
        ++m_inflight;
        const bool taken = m_asyncHandler(name, argsDoc.object(), [self, callId, name, file](const QJsonObject &r) {
            if (!self || self->m_historyFile != file)
                return; // the project changed meanwhile
            --self->m_inflight;
            self->append({{QStringLiteral("role"), QStringLiteral("tool")},
                          {QStringLiteral("tool_call_id"), callId},
                          {QStringLiteral("name"), name},
                          {QStringLiteral("content"), QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact))}});
            self->m_anyApproved = true;
            self->maybeContinue();
        });
        if (taken)
            return;
        --m_inflight;
    }
    if (pe.error != QJsonParseError::NoError && !fn.value(QStringLiteral("arguments")).toString().trimmed().isEmpty())
        result = {{QStringLiteral("error"), tr("Arguments are not valid JSON: %1").arg(pe.errorString())}};
    else if (!m_handler)
        result = {{QStringLiteral("error"), QStringLiteral("No tool handler")}};
    else
        result = m_handler(name, argsDoc.object());
    append({{QStringLiteral("role"), QStringLiteral("tool")},
            {QStringLiteral("tool_call_id"), call.value(QStringLiteral("id")).toString()},
            {QStringLiteral("name"), name},
            {QStringLiteral("content"), QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact))}});
}

void ChatSession::confirm(const QString &callId, bool approve)
{
    for (int i = 0; i < m_pending.size(); ++i) {
        const auto call = m_pending[i].toObject();
        if (call.value(QStringLiteral("id")).toString() != callId)
            continue;
        m_pending.removeAt(i);
        m_anyApproved = m_anyApproved || approve;
        if (approve) {
            execute(call);
        } else {
            append({{QStringLiteral("role"), QStringLiteral("tool")},
                    {QStringLiteral("tool_call_id"), callId},
                    {QStringLiteral("name"), call.value(QStringLiteral("function")).toObject().value(QStringLiteral("name")).toString()},
                    {QStringLiteral("content"), QStringLiteral("{\"declined\":true,\"message\":\"The user declined this action.\"}")}});
        }
        emit changed();
        maybeContinue();
        return;
    }
}

void ChatSession::stop()
{
    if (m_stream) {
        m_stream->abort();
        m_stream->deleteLater();
        m_stream = nullptr;
    }
    if (!m_streaming.isEmpty()) {
        append({{QStringLiteral("role"), QStringLiteral("assistant")}, {QStringLiteral("content"), m_streaming + QStringLiteral(" …")}});
        m_streaming.clear();
    }
    emit changed();
}

void ChatSession::clear()
{
    stop();
    m_inflight = 0;
    m_messages = {};
    m_pending = {};
    m_error.clear();
    saveAll();
    emit changed();
}

} // namespace director
