// SPDX-FileCopyrightText: 2023 Loren Burkholder <computersemiexpert@outlook.com>
// SPDX-FileCopyrightText: 2023 Klarälvdalens Datakonsult AB, a KDAB Group company <info@kdab.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include "KLLMConstants.h"
#include "KLLMStreamDecoder.h"
#include "kllmcore_export.h"
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <chrono>

class QNetworkReply;
namespace KLLMCore
{
/**
 * @brief The KLLMReplyInfo class represents information about a reply from an LLM.
 *
 * When an LLM generates a completion, the server generally will return some information about the completion, including the
 * duration of the completion, the number of tokens received, and the duration of the prompt evaluation. This struct encapsulates such information.
 * If any one of these fields is not available, it will be set to its default value.
 */
struct KLLMCORE_EXPORT KLLMReplyInfo {
    //! The total time from when the request was received by the server to when the reply was returned.
    std::chrono::nanoseconds totalDuration;

    //! The time spent loading the model.
    std::chrono::nanoseconds loadDuration;

    //! The number of tokens in the prompt.
    int promptEvalTokenCount;

    //! The time spent evaluating the prompt.
    std::chrono::nanoseconds promptEvalDuration;

    //! The number of tokens in the reply.
    int tokenCount;

    //! The time spent generating the reply.
    std::chrono::nanoseconds duration;

    //! The reason for which the respnse has ended
    QString doneReason;

    //! The role specified for the message
    QString messageRole;
};

/**
 * @brief The KLLMReply class represents a reply from an LLM.
 *
 * Requesting a completion from a KLLMInterface will return a KLLMReply. You can use this to track the progress of the LLM's
 * reply.
 *
 * If you want to stream a reply as it is written in real time, connect to contentAdded() and use readResponse() to retrieve
 * the new content. If you prefer to wait for the entire reply before displaying anything, connect to finished(), which will
 * only be emitted once the reply is complete.
 */
class KLLMCORE_EXPORT KLLMReply : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief Specifies the request type.
     *
     * When the class in instantiated the type of request should be specified
     */
    enum class RequestTypes {
        StreamingGenerate,
        Show
    };
    /**
     * @brief Get the current response content.
     *
     * This function returns what it has recieved of the response so far. Therefore, until finished() is emitted, this
     * function may return different values. However, once finished() is emitted, the content is guaranteed to remain
     * constant.
     *
     * @return The content that has been returned so far.
     */
    [[nodiscard]] QString readResponse() const;

    /**
     * @brief Get extra information about the reply (if applicable).
     *
     * This function returns a KLLMReplyInfo object containing information about this reply. If the reply has not finished, the KLLMReplyInfo object will have
     * all members set to their default values.
     *
     * @return Extra information about the reply.
     */
    const KLLMReplyInfo &info() const;

    /**
     * @brief Check whether the reply has finished.
     *
     * If you need to know if the response has finished changing, call this function.
     *
     * @return Whether the reply has finished.
     */
    [[nodiscard]] bool isFinished() const;

    /**
     * @brief Check whether the reply has been aborted.
     *
     * If you need to know if an abort is called for this reply, call this function.
     *
     * @return Whether the reply has been aborted.
     */
    [[nodiscard]] bool isAborted() const;

    /**
     * @brief Aborts connection
     *
     * Aborts incomming response stream in the middle
     */
    void abort();

protected:
    explicit KLLMReply(QNetworkReply *netReply,
                       QObject *parent = nullptr,
                       RequestTypes requestType = RequestTypes::StreamingGenerate,
                       ApiStyle apiStyle = Ollama);

    friend class KLLMInterface;

Q_SIGNALS:
    /**
     * @brief Emits when new content has been added to the response.
     *
     * If you are not streaming the response live, this signal is not of importance to you. However, if you are streaming
     * content, when this signal is emitted, you should call readResponse() to update the response that your application
     * shows.
     */
    void contentAdded();

    /**
     * @brief Emits when the LLM has finished returning its response.
     *
     * After this signal has emitted, the content is guaranteed to not change. At this point, you should call readResponse()
     * to get the content and then either take ownership of the KLLMReply or delete it, as automatic reply deletion is not
     * implemented yet.
     */
    void finished();

    /**
     * @brief Emits when the reply failed.
     *
     * Emitted before finished(). A failed reply still emits finished() afterwards, so the reply is always considered
     * done; connect to this signal to learn that its content is not worth keeping.
     *
     * @param message A human readable description of the failure.
     */
    void errorOccurred(const QString &message);

private:
    QNetworkReply *const m_reply;
    //! Raw bytes as received, kept for detectError() to read a failed request's body from.
    QByteArray m_incompleteTokens;

    //! Owns the framing and buffering rules for the streamed styles.
    KLLMStreamDecoder m_decoder;

    QList<QJsonDocument> m_tokens;

    //! The streamed text accumulated chunk by chunk, so readResponse() does not rebuild it from every token.
    QString m_response;

    //! The text carried by a single streamed chunk, empty for chunks that carry none.
    [[nodiscard]] QString tokenContent(const QJsonDocument &token) const;

    //! Fills m_info once the stream is complete.
    void readReplyInfo();

    //! Returns the last chunk carrying \a key, or a null object if none does.
    [[nodiscard]] QJsonObject lastChunkWith(const QString &key) const;

    KLLMReplyInfo m_info;
    QElapsedTimer m_elapsed;
    RequestTypes m_requestType = RequestTypes::StreamingGenerate;
    ApiStyle m_apiStyle = Ollama;

    //! Fills m_errorString from the reply's transport error or HTTP status, if it failed.
    void detectError();

    int m_receivedSize = 0;
    bool m_finished = false;
    bool m_aborted = false;
    QString m_errorString;
};
}
