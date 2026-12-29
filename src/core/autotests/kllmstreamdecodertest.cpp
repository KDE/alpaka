// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "kllmstreamdecodertest.h"
#include "KLLMStreamDecoder.h"
#include <QJsonObject>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace KLLMCore;

QTEST_GUILESS_MAIN(KLLMStreamDecoderTest)
KLLMStreamDecoderTest::KLLMStreamDecoderTest(QObject *parent)
    : QObject{parent}
{
}

void KLLMStreamDecoderTest::shouldDecodeNewlineDelimitedOllamaChunks()
{
    KLLMStreamDecoder decoder{Ollama};
    decoder.addData("{\"message\":{\"content\":\"Hel\"}}\n{\"message\":{\"content\":\"lo\"}}\n");

    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 2);
    QCOMPARE(chunks[0].object()["message"_L1]["content"_L1].toString(), QStringLiteral("Hel"));
    QCOMPARE(chunks[1].object()["message"_L1]["content"_L1].toString(), QStringLiteral("lo"));
}

void KLLMStreamDecoderTest::shouldDecodeServerSentEventChunks()
{
    KLLMStreamDecoder decoder{OpenAIChat};
    decoder.addData(
        "data: {\"choices\":[{\"delta\":{\"content\":\"Hel\"}}]}\n\n"
        "data: {\"choices\":[{\"delta\":{\"content\":\"lo\"}}]}\n\n");

    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 2);
    QCOMPARE(chunks[0].object()["choices"_L1][0]["delta"_L1]["content"_L1].toString(), QStringLiteral("Hel"));
    QCOMPARE(chunks[1].object()["choices"_L1][0]["delta"_L1]["content"_L1].toString(), QStringLiteral("lo"));
}

void KLLMStreamDecoderTest::shouldDecodeResponsesDeltaChunks()
{
    KLLMStreamDecoder decoder{OpenAIResponses};
    decoder.addData(
        "data: {\"type\":\"response.output_text.delta\",\"delta\":\"Hel\"}\n\n"
        "data: {\"type\":\"response.completed\"}\n\n");

    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 2);
    QCOMPARE(chunks[0].object()["delta"_L1].toString(), QStringLiteral("Hel"));
    // The completed event carries no text of its own, but is still a parsed chunk.
    QCOMPARE(chunks[1].object()["type"_L1].toString(), QStringLiteral("response.completed"));
}

void KLLMStreamDecoderTest::shouldIgnoreServerSentEventMetadata()
{
    KLLMStreamDecoder decoder{OpenAIChat};
    decoder.addData(
        ": keep-alive\n\n"
        "event: message\n"
        "id: 7\n"
        "retry: 100\n"
        "data: {\"choices\":[{\"delta\":{\"content\":\"hi\"}}]}\n\n"
        "data: [DONE]\n\n");

    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 1);
    QCOMPARE(chunks[0].object()["choices"_L1][0]["delta"_L1]["content"_L1].toString(), QStringLiteral("hi"));
}

void KLLMStreamDecoderTest::shouldJoinMultiLineServerSentEventPayloads()
{
    // The SSE spec permits one event to carry several data: lines, joined with a newline. Parsing
    // them as separate documents drops the event.
    KLLMStreamDecoder decoder{OpenAIChat};
    decoder.addData(
        "data: {\"choices\":[\n"
        "data: {\"delta\":{\"content\":\"hi\"}}]}\n\n");

    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 1);
    QCOMPARE(chunks[0].object()["choices"_L1][0]["delta"_L1]["content"_L1].toString(), QStringLiteral("hi"));
}

void KLLMStreamDecoderTest::shouldReassembleEventSplitAcrossReads()
{
    // An event ends on a blank line, which can land in a later read than its data line. The
    // payload has to survive that boundary instead of being flushed as a broken document.
    KLLMStreamDecoder decoder{OpenAIChat};
    decoder.addData("data: {\"choices\":[\n");
    QCOMPARE(decoder.takeChunks().size(), 0);

    decoder.addData("data: {\"delta\":{\"content\":\"hi\"}}]}\n\n");
    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 1);
    QCOMPARE(chunks[0].object()["choices"_L1][0]["delta"_L1]["content"_L1].toString(), QStringLiteral("hi"));
}

void KLLMStreamDecoderTest::shouldAcceptServerSentEventWithoutSpaceAfterColon()
{
    KLLMStreamDecoder decoder{OpenAIChat};
    decoder.addData("data:{\"choices\":[{\"delta\":{\"content\":\"hi\"}}]}\n\n");

    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 1);
    QCOMPARE(chunks[0].object()["choices"_L1][0]["delta"_L1]["content"_L1].toString(), QStringLiteral("hi"));
}

void KLLMStreamDecoderTest::shouldDecodeServerSentEventWithCrlFraming()
{
    KLLMStreamDecoder decoder{OpenAIChat};
    decoder.addData("data: {\"choices\":[{\"delta\":{\"content\":\"hi\"}}]}\r\n\r\n");

    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 1);
    QCOMPARE(chunks[0].object()["choices"_L1][0]["delta"_L1]["content"_L1].toString(), QStringLiteral("hi"));
}

void KLLMStreamDecoderTest::shouldReassembleChunksSplitAcrossReads()
{
    // A chunk can straddle two reads, so the tail has to stay buffered rather than be parsed.
    KLLMStreamDecoder decoder{Ollama};
    decoder.addData("{\"message\":{\"cont");
    QCOMPARE(decoder.takeChunks().size(), 0);
    QCOMPARE(decoder.pendingData(), QByteArrayLiteral("{\"message\":{\"cont"));

    decoder.addData("ent\":\"hi\"}}\n");
    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 1);
    QCOMPARE(chunks[0].object()["message"_L1]["content"_L1].toString(), QStringLiteral("hi"));
}

void KLLMStreamDecoderTest::shouldDropUnparsableLines()
{
    KLLMStreamDecoder decoder{Ollama};
    decoder.addData("not json\n{\"message\":{\"content\":\"hi\"}}\n\n");

    const auto chunks = decoder.takeChunks();
    QCOMPARE(chunks.size(), 1);
    QCOMPARE(chunks[0].object()["message"_L1]["content"_L1].toString(), QStringLiteral("hi"));
}

void KLLMStreamDecoderTest::shouldKeepPendingTailForTheCaller()
{
    // A failed request's error body can arrive after the last complete line, so the decoder has to
    // hand back what it is still holding rather than swallow it.
    KLLMStreamDecoder decoder{OpenAIChat};
    decoder.addData("data: {\"choices\":[]}");

    QCOMPARE(decoder.takeChunks().size(), 0);
    QCOMPARE(decoder.pendingData(), QByteArrayLiteral("data: {\"choices\":[]}"));
}

#include "moc_kllmstreamdecodertest.cpp"