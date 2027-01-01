// SPDX-FileCopyrightText: 2023 Loren Burkholder <computersemiexpert@outlook.com>
// SPDX-FileCopyrightText: 2023 Klarälvdalens Datakonsult AB, a KDAB Group company <info@kdab.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "ChatModel.h"

#include <KLocalizedString>
#include <KUser>

#include "SecretStore.h"
#include "kllmcoresettings.h"
#include <QJsonObject>
#include <QStringLiteral>
using namespace Qt::StringLiterals;
using namespace KLLMCore;

namespace
{
// The kcfg Enum getter returns a plain int; a stored value outside the registered enumerators must
// not become an invalid enumerator that falls through every switch on it.
ApiStyle apiStyleFromSetting(int style)
{
    switch (style) {
    case OpenAIChat:
        return OpenAIChat;
    case OpenAIResponses:
        return OpenAIResponses;
    default:
        return Ollama;
    }
}
}

ChatModel::ChatModel(QObject *parent)
    : QAbstractListModel{parent}
    , m_llm{new KLLMInterface{this}}
    , m_context{new KLLMContext{this}} // TODO: make it a list of context object so we can track multiple threads
{
    auto settings = KLLMCoreSettings::self();

    // Set before the URL, so the first connection is made with the right API.
    m_llm->setApiStyle(apiStyleFromSetting(settings->apiStyle()));
    m_llm->setApiKey(SecretStore::instance().apiKey());
    m_llm->setServerUrl(settings->serverUrl());

    m_context->setSystemPrompt(KLLMCoreSettings::systemPrompt());

    m_systemPromptTimer = new QTimer(this);
    m_systemPromptTimer->setSingleShot(true);
    m_systemPromptTimer->setInterval(600);

    connect(m_systemPromptTimer, &QTimer::timeout, this, [this] {
        m_context->setSystemPrompt(KLLMCoreSettings::systemPrompt());
    });
    connect(KLLMCoreSettings::self(), &KLLMCoreSettings::SystemPromptChanged, this, [this] {
        m_systemPromptTimer->start();
    });

    connect(KLLMCoreSettings::self(), &KLLMCoreSettings::ServerUrlChanged, this, [this] {
        m_llm->setServerUrl(KLLMCoreSettings::serverUrl());
    });

    connect(KLLMCoreSettings::self(), &KLLMCoreSettings::ApiStyleChanged, this, [this] {
        m_llm->setApiStyle(apiStyleFromSetting(KLLMCoreSettings::apiStyle()));
    });

    connect(&SecretStore::instance(), &SecretStore::apiKeyChanged, this, [this] {
        m_llm->setApiKey(SecretStore::instance().apiKey());
    });

    connect(m_context, &KLLMContext::attachmentError, this, [this](const QString &error) {
        m_attachmentError = error;
        Q_EMIT attachmentErrorChanged();
    });

    m_defaultModelConnection = connect(m_llm, &KLLMInterface::readyChanged, this, [this] {
        if (!m_llm->ready()) {
            return;
        }

        const auto models = m_llm->models();
        if (models.isEmpty()) {
            // Reachable but nothing to pick yet; a later reload that finds models fires readyChanged
            // again, which re-enters here.
            return;
        }

        disconnect(m_defaultModelConnection);
        if (!models.contains(KLLMCoreSettings::model())) {
            KLLMCoreSettings::setModel(models.constFirst());
        }
    });
}

ChatModel::~ChatModel() = default;

QHash<int, QByteArray> ChatModel::roleNames() const
{
    return {{Roles::MessageRole, "message"},
            {Roles::SenderRole, "sender"},
            {Roles::FinishedRole, "finished"},
            {Roles::MessageIndexRole, "messageIndex"},
            {Roles::ErrorRole, "hasError"},
            {Roles::TokensPerSecondRole, "tokensPerSecond"},
            {Roles::TokenCountRole, "tokenCount"},
            {Roles::DurationRole, "duration"}};
}

int ChatModel::rowCount(const QModelIndex &) const
{
    return m_messages.size();
}

QVariant ChatModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};

    const auto &message = m_messages[index.row()];

    switch (role) {
    case Roles::MessageIndexRole:
        return message.messageIndex;
    case Roles::MessageRole:
        return message.content;
    case Roles::SenderRole:
        return message.sender;
    case Roles::ErrorRole:
        return message.hasError;
    case Roles::FinishedRole:
        return !message.inProgress;
    case Roles::TokensPerSecondRole: {
        if (message.inProgress)
            return 0;

        const double seconds = message.info.duration.count() / 1'000'000'000.0f;
        if (seconds == 0)
            return 0;

        return double(message.info.tokenCount) / seconds;
    }
    case Roles::TokenCountRole:
        return message.info.tokenCount;
    case Roles::DurationRole:
        return message.info.duration.count() / 1'000'000'000.0f;
    default:
        return {};
    }
}

KLLMInterface *ChatModel::llm() const
{
    return m_llm;
}

bool ChatModel::replyInProgress() const
{
    // If any replies are still connected to their slots, that means they haven't finished yet.
    return !m_connections.empty();
}

QString ChatModel::attachmentError() const
{
    return m_attachmentError;
}

void ChatModel::sendMessage(const QString &message)
{
    if (!m_attachmentError.isEmpty()) {
        m_attachmentError.clear();
        Q_EMIT attachmentErrorChanged();
    }

    // A broken attachment means nothing was added to the context, so the message is refused and the
    // caller keeps its input for the user to fix and resend.
    m_context->addUserMessage(message);
    if (!m_attachmentError.isEmpty()) {
        return;
    }

    KLLMRequest req{m_context};
    req.setModel(KLLMCoreSettings::model());

    auto rep = m_llm->getCompletion(req);
    if (!rep) {
        return;
    }

    beginInsertRows({}, m_messages.size(), m_messages.size() + 1);
    m_messages.append(ChatMessage{.content = message, .sender = Sender::User, .messageIndex = m_messages.size()});
    m_messages.append(ChatMessage{.inProgress = true, .sender = Sender::LLM, .messageIndex = m_messages.size(), .llmReply = rep});
    m_connections.insert(rep, connect(rep, &KLLMReply::contentAdded, this, [this, i = m_messages.size() - 1] {
                             auto &message = m_messages[i];
                             message.content = message.llmReply->readResponse();
                             Q_EMIT dataChanged(index(i), index(i), {Roles::MessageRole});
                         }));
    m_connections.insert(rep, connect(rep, &KLLMReply::errorOccurred, this, [this, i = m_messages.size() - 1](const QString &description) {
                             auto &message = m_messages[i];
                             message.hasError = true;
                             message.content = description;
                             Q_EMIT dataChanged(index(i), index(i), {Roles::MessageRole, Roles::ErrorRole});
                         }));
    m_connections.insert(rep, connect(rep, &KLLMReply::finished, this, [this, i = m_messages.size() - 1] {
                             auto &message = m_messages[i];
                             m_connections.remove(message.llmReply);
                             if (!message.llmReply->isAborted()) {
                                 message.info = message.llmReply->info();
                             }
                             // A failed reply carries no assistant content, and replaying it would poison every later request.
                             if (!message.hasError) {
                                 m_context->addAssistantMessage(message.content);
                             }
                             message.llmReply->deleteLater();
                             message.llmReply = nullptr;
                             message.inProgress = false;
                             Q_EMIT dataChanged(index(i),
                                                index(i),
                                                {Roles::FinishedRole, Roles::TokensPerSecondRole, Roles::TokenCountRole, Roles::DurationRole});
                             Q_EMIT replyInProgressChanged();
                         }));
    Q_EMIT replyInProgressChanged();
    endInsertRows();
}

void ChatModel::getModelInfo()
{
    if (!m_llm->supportsModelInfo()) {
        return;
    }

    // getModelInfo() only reads the model name, so the shared context is enough and nothing accumulates.
    KLLMRequest req{m_context};
    req.setModel(KLLMCoreSettings::model());

    auto rep = m_llm->getModelInfo(req);
    if (!rep) {
        return;
    }
    beginInsertRows({}, m_messages.size(), m_messages.size() + 1);

    m_messages.append(ChatMessage{.content = i18n("Show model info."), .sender = Sender::User, .messageIndex = m_messages.size()});
    m_messages.append(ChatMessage{.inProgress = true, .sender = Sender::LLM, .messageIndex = m_messages.size(), .llmReply = rep});
    m_connections.insert(rep, connect(rep, &KLLMReply::contentAdded, this, [this, i = m_messages.size() - 1] {
                             auto &message = m_messages[i];
                             message.content = message.llmReply->readResponse();
                             Q_EMIT dataChanged(index(i), index(i), {Roles::MessageRole});
                         }));
    m_connections.insert(rep, connect(rep, &KLLMReply::errorOccurred, this, [this, i = m_messages.size() - 1](const QString &description) {
                             auto &message = m_messages[i];
                             message.hasError = true;
                             message.content = description;
                             Q_EMIT dataChanged(index(i), index(i), {Roles::MessageRole, Roles::ErrorRole});
                         }));
    m_connections.insert(rep, connect(rep, &KLLMReply::finished, this, [this, i = m_messages.size() - 1] {
                             auto &message = m_messages[i];
                             m_connections.remove(message.llmReply);
                             message.llmReply->deleteLater();
                             message.llmReply = nullptr;
                             message.inProgress = false;
                             Q_EMIT dataChanged(index(i),
                                                index(i),
                                                {Roles::FinishedRole, Roles::TokensPerSecondRole, Roles::TokenCountRole, Roles::DurationRole});
                             Q_EMIT replyInProgressChanged();
                         }));
    Q_EMIT replyInProgressChanged();
    endInsertRows();
}

void ChatModel::resetConversation()
{
    // Collected before anything is cleared, since the replies are the only handle on the running requests.
    QList<KLLMCore::KLLMReply *> inFlight;
    inFlight.reserve(m_messages.size());
    for (const auto &message : std::as_const(m_messages)) {
        if (message.llmReply) {
            inFlight.append(message.llmReply);
        }
    }

    // Disconnected before the reset: abort() emits finished() synchronously, and the handlers index into
    // m_messages by position.
    for (const auto &connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
    m_connections.clear();

    beginResetModel();
    m_messages.clear();
    m_context->clear();
    endResetModel();

    for (auto *reply : std::as_const(inFlight)) {
        reply->abort();
        // Nothing owns the wrapper once its handlers are gone, so it has to be reclaimed here.
        reply->deleteLater();
    }

    Q_EMIT replyInProgressChanged();
}

void ChatModel::abortRes(qsizetype itemIndex)
{
    if (itemIndex < 0 || itemIndex >= m_messages.size()) {
        qWarning() << "ChatModel::abortRes: index out of range:" << itemIndex;
        return;
    }

    auto &message = m_messages[itemIndex];
    if (!message.llmReply) {
        return;
    }

    message.llmReply->abort();
}

#include "moc_ChatModel.cpp"
