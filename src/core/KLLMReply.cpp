// SPDX-FileCopyrightText: 2023 Loren Burkholder <computersemiexpert@outlook.com>
// SPDX-FileCopyrightText: 2023 Klarälvdalens Datakonsult AB, a KDAB Group company <info@kdab.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "KLLMReply.h"
#include "kllmcore_debug.h"

#include <KLocalizedString>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QObject>
#include <qlogging.h>

using namespace Qt::StringLiterals;
using namespace KLLMCore;

KLLMReply::KLLMReply(QNetworkReply *netReply, QObject *parent, RequestTypes requestType, ApiStyle apiStyle)
    : QObject{parent}
    , m_reply{netReply} // The decoder must frame the stream with the reply's own API style; left default-constructed it
                        // would parse an SSE stream as newline-delimited JSON and drop every chunk.
    , m_decoder{apiStyle}
    , m_requestType{requestType}
    , m_apiStyle{apiStyle}
{
    m_elapsed.start();
    connect(m_reply, &QNetworkReply::finished, m_reply, [this] {
        if (!m_aborted && m_requestType == RequestTypes::StreamingGenerate) {
            // Parsing is driven by downloadProgress deltas, so whatever arrived after the last one
            // would otherwise be dropped and the final chunk truncated.
            const auto tail = m_reply->readAll();
            if (!tail.isEmpty()) {
                m_decoder.addData(tail);
                for (const auto &chunk : m_decoder.takeChunks()) {
                    m_tokens.append(chunk);
                    m_response += tokenContent(chunk);
                }
            }

            // Normally, we could assume that the tokens will never be empty once the request
            // finishes, but it could be possible that the request failed and we have no tokens.
            if (!m_tokens.empty()) {
                readReplyInfo();
            }
        }

        detectError();
        if (!m_errorString.isEmpty()) {
            Q_EMIT errorOccurred(m_errorString);
        }

        qCDebug(KLLMCORE_LOG) << "Response finished";
        m_finished = true;
        Q_EMIT finished();
        // The inner reply has no parent, so it has to free itself once the handlers above are done with it.
        m_reply->deleteLater();
    });
    connect(m_reply, &QNetworkReply::downloadProgress, m_reply, [this](qint64 received, qint64 /*total*/) {
        if (m_aborted)
            return;

        // The raw bytes stay on hand so detectError() can still read a failed request's body, which
        // the decoder may have consumed without producing a chunk from it.
        const auto data = m_reply->read(received - m_receivedSize);
        m_receivedSize = received;

        if (m_requestType == RequestTypes::Show) {
            // /api/show answers with one JSON document, not a stream, so it is parsed whole.
            m_incompleteTokens += data;
            m_tokens.append(QJsonDocument::fromJson(m_incompleteTokens));
            Q_EMIT contentAdded();
            return;
        }

        m_incompleteTokens += data;
        m_decoder.addData(data);
        const auto chunks = m_decoder.takeChunks();
        for (const auto &chunk : chunks) {
            m_tokens.append(chunk);
            m_response += tokenContent(chunk);
        }

        // Emitted even when no chunk completed, because a reader that finds nothing new still has to
        // be told to re-read: the bubble is refreshed from readResponse() here, and skipping this
        // leaves it empty until a later read happens to yield a chunk.
        Q_EMIT contentAdded();
    });
}

QString KLLMReply::readResponse() const
{
    QString ret;
    switch (m_requestType) {
    case RequestTypes::Show:
        // A failed or unparsable /api/show response leaves no token behind to read the fields from.
        if (m_tokens.isEmpty()) {
            return {};
        }

        ret += QString::fromLatin1("## Template: \n```\n") + m_tokens.constFirst()["template"_L1].toString() + QString::fromLatin1("\n```\n");
        ret += QString::fromLatin1("## Modelfile: \n```\n") + m_tokens.constFirst()["modelfile"_L1].toString() + QString::fromLatin1("\n```\n");
        ret += QString::fromLatin1("## Parameters: \n```\n") + m_tokens.constFirst()["parameters"_L1].toString() + QString::fromLatin1("\n```\n");
        ret += QString::fromLatin1("## Details: \n```\n")
            + QString::fromLatin1(QJsonDocument::fromVariant(m_tokens.constFirst()["details"_L1].toVariant()).toJson()) + QString::fromLatin1("\n```\n");
        ret += QString::fromLatin1("## Model Info: \n```\n")
            + QString::fromLatin1(QJsonDocument::fromVariant(m_tokens.constFirst()["model_info"_L1].toVariant()).toJson()) + QString::fromLatin1("\n```\n");
        break;
    case RequestTypes::StreamingGenerate:
        return m_response;
    }

    return ret;
}

