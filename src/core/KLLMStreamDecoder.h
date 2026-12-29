// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include "KLLMConstants.h"
#include "kllmcore_internal_export.h"
#include <QByteArray>
#include <QJsonDocument>
#include <QList>

namespace KLLMCore
{
/**
 * @brief The KLLMStreamDecoder class turns a byte stream into parsed JSON chunks.
 *
 * The three API styles frame their streamed replies differently: Ollama sends newline-delimited
 * JSON, while both OpenAI APIs send Server-Sent Events. This class owns the buffering and framing
 * rules so that they can be exercised without a live server, and so that the rules live in one
 * place rather than inside a reply's progress handler.
 *
 * Feed bytes with addData() and read the chunks that became complete with takeChunks(). Nothing is
 * emitted until a line is complete, so a chunk split across two reads is reassembled rather than
 * parsed twice.
 *
 * This is internal plumbing rather than part of the library's public API: it carries no
 * KLLMCORE_EXPORT and is not listed in ecm_generate_headers, so it is installed and linkable but
 * not part of the documented surface. Only KLLMReply and this library's own tests use it.
 */
class KLLMCORE_INTERNAL_EXPORT KLLMStreamDecoder
{
public:
    /**
     * @brief Creates a decoder for the given API style.
     * @param apiStyle The style whose framing rules should be applied.
     */
    explicit KLLMStreamDecoder(ApiStyle apiStyle = Ollama);

    /**
     * @brief Appends received bytes to the buffer.
     *
     * Call this once per read() from the network reply. The decoder keeps whatever does not yet
     * form a complete line until the next call.
     *
     * @param data The bytes received since the last call.
     */
    void addData(const QByteArray &data);

    /**
     * @brief Returns every chunk completed since the last call and clears them.
     *
     * Chunks that carry no content — SSE keep-alives, the end-of-stream marker, and unparsable
     * lines — are dropped here rather than reaching the caller.
     *
     * @return The parsed chunks, in the order the server sent them.
     */
    [[nodiscard]] QList<QJsonDocument> takeChunks();

    /**
     * @brief Returns the bytes received but not yet forming a complete line.
     *
     * Only the framing tail is buffered; the parsed chunks are not kept. A caller that needs the
     * unparsed remainder — to report a failed request's error body, say — should hold its own copy
     * of what it fed in.
     *
     * @return The incomplete tail of the buffer.
     */
    [[nodiscard]] QByteArray pendingData() const;

private:
    //! Parses each complete Ollama line, dropping the ones that are not JSON.
    [[nodiscard]] QList<QJsonDocument> parseLines(const QList<QByteArray> &complete) const;

    //! Unwraps one SSE line, returning an empty payload for keep-alives and the end marker.
    [[nodiscard]] QByteArray serverSentEventPayload(const QByteArray &line) const;

    ApiStyle m_apiStyle;
    QByteArray m_buffer;
    //! The data: lines of the event being assembled, which can span several reads.
    QByteArray m_eventPayload;
};
}