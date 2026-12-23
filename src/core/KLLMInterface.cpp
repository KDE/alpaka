// SPDX-FileCopyrightText: 2023 Loren Burkholder <computersemiexpert@outlook.com>
// SPDX-FileCopyrightText: 2023 Klarälvdalens Datakonsult AB, a KDAB Group company <info@kdab.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "KLLMInterface.h"

#include <KLocalizedString>

#include "kllmcoresettings.h"
#include <QBuffer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>

using namespace Qt::StringLiterals;
using namespace KLLMCore;

KLLMInterface::KLLMInterface(QObject *parent)
    : KLLMInterface{QString{}, parent}
{
}

KLLMInterface::KLLMInterface(const QString &serverUrl, QObject *parent)
    : QObject{parent}
    , m_manager{new QNetworkAccessManager{this}}
    , m_serverUrl{serverUrl}
{
    if (!m_serverUrl.isEmpty())
        reload();
}

KLLMInterface::KLLMInterface(const QUrl &serverUrl, QObject *parent)
    : KLLMInterface{serverUrl.toString(), parent}
{
}

bool KLLMInterface::ready() const
{
    return m_ready && !m_hasError;
}

bool KLLMInterface::hasError() const
{
    return m_hasError;
}

QStringList KLLMInterface::models() const
{
    return m_models;
}

#if 0
void KLLMInterface::deleteModel(const QString &modelName)
{
    Q_ASSERT(ready());

    QNetworkRequest req{QUrl::fromUserInput(m_serverUrl + QStringLiteral("/api/delete"))};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QJsonObject data;
    data["name"_L1] = modelName;

    // Delete resource doesn't take argument. Need to look at how to do it.
    auto buf = new QBuffer{this};
    buf->setData(QJsonDocument(data).toJson(QJsonDocument::Compact));

    auto reply = new KLLMReply{m_manager->deleteResource(req, buf), this};
    connect(reply, &KLLMReply::finished, this, [this, reply, buf] {
        Q_EMIT finished(reply->readResponse());
        buf->deleteLater();
    });
}
#endif

QJsonObject KLLMInterface::completionPayload(const KLLMRequest &request) const
{
    const auto settings = KLLMCoreSettings::self();

    QJsonObject data;
    data["model"_L1] = request.model().isEmpty() ? m_models.constFirst() : request.model();
    data["stream"_L1] = true;

    data[m_apiStyle == OpenAIResponses ? "input"_L1 : "messages"_L1] = request.context()->toJsonArray(m_apiStyle);

    if (m_apiStyle == Ollama) {
        QJsonObject opts;
        opts["num_ctx"_L1] = settings->numCtx();
        opts["repeat_last_n"_L1] = settings->repeatLastN();
        opts["repeat_penalty"_L1] = settings->repeatPenalty();
        opts["seed"_L1] = settings->seed();
        opts["temperature"_L1] = settings->temperature();
        opts["num_predict"_L1] = settings->numPredict();
        opts["top_k"_L1] = settings->topK();
        opts["top_p"_L1] = settings->topP();
        opts["min_p"_L1] = settings->minP();
        data["options"_L1] = opts;
        return data;
    }

    data["temperature"_L1] = settings->temperature();
    data["top_p"_L1] = settings->topP();

    if (m_apiStyle == OpenAIResponses) {
        // Conversations are replayed in full, so there is no reason to have the server keep them.
        data["store"_L1] = false;
        if (settings->numPredict() >= 0) {
            data["max_output_tokens"_L1] = settings->numPredict();
        }
        return data;
    }

    // Without this the final chunk carries no token counts.
    data["stream_options"_L1] = QJsonObject{{"include_usage"_L1, true}};
    if (settings->seed() >= 0) {
        data["seed"_L1] = settings->seed();
    }
    if (settings->numPredict() >= 0) {
        // max_completion_tokens is the newer name, but most compatible servers only read this one.
        data["max_tokens"_L1] = settings->numPredict();
    }

    return data;
}

QNetworkRequest KLLMInterface::networkRequest(const QString &path) const
{
    // Composed against the stored base URL: QUrl::fromUserInput() is for user-typed text, and plain
    // concatenation would double the slash when the base URL carries a trailing one. A path prefix
    // on the base URL (a reverse proxy) is kept.
    QUrl url{m_serverUrl};
    QString basePath = url.path();
    if (basePath.endsWith(QStringLiteral("/"))) {
        basePath.chop(1);
    }
    url.setPath(basePath + path);

    QNetworkRequest req{url};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    if (!m_apiKey.isEmpty()) {
        req.setRawHeader("Authorization", "Bearer " + m_apiKey.toUtf8());
    }
    return req;
}

