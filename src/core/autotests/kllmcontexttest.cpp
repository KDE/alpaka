// SPDX-FileCopyrightText: 2026 Onuralp SEZER <thunderbirdtr@fedoraproject.org>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "kllmcontexttest.h"
#include "KLLMContext.h"
#include <QTest>

using namespace Qt::StringLiterals;
using namespace KLLMCore;

QTEST_GUILESS_MAIN(KLLMContextTest)
KLLMContextTest::KLLMContextTest(QObject *parent)
    : QObject{parent}
{
}

void KLLMContextTest::shouldSerializeRolesForEveryStyle()
{
    KLLMContext context{nullptr};
    context.setSystemPrompt(QStringLiteral("be terse"));
    context.addUserMessage(QStringLiteral("hello"));
    context.addAssistantMessage(QStringLiteral("hi"));

    QCOMPARE(context.size(), 2);

    for (const auto style : {Ollama, OpenAIChat, OpenAIResponses}) {
        const auto array = context.toJsonArray(style);
        QCOMPARE(array.size(), 3);
        QCOMPARE(array[0]["role"_L1].toString(), QStringLiteral("system"));
        QCOMPARE(array[1]["role"_L1].toString(), QStringLiteral("user"));
        QCOMPARE(array[2]["role"_L1].toString(), QStringLiteral("assistant"));
        QCOMPARE(array[1]["content"_L1].toString(), QStringLiteral("hello"));
    }
}

void KLLMContextTest::shouldKeepSystemPromptAcrossClear()
{
    KLLMContext context{nullptr};
    context.setSystemPrompt(QStringLiteral("be terse"));
    context.addUserMessage(QStringLiteral("hello"));

    context.clear();

    QCOMPARE(context.systemPrompt(), QStringLiteral("be terse"));
    QVERIFY(context.isEmpty());

    // The prompt still leads the very next request.
    const auto array = context.toJsonArray();
    QCOMPARE(array.size(), 1);
    QCOMPARE(array[0]["role"_L1].toString(), QStringLiteral("system"));
}

void KLLMContextTest::shouldReplaceSystemPromptInsteadOfAccumulating()
{
    KLLMContext context{nullptr};
    context.setSystemPrompt(QStringLiteral("first"));
    context.setSystemPrompt(QStringLiteral("second"));
    context.setSystemPrompt(QStringLiteral("third"));

    QCOMPARE(context.systemPrompt(), QStringLiteral("third"));

    for (const auto style : {Ollama, OpenAIChat, OpenAIResponses}) {
        const auto array = context.toJsonArray(style);
        QCOMPARE(array.size(), 1);
        QCOMPARE(array[0]["role"_L1].toString(), QStringLiteral("system"));
        QCOMPARE(array[0]["content"_L1].toString(), QStringLiteral("third"));
    }
}

void KLLMContextTest::shouldSendNoSystemMessageWhenUnset()
{
    KLLMContext context{nullptr};
    context.addUserMessage(QStringLiteral("hello"));

    QCOMPARE(context.size(), 1);
    QCOMPARE(context.toJsonArray().size(), 1);
}

void KLLMContextTest::shouldMarkResponsesItemsAsMessages()
{
    KLLMContext context{nullptr};
    context.addUserMessage(QStringLiteral("hello"));
    context.addAssistantMessage(QStringLiteral("hi"));

    for (const auto &item : context.toJsonArray(OpenAIResponses))
        QCOMPARE(item["type"_L1].toString(), QStringLiteral("message"));

    for (const auto style : {Ollama, OpenAIChat}) {
        for (const auto &item : context.toJsonArray(style))
            QVERIFY(!item.toObject().contains("type"_L1));
    }
}

void KLLMContextTest::shouldKeepPlainContentWithoutImages()
{
    const KLLMMessage message{"user"_L1, QStringLiteral("plain")};

    for (const auto style : {Ollama, OpenAIChat, OpenAIResponses}) {
        const auto json = message.toJson(style);
        QVERIFY(json["content"_L1].isString());
        QCOMPARE(json["content"_L1].toString(), QStringLiteral("plain"));
        QVERIFY(!json.contains("images"_L1));
    }
}

void KLLMContextTest::shouldAttachImagesPerStyle()
{
    const KLLMImage image{QStringLiteral("image/png"), QByteArrayLiteral("QUJD")};
    const KLLMMessage message{"user"_L1, QStringLiteral("look"), {image}};

    QCOMPARE(image.toDataUri(), QStringLiteral("data:image/png;base64,QUJD"));

    // Ollama keeps the text as a string and carries the raw base64 in its own array.
    const auto ollama = message.toJson(Ollama);
    QCOMPARE(ollama["content"_L1].toString(), QStringLiteral("look"));
    QCOMPARE(ollama["images"_L1].toArray().size(), 1);
    QCOMPARE(ollama["images"_L1][0].toString(), QStringLiteral("QUJD"));

    // Chat completions turns the content into typed parts holding a data URI.
    const auto chat = message.toJson(OpenAIChat);
    const auto chatParts = chat["content"_L1].toArray();
    QCOMPARE(chatParts.size(), 2);
    QCOMPARE(chatParts[0]["type"_L1].toString(), QStringLiteral("text"));
    QCOMPARE(chatParts[0]["text"_L1].toString(), QStringLiteral("look"));
    QCOMPARE(chatParts[1]["type"_L1].toString(), QStringLiteral("image_url"));
    QCOMPARE(chatParts[1]["image_url"_L1]["url"_L1].toString(), image.toDataUri());

    // Responses uses its own part names and a flat image_url.
    const auto responses = message.toJson(OpenAIResponses);
    const auto responseParts = responses["content"_L1].toArray();
    QCOMPARE(responseParts.size(), 2);
    QCOMPARE(responseParts[0]["type"_L1].toString(), QStringLiteral("input_text"));
    QCOMPARE(responseParts[1]["type"_L1].toString(), QStringLiteral("input_image"));
    QCOMPARE(responseParts[1]["image_url"_L1].toString(), image.toDataUri());
}

void KLLMContextTest::shouldRefuseMessageWithBrokenAttachment()
{
    KLLMContext context{nullptr};
    QString error;
    connect(&context, &KLLMContext::attachmentError, &context, [&](const QString &message) {
        error = message;
    });

    context.addUserMessage(QStringLiteral("see @[[file:///nonexistent-alpaka-test-file.txt]]"));

    QVERIFY(!error.isEmpty());
    QCOMPARE(context.size(), 0);
    QVERIFY(context.toJsonArray().isEmpty());
}

#include "moc_kllmcontexttest.cpp"
