// SPDX-FileCopyrightText: 2023-2024 Laurent Montel <montel.org>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "kllmconstantstest.h"
#include "KLLMConstants.h"
#include <QTest>

QTEST_GUILESS_MAIN(KLLMConstantsTest)
KLLMConstantsTest::KLLMConstantsTest(QObject *parent)
    : QObject{parent}
{
}

void KLLMConstantsTest::shouldHaveDefaultValues()
{
    QCOMPARE(KLLMCore::ollamaUrl(), QUrl(QStringLiteral("http://127.0.0.1:11434")));
}

void KLLMConstantsTest::shouldRegisterApiStyleEnum()
{
    const QMetaEnum metaEnum = QMetaEnum::fromType<KLLMCore::ApiStyle>();
    QVERIFY(metaEnum.isValid());
    QCOMPARE(metaEnum.keyCount(), 3);
    QCOMPARE(QString::fromLatin1(metaEnum.valueToKey(KLLMCore::Ollama)), QStringLiteral("Ollama"));
    QCOMPARE(QString::fromLatin1(metaEnum.valueToKey(KLLMCore::OpenAIChat)), QStringLiteral("OpenAIChat"));
    QCOMPARE(QString::fromLatin1(metaEnum.valueToKey(KLLMCore::OpenAIResponses)), QStringLiteral("OpenAIResponses"));
}

#include "moc_kllmconstantstest.cpp"