QJsonObject KLLMReply::lastChunkWith(const QString &key) const
{
    // Walked backwards, since the closing chunk is the only one carrying these fields.
    for (auto i = m_tokens.size() - 1; i >= 0; --i) {
        const auto object = m_tokens[i].object();
        if (object.contains(key)) {
            return object;
        }
    }

    return {};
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
        // The closing chunk is the one that carries the counters, and a stream can end on an
        // unparsable line, so take the last chunk that actually has them rather than the last chunk.
        const auto finalResponse = lastChunkWith(QStringLiteral("eval_count"));
        if (finalResponse.isEmpty()) {
            qCWarning(KLLMCORE_LOG) << "No chunk carried the closing fields, leaving the reply info unset";
            return;
        }

        m_info.doneReason = finalResponse["done_reason"_L1].toVariant().toString();
        m_info.messageRole = finalResponse["message"_L1]["role"_L1].toVariant().toString();
        m_info.totalDuration = std::chrono::nanoseconds{finalResponse["total_duration"_L1].toVariant().toULongLong()};
        m_info.loadDuration = std::chrono::nanoseconds{finalResponse["load_duration"_L1].toVariant().toULongLong()};
        m_info.promptEvalTokenCount = finalResponse["prompt_eval_count"_L1].toVariant().toULongLong();
        m_info.promptEvalDuration = std::chrono::nanoseconds{finalResponse["prompt_eval_duration"_L1].toVariant().toULongLong()};
        m_info.tokenCount = finalResponse["eval_count"_L1].toVariant().toULongLong();
        m_info.duration = std::chrono::nanoseconds{finalResponse["eval_duration"_L1].toVariant().toULongLong()};
        return;
    }

    // Both OpenAI APIs spread the closing fields over the last chunks, so keep the latest of each.
    // The usage block arrives only on the final chunk, which a truncated stream may not deliver.
    const bool responses = m_apiStyle == OpenAIResponses;
    if (lastChunkWith(responses ? QStringLiteral("response") : QStringLiteral("usage")).isEmpty()) {
        qCWarning(KLLMCORE_LOG) << "No chunk carried usage, falling back to the measured round trip";
    }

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
}

const KLLMReplyInfo &KLLMReply::info() const
{
    return m_info;
}

bool KLLMReply::isFinished() const
{
    return m_finished;
}

bool KLLMReply::isAborted() const
{
    return m_aborted;
}

void KLLMReply::abort()
{
    if (m_reply && !m_finished) {
        m_aborted = true;
        m_reply->abort();
    }
}

void KLLMReply::detectError()
{
    if (m_aborted) {
        return;
    }

    // Qt maps a 4xx or 5xx onto a NetworkError as well, but the status is checked first so that the server's own
    // explanation gets reported instead of Qt's plumbing string.
    const auto status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status >= 400) {
        // The downloadProgress handler already consumed part of the body, so the remainder has to be joined back on.
        const auto body = QJsonDocument::fromJson(m_incompleteTokens + m_reply->readAll()).object();
        const auto error = body["error"_L1];
        QString detail;
        if (error.isObject()) {
            detail = error.toObject()["message"_L1].toString();
        } else if (error.isString()) {
            detail = error.toString();
        }

        if (detail.isEmpty()) {
            m_errorString = i18nc("@info:status", "The server rejected the request (HTTP %1).", status);
        } else {
            m_errorString = i18nc("@info:status", "The server rejected the request (HTTP %1): %2", status, detail);
        }

        return;
    }

    if (m_reply->error() != QNetworkReply::NoError) {
        m_errorString = i18nc("@info:status", "Could not reach the server: %1", m_reply->errorString());
    }
}

#include "moc_KLLMReply.cpp"
