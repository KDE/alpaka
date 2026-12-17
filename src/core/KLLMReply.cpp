// SPDX-FileCopyrightText: 2023 Loren Burkholder <computersemiexpert@outlook.com>
// SPDX-FileCopyrightText: 2023 Klarälvdalens Datakonsult AB, a KDAB Group company <info@kdab.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "KLLMReply.h"
#include "kllmcore_debug.h"

#include <QNetworkReply>
#include <QObject>
#include <qlogging.h>

using namespace Qt::StringLiterals;
using namespace KLLMCore;

namespace
{
// Unwraps a server sent event line, skipping keep alives and the end of stream marker.
QByteArray serverSentEventPayload(const QByteArray &line)
{
    const auto trimmed = line.trimmed();
    if (!trimmed.startsWith("data:")) {
        return {};
    }

    const auto payload = trimmed.mid(5).trimmed();
    return payload == "[DONE]" ? QByteArray{} : payload;
}
}

KLLMReply::KLLMReply(QNetworkReply *netReply, QObject *parent, RequestTypes requestType, ApiStyle apiStyle)
    : QObject{parent}
    , m_reply{netReply}
    , m_requestType{requestType}
    , m_apiStyle{apiStyle}
{
    m_elapsed.start();
    connect(m_reply, &QNetworkReply::finished, m_reply, [this] {
        // Normally, we could assume that the tokens will never be empty once the request finishes, but it could be possible
        // that the request failed and we have no tokens to parse.
        if (!m_aborted && m_requestType == RequestTypes::StreamingGenerate && !m_tokens.empty()) {
            readReplyInfo();
        }

        qCDebug(KLLMCORE_LOG) << "Response finished";
        m_finished = true;
        Q_EMIT finished();
    });
    connect(m_reply, &QNetworkReply::errorOccurred, m_reply, [](QNetworkReply::NetworkError e) {
        qCDebug(KLLMCORE_LOG) << "HTTP error:" << e;
    });
    connect(m_reply, &QNetworkReply::downloadProgress, m_reply, [this](qint64 received, qint64 /*total*/) {
        if (m_aborted)
            return;
        m_incompleteTokens += m_reply->read(received - m_receivedSize);
        m_receivedSize = received;
        switch (m_requestType) {
        case RequestTypes::Show:
            m_tokens.append(QJsonDocument::fromJson(m_incompleteTokens));
            break;
        case RequestTypes::StreamingGenerate:
            auto completeTokens = m_incompleteTokens.split('\n');
            if (completeTokens.size() <= 1) {
                return;
            }
            m_incompleteTokens = completeTokens.last();
            completeTokens.removeLast();

            m_tokens.reserve(completeTokens.count());
            for (const auto &tok : std::as_const(completeTokens)) {
                const auto payload = m_apiStyle == Ollama ? tok : serverSentEventPayload(tok);
                if (payload.isEmpty()) {
                    continue;
                }
                const auto parsed = QJsonDocument::fromJson(payload);
                if (!parsed.isNull()) {
                    m_tokens.append(parsed);
                }
            }
            break;
        }
        Q_EMIT contentAdded();
    });
}

QString KLLMReply::readResponse() const
{
    QString ret;
    switch (m_requestType) {
    case RequestTypes::Show:
        ret += QString::fromLatin1("## Template: \n```\n") + m_tokens.constFirst()["template"_L1].toString() + QString::fromLatin1("\n```\n");
        ret += QString::fromLatin1("## Modelfile: \n```\n") + m_tokens.constFirst()["modelfile"_L1].toString() + QString::fromLatin1("\n```\n");
        ret += QString::fromLatin1("## Parameters: \n```\n") + m_tokens.constFirst()["parameters"_L1].toString() + QString::fromLatin1("\n```\n");
        ret += QString::fromLatin1("## Details: \n```\n")
            + QString::fromLatin1(QJsonDocument::fromVariant(m_tokens.constFirst()["details"_L1].toVariant()).toJson()) + QString::fromLatin1("\n```\n");
        ret += QString::fromLatin1("## Model Info: \n```\n")
            + QString::fromLatin1(QJsonDocument::fromVariant(m_tokens.constFirst()["model_info"_L1].toVariant()).toJson()) + QString::fromLatin1("\n```\n");
        break;
    case RequestTypes::StreamingGenerate:
        for (const auto &tok : m_tokens)
            ret += tokenContent(tok);
        break;
    }

    return ret;
}

QString KLLMReply::tokenContent(const QJsonDocument &token) const
{
    switch (m_apiStyle) {
    case Ollama:
        return token["message"_L1]["content"_L1].toString();
    case OpenAIChat:
        return token["choices"_L1][0]["delta"_L1]["content"_L1].toString();
    case OpenAIResponses:
        return token["type"_L1].toString() == "response.output_text.delta"_L1 ? token["delta"_L1].toString() : QString{};
    }

    return {};
}

void KLLMReply::readReplyInfo()
{
    if (m_apiStyle == Ollama) {
        const auto finalResponse = m_tokens.constLast();
        m_info.doneReason = finalResponse["done_reason"_L1].toVariant().toString();
        m_info.messageRole = finalResponse["message"_L1]["role"_L1].toVariant().toString();
        m_info.totalDuration = std::chrono::nanoseconds{finalResponse["total_duration"_L1].toVariant().toULongLong()};
        m_info.loadDuration = std::chrono::nanoseconds{finalResponse["load_duration"_L1].toVariant().toULongLong()};
        m_info.promptEvalTokenCount = finalResponse["prompt_eval_count"_L1].toVariant().toULongLong();
        m_info.promptEvalDuration = std::chrono::nanoseconds{finalResponse["prompt_eval_duration"_L1].toVariant().toULongLong()};
        m_info.tokenCount = finalResponse["eval_count"_L1].toVariant().toULongLong();
        m_info.duration = std::chrono::nanoseconds{finalResponse["eval_duration"_L1].toVariant().toULongLong()};
        m_replyJson = finalResponse["message"_L1].toObject();
        m_replyJson["content"_L1] = readResponse();
        return;
    }

    // Both OpenAI APIs spread the closing fields over the last chunks, so keep the latest of each.
    const bool responses = m_apiStyle == OpenAIResponses;
    for (const auto &tok : std::as_const(m_tokens)) {
        const auto usage = responses ? tok["response"_L1]["usage"_L1] : tok["usage"_L1];
        if (usage.isObject()) {
            m_info.promptEvalTokenCount = usage[responses ? "input_tokens"_L1 : "prompt_tokens"_L1].toInt();
            m_info.tokenCount = usage[responses ? "output_tokens"_L1 : "completion_tokens"_L1].toInt();
        }

        const auto reason = responses ? tok["response"_L1]["status"_L1] : tok["choices"_L1][0]["finish_reason"_L1];
        if (reason.isString()) {
            m_info.doneReason = reason.toString();
        }
    }

    // Neither OpenAI API reports timings, so measure the round trip instead.
    m_info.totalDuration = std::chrono::milliseconds{m_elapsed.elapsed()};
    m_info.duration = m_info.totalDuration;
    m_info.messageRole = QStringLiteral("assistant");
    m_replyJson["role"_L1] = m_info.messageRole;
    m_replyJson["content"_L1] = readResponse();
}

const KLLMReplyInfo &KLLMReply::info() const
{
    return m_info;
}

const KLLMReply::RequestTypes &KLLMReply::requestType() const
{
    return m_requestType;
}

bool KLLMReply::isFinished() const
{
    return m_finished;
}

bool KLLMReply::isAborted() const
{
    return m_aborted;
}

QJsonObject KLLMReply::getReplyJson() const
{
    return m_replyJson;
}

void KLLMReply::abort()
{
    if (m_reply && !m_finished) {
        m_aborted = true;
        m_reply->abort();
    }
}

#include "moc_KLLMReply.cpp"