KLLMReply *KLLMInterface::getCompletion(const KLLMRequest &request)
{
    if (!ready()) {
        Q_EMIT errorOccurred(i18n("The interface is not ready."));
        return nullptr;
    }
    // ready() no longer implies a non-empty model list, so the default-model fallback needs its own
    // guard before completionPayload() reaches for constFirst().
    if (request.model().isEmpty() && m_models.isEmpty()) {
        Q_EMIT errorOccurred(i18n("The server reports no models."));
        return nullptr;
    }

    qDebug() << "Outgoing request:" << request;

    const auto path = m_apiStyle == Ollama ? QStringLiteral("/api/chat")
        : m_apiStyle == OpenAIResponses    ? QStringLiteral("/v1/responses")
                                           : QStringLiteral("/v1/chat/completions");

    auto buf = new QBuffer{this};
    buf->setData(QJsonDocument(completionPayload(request)).toJson(QJsonDocument::Compact));
    auto reply = new KLLMReply{m_manager->post(networkRequest(path), buf), this, KLLMReply::RequestTypes::StreamingGenerate, m_apiStyle};
    connect(reply, &KLLMReply::finished, this, [this, reply, buf] {
        Q_EMIT finished(reply->readResponse());
        buf->deleteLater();
    });
    return reply;
}

bool KLLMInterface::supportsModelInfo() const
{
    return m_apiStyle == Ollama;
}

KLLMReply *KLLMInterface::getModelInfo(const KLLMRequest &request)
{
    if (!ready()) {
        Q_EMIT errorOccurred(i18n("The interface is not ready."));
        return nullptr;
    }
    if (request.model().isEmpty() && m_models.isEmpty()) {
        Q_EMIT errorOccurred(i18n("The server reports no models."));
        return nullptr;
    }
    Q_ASSERT(supportsModelInfo());

    QJsonObject data;
    data["model"_L1] = request.model().isEmpty() ? m_models.constFirst() : request.model();

    auto buf = new QBuffer{this};
    buf->setData(QJsonDocument(data).toJson(QJsonDocument::Compact));

    auto reply = new KLLMReply{m_manager->post(networkRequest(QStringLiteral("/api/show")), buf), this, KLLMReply::RequestTypes::Show, m_apiStyle};
    connect(reply, &KLLMReply::finished, this, [this, reply, buf] {
        Q_EMIT finished(reply->readResponse());
        buf->deleteLater();
    });
    return reply;
}

void KLLMInterface::reload()
{
    if (m_serverCheck) {
        disconnect(m_serverCheck);
        m_serverCheck = {};
    }
    if (m_serverCheckReply) {
        // The handler was just disconnected, so nothing else would ever free the previous reply.
        m_serverCheckReply->abort();
        m_serverCheckReply->deleteLater();
        m_serverCheckReply.clear();
    }

    const auto path = m_apiStyle == Ollama ? QStringLiteral("/api/tags") : QStringLiteral("/v1/models");
    auto rep = m_manager->get(networkRequest(path));
    m_serverCheckReply = rep;
    m_serverCheck = connect(rep, &QNetworkReply::finished, this, [this, rep] {
        rep->deleteLater();
        if (m_serverCheckReply == rep) {
            m_serverCheckReply.clear();
        }
        if (rep->error() != QNetworkReply::NoError) {
            Q_EMIT errorOccurred(i18nc("%1 is an URL, %2 an error description", "Failed to connect to interface at %1: %2", m_serverUrl, rep->errorString()));
            m_hasError = true;
            Q_EMIT readyChanged();
            Q_EMIT hasErrorChanged();
            return;
        }

        const auto json = QJsonDocument::fromJson(rep->readAll());
        const auto ollama = m_apiStyle == Ollama;
        const auto models = json[ollama ? "models"_L1 : "data"_L1].toArray();
        m_models.clear();
        for (const QJsonValue &model : models) {
            m_models.push_back(model[ollama ? "name"_L1 : "id"_L1].toString());
        }
        Q_EMIT modelsChanged();

        // A server that answers with an empty model list is still reachable; conflating the two made
        // the UI claim "Interface Not Found" over a healthy connection.
        m_ready = true;
        m_hasError = false;
        Q_EMIT readyChanged();
        Q_EMIT hasErrorChanged();
    });
}

QString KLLMInterface::serverUrl() const
{
    return m_serverUrl;
}

void KLLMInterface::setServerUrl(const QString &serverUrl)
{
    if (m_serverUrl == serverUrl)
        return;
    m_serverUrl = serverUrl;
    Q_EMIT serverUrlChanged();
    reload();
}

void KLLMInterface::setServerUrl(const QUrl &serverUrl)
{
    setServerUrl(serverUrl.toString());
}

ApiStyle KLLMInterface::apiStyle() const
{
    return m_apiStyle;
}

void KLLMInterface::setApiStyle(ApiStyle apiStyle)
{
    if (m_apiStyle == apiStyle)
        return;
    m_apiStyle = apiStyle;
    Q_EMIT apiStyleChanged();
    if (!m_serverUrl.isEmpty())
        reload();
}

QString KLLMInterface::apiKey() const
{
    return m_apiKey;
}

void KLLMInterface::setApiKey(const QString &apiKey)
{
    if (m_apiKey == apiKey)
        return;
    m_apiKey = apiKey;
    Q_EMIT apiKeyChanged();
    if (!m_serverUrl.isEmpty())
        reload();
}

#include "moc_KLLMInterface.cpp"
