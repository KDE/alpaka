// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "kllmreplytest.h"
#include "KLLMReply.h"

#include <QNetworkReply>
#include <QTest>
#include <cstring>

using namespace Qt::StringLiterals;
using namespace KLLMCore;

namespace
{
// Hands out scripted bytes and fires the signals a real reply would, so KLLMReply can be
// exercised without a server.
class FakeNetworkReply : public QNetworkReply
{
public:
    explicit FakeNetworkReply(QObject *parent = nullptr)
        : QNetworkReply{parent}
    {
        open(QIODevice::ReadOnly);
    }

    //! Appends bytes and announces them the way a downloadProgress signal would.
    void feed(const QByteArray &data)
    {
        m_pending += data;
        m_total += data.size();
        Q_EMIT downloadProgress(m_total, m_total);
    }

    //! Appends bytes without announcing them, mimicking a chunk that lands after the last progress signal.
    void feedQuietly(const QByteArray &data)
    {
        m_pending += data;
    }

    void finish()
    {
        Q_EMIT finished();
    }

private:
    qint64 readData(char *data, qint64 maxlen) override
    {
        const auto count = qMin(maxlen, static_cast<qint64>(m_pending.size()));
        std::memcpy(data, m_pending.constData(), count);
        m_pending.remove(0, count);
        return count;
    }

    void abort() override
    {
    }

    QByteArray m_pending;
    qint64 m_total = 0;
};

// KLLMReply's constructor is protected, so the test reaches it through a derived class.
class TestReply : public KLLMReply
{
public:
    explicit TestReply(QNetworkReply *reply, RequestTypes type, ApiStyle style)
        : KLLMReply{reply, nullptr, type, style}
    {
    }
};
}

QTEST_GUILESS_MAIN(KLLMReplyTest)

KLLMReplyTest::KLLMReplyTest(QObject *parent)
    : QObject{parent}
{
}

void KLLMReplyTest::shouldAccumulateOllamaStreamContent()
{
    FakeNetworkReply networkReply;
    TestReply reply{&networkReply, KLLMReply::RequestTypes::StreamingGenerate, Ollama};

    QCOMPARE(reply.readResponse(), QString());

    networkReply.feed("{\"message\":{\"content\":\"Hel\"}}\n");
    QCOMPARE(reply.readResponse(), QStringLiteral("Hel"));

    networkReply.feed("{\"message\":{\"content\":\"lo\"}}\n");
    QCOMPARE(reply.readResponse(), QStringLiteral("Hello"));
}

void KLLMReplyTest::shouldAccumulateOpenAIChatStreamContent()
{
    FakeNetworkReply networkReply;
    TestReply reply{&networkReply, KLLMReply::RequestTypes::StreamingGenerate, OpenAIChat};

    networkReply.feed("data: {\"choices\":[{\"delta\":{\"content\":\"Hel\"}}]}\n\n");
    QCOMPARE(reply.readResponse(), QStringLiteral("Hel"));

    networkReply.feed("data: {\"choices\":[{\"delta\":{\"content\":\"lo\"}}]}\n\n");
    QCOMPARE(reply.readResponse(), QStringLiteral("Hello"));
}

void KLLMReplyTest::shouldAccumulateOnlyOpenAIResponsesDeltaContent()
{
    FakeNetworkReply networkReply;
    TestReply reply{&networkReply, KLLMReply::RequestTypes::StreamingGenerate, OpenAIResponses};

    networkReply.feed("data: {\"type\":\"response.output_text.delta\",\"delta\":\"Hel\"}\n\n");
    networkReply.feed("data: {\"type\":\"response.completed\"}\n\n");
    QCOMPARE(reply.readResponse(), QStringLiteral("Hel"));

    networkReply.feed("data: {\"type\":\"response.output_text.delta\",\"delta\":\"lo\"}\n\n");
    QCOMPARE(reply.readResponse(), QStringLiteral("Hello"));
}

void KLLMReplyTest::shouldDrainTheTailWhenTheStreamFinishes()
{
    FakeNetworkReply networkReply;
    TestReply reply{&networkReply, KLLMReply::RequestTypes::StreamingGenerate, Ollama};

    networkReply.feed("{\"message\":{\"content\":\"Hel\"}}\n");
    // The last line lands after the final progress signal and only the finished handler can see it.
    networkReply.feedQuietly("{\"message\":{\"content\":\"lo\"}}\n");
    networkReply.finish();

    QCOMPARE(reply.readResponse(), QStringLiteral("Hello"));
}

void KLLMReplyTest::shouldFormatShowResponse()
{
    FakeNetworkReply networkReply;
    TestReply reply{&networkReply, KLLMReply::RequestTypes::Show, Ollama};

    networkReply.feed(
        "{\"template\":\"tpl\",\"modelfile\":\"mf\",\"parameters\":\"params\","
        "\"details\":{\"a\":1},\"model_info\":{\"b\":2}}");

    QCOMPARE(reply.readResponse(),
             QStringLiteral("## Template: \n```\ntpl\n```\n"
                            "## Modelfile: \n```\nmf\n```\n"
                            "## Parameters: \n```\nparams\n```\n"
                            "## Details: \n```\n{\n    \"a\": 1\n}\n\n```\n"
                            "## Model Info: \n```\n{\n    \"b\": 2\n}\n\n```\n"));
}

#include "moc_kllmreplytest.cpp"