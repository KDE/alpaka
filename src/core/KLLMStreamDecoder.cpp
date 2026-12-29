// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "KLLMStreamDecoder.h"

using namespace Qt::StringLiterals;
using namespace KLLMCore;

namespace
{
// A blank line ends a Server-Sent Event, per the SSE framing rules.
bool isEventBoundary(const QByteArray &line)
{
    return line.trimmed().isEmpty();
}
}

KLLMStreamDecoder::KLLMStreamDecoder(ApiStyle apiStyle)
    : m_apiStyle{apiStyle}
{
}

void KLLMStreamDecoder::addData(const QByteArray &data)
{
    m_buffer += data;
}

QList<QJsonDocument> KLLMStreamDecoder::takeChunks()
{
    // Only complete lines are parsed; the tail after the last newline stays buffered until the
    // next addData(), so a chunk split across two reads is reassembled rather than parsed twice.
    const auto lines = m_buffer.split('\n');
    m_buffer = lines.value(lines.size() - 1);

    // Splitting on a newline always yields a trailing element, which is the incomplete line rather
    // than a record. Processing it would read the blank line that ends an event as already seen,
    // and flush a payload whose remaining data: lines have not arrived yet.
    const QList<QByteArray> complete(lines.begin(), lines.end() - 1);

    if (m_apiStyle == Ollama) {
        // Newline-delimited JSON: every complete line is one chunk.
        return parseLines(complete);
    }

    // Server-Sent Events: an event runs until a blank line, so lines are grouped rather than
    // parsed one by one, and their payloads are joined with a newline as the spec requires. The
    // payload is a member because an event can straddle several reads.
    QList<QJsonDocument> chunks;
    for (const auto &line : std::as_const(complete)) {
        if (isEventBoundary(line)) {
            if (!m_eventPayload.isEmpty()) {
                if (const auto parsed = QJsonDocument::fromJson(m_eventPayload); !parsed.isNull()) {
                    chunks.append(parsed);
                }
                m_eventPayload.clear();
            }
            continue;
        }

        const auto unwrapped = serverSentEventPayload(line);
        if (unwrapped.isEmpty()) {
            continue;
        }
        if (!m_eventPayload.isEmpty()) {
            m_eventPayload += '\n';
        }
        m_eventPayload += unwrapped;
    }

    return chunks;
}

QByteArray KLLMStreamDecoder::pendingData() const
{
    return m_buffer;
}

QList<QJsonDocument> KLLMStreamDecoder::parseLines(const QList<QByteArray> &lines) const
{
    QList<QJsonDocument> chunks;
    chunks.reserve(lines.size());
    for (const auto &line : lines) {
        const auto parsed = QJsonDocument::fromJson(line);
        if (!parsed.isNull()) {
            chunks.append(parsed);
        }
    }
    return chunks;
}

QByteArray KLLMStreamDecoder::serverSentEventPayload(const QByteArray &line) const
{
    // The field name is only followed by a colon, and a single space after it is optional per the
    // SSE spec; leading whitespace is not part of the field value.
    auto field = line;
    if (field.endsWith('\r')) {
        field.chop(1);
    }
    if (!field.startsWith("data:"_L1)) {
        return {};
    }

    auto payload = field.mid(5);
    if (payload.startsWith(' ')) {
        payload.remove(0, 1);
    }
    return payload == QByteArrayLiteral("[DONE]") ? QByteArray{} : payload;
}