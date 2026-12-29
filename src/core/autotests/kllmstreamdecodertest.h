// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include <QObject>

class KLLMStreamDecoderTest : public QObject
{
    Q_OBJECT
public:
    explicit KLLMStreamDecoderTest(QObject *parent = nullptr);
    ~KLLMStreamDecoderTest() override = default;
private Q_SLOTS:
    void shouldDecodeNewlineDelimitedOllamaChunks();
    void shouldDecodeServerSentEventChunks();
    void shouldDecodeResponsesDeltaChunks();
    void shouldIgnoreServerSentEventMetadata();
    void shouldJoinMultiLineServerSentEventPayloads();
    void shouldReassembleEventSplitAcrossReads();
    void shouldAcceptServerSentEventWithoutSpaceAfterColon();
    void shouldDecodeServerSentEventWithCrlFraming();
    void shouldReassembleChunksSplitAcrossReads();
    void shouldDropUnparsableLines();
    void shouldKeepPendingTailForTheCaller();
};