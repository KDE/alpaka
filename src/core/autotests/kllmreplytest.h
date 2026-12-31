// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include <QObject>

class KLLMReplyTest : public QObject
{
    Q_OBJECT
public:
    explicit KLLMReplyTest(QObject *parent = nullptr);
    ~KLLMReplyTest() override = default;
private Q_SLOTS:
    void shouldAccumulateOllamaStreamContent();
    void shouldAccumulateOpenAIChatStreamContent();
    void shouldAccumulateOnlyOpenAIResponsesDeltaContent();
    void shouldDrainTheTailWhenTheStreamFinishes();
    void shouldFormatShowResponse();
};