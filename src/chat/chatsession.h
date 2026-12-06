// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>

#include "../providers/provider.h" // complete ChatStream for QPointer
#include <functional>

namespace director {

class ChatStream;
class ProviderRegistry;

// The assistant conversation. Messages use the OpenAI chat format. The model can call tools
// that change the project; tools that spend money wait for the user to confirm them.
class ChatSession : public QObject
{
    Q_OBJECT
public:
    using ToolHandler = std::function<QJsonObject(const QString &name, const QJsonObject &args)>;

    explicit ChatSession(ProviderRegistry *registry, QObject *parent = nullptr);

    void setModel(const QString &modelKey) { m_model = modelKey; }
    QString model() const { return m_model; }
    void setTools(const QJsonArray &tools) { m_tools = tools; }
    void setToolHandler(ToolHandler handler) { m_handler = std::move(handler); }
    // Optional: tools that finish later (e.g. MCP calls). Return true to take the call, then
    // call `done(result)` when finished.
    using AsyncToolHandler = std::function<bool(const QString &name, const QJsonObject &args,
                                                std::function<void(const QJsonObject &result)> done)>;
    void setAsyncToolHandler(AsyncToolHandler handler) { m_asyncHandler = std::move(handler); }
    void setToolsProvider(std::function<QJsonArray()> fn) { m_toolsFn = std::move(fn); }
    void setNeedsConfirmation(std::function<bool(const QString &)> fn) { m_needsConfirm = std::move(fn); }
    void setSystemPrompt(std::function<QString()> fn) { m_system = std::move(fn); }
    // jsonl file, one message per line. Empty = no persistence.
    void setHistoryFile(const QString &path);

    QJsonArray messages() const { return m_messages; }
    QJsonArray pendingCalls() const { return m_pending; }
    QString streamingText() const { return m_streaming; }
    bool busy() const { return m_stream != nullptr || m_inflight > 0; }
    QString lastError() const { return m_error; }

    void send(const QString &text);
    void confirm(const QString &callId, bool approve);
    void stop();
    void clear();

signals:
    void changed();
    void error(const QString &message);

private:
    void runModel();
    void handleAssistant(const QJsonObject &msg);
    void execute(const QJsonObject &call);
    void append(const QJsonObject &msg);
    void saveAll();
    void declineAllPending();
    void repairDanglingCalls();
    void maybeContinue();

    ProviderRegistry *m_registry;
    QString m_model;
    QJsonArray m_tools;
    ToolHandler m_handler;
    std::function<bool(const QString &)> m_needsConfirm;
    std::function<QString()> m_system;
    QString m_historyFile;

    QJsonArray m_messages;
    QJsonArray m_pending;
    QString m_streaming;
    QString m_error;
    QPointer<ChatStream> m_stream;
    int m_rounds = 0;
    bool m_anyApproved = false;
    int m_inflight = 0;
    AsyncToolHandler m_asyncHandler;
    std::function<QJsonArray()> m_toolsFn;
};

} // namespace director
