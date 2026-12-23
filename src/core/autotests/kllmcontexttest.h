// SPDX-FileCopyrightText: 2026 Onuralp SEZER <thunderbirdtr@fedoraproject.org>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include <QObject>

class KLLMContextTest : public QObject
{
    Q_OBJECT
public:
    explicit KLLMContextTest(QObject *parent = nullptr);
    ~KLLMContextTest() override = default;
private Q_SLOTS:
    void shouldSerializeRolesForEveryStyle();
    void shouldKeepSystemPromptAcrossClear();
    void shouldReplaceSystemPromptInsteadOfAccumulating();
    void shouldSendNoSystemMessageWhenUnset();
    void shouldMarkResponsesItemsAsMessages();
    void shouldKeepPlainContentWithoutImages();
    void shouldAttachImagesPerStyle();
    void shouldRefuseMessageWithBrokenAttachment();
};
