// SPDX-FileCopyrightText: 2023 Loren Burkholder <computersemiexpert@outlook.com>
// SPDX-FileCopyrightText: 2023 Klarälvdalens Datakonsult AB, a KDAB Group company <info@kdab.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include "kllmcore_export.h"

#include "KLLMConstants.h"
#include "KLLMReply.h"
#include "KLLMRequest.h"
#include <QNetworkRequest>
#include <QPointer>
class QNetworkAccessManager;
class QNetworkReply;
namespace KLLMCore
{
/**
 * @brief The KLLMInterface class provides an interface around the LLM API.
 *
 * KLLM is designed to feel similar to Qt Network. This means that all LLM requests must be routed through a central
 * KLLMInterface object.
 *
 * To request a message or completion from the LLM, first create a KLLMRequest object with the desired message. Choose the
 * model from models() that you wish to use for this request and set it on the KLLMRequest. Then call getCompletion(),
 * passing your KLLMRequest object. You will recieve a KLLMReply object; connect to KLLMReply::contentAdded() if you wish to
 * receive content updates as they arrive from the server or connect to KLLMReply::finished() if you prefer to have the whole
 * message delivered at once.
 *
 * You should not request any completions (or otherwise use this class) until ready() returns true. Using the interface
 * before it is ready can cause problems; for example, the interface may not have loaded the available models yet or the
 * backend could be unreachable.
 */
class KLLMCORE_EXPORT KLLMInterface : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged FINAL)
    Q_PROPERTY(bool hasError READ hasError NOTIFY hasErrorChanged FINAL)
    Q_PROPERTY(QStringList models READ models NOTIFY modelsChanged FINAL)
    Q_PROPERTY(QString serverUrl READ serverUrl WRITE setServerUrl NOTIFY serverUrlChanged FINAL)
    Q_PROPERTY(bool supportsModelInfo READ supportsModelInfo NOTIFY apiStyleChanged FINAL)

public:
    /**
     * @brief Creates a KLLMInterface.
     * @param parent The parent QObject.
     */
    explicit KLLMInterface(QObject *parent = nullptr);

    /**
     * @brief Creates a KLLMInterface with the url set to \a serverUrl.
     * @param serverUrl The URL to the instance serving the LLM.
     * @param parent The parent QObject.
     */
    explicit KLLMInterface(const QString &serverUrl, QObject *parent = nullptr);

    /**
     * @brief Creates a KLLMInterface with the url set to \a serverUrl.
     * @param serverUrl The URL to the LLM server instance.
     * @param parent The parent QObject.
     */
    explicit KLLMInterface(const QUrl &serverUrl, QObject *parent = nullptr);

    /**
     * @brief Check whether the interface is ready.
     *
     * You should not use the interface until ready() returns true: until then the backend may be unreachable or the
     * model list may not have loaded yet.
     *
     * ready() reports that the backend answered, not that it has models — a server answering with an empty model list
     * is still ready. Check models() before picking a default model; requests that do not name a model are refused
     * while the list is empty.
     *
     * If the interface encounters an error, ready() will return false. However, do not use ready() to indicate to the user that the interface is in an error
     * state, as the interface could be in the process of making its initial connection. Instead, you should use hasError() to check for an error state.
     * Additionally, you should connect to errorOccurred() to handle errors as they arise.
     *
     * @return Returns whether the interface is ready.
     */
    [[nodiscard]] bool ready() const;

    /**
     * @brief Check whether the interface is in an error state.
     *
     * After you handle an error from errorEmitted(), you should monitor this property. When it becomes \c false, you can safely resume operations.
     *
     * @return Returns whether the interface is in an error state.
     */
    [[nodiscard]] bool hasError() const;

    /**
     * @brief Retrieve a list of models supported by the LLM backend.
     *
     * When creating a KLLMRequest, you should choose a model from this list for the request. If you do not specify a model,
     * the request will probably fail.
     *
     * @return Returns a QStringList containing all valid models for this interface.
     */
    [[nodiscard]] QStringList models() const;

    /**
     * @brief Get the URL to the LLM server instance.
     * @return The URL for the LLM server instance.
     */
    [[nodiscard]] QString serverUrl() const;

    /**
     * @brief Set the URL to the LLM server instance.
     *
     * LLM servers can be self-hosted, users may wish to use different instances. Use this function to set the URL to the desired instance. It should
     * \a not contain the \c /api portion of the URL.
     *
     * @param serverUrl The new URL for the LLM server instance.
     */
    void setServerUrl(const QString &serverUrl);

    /**
     * @brief A convenience overload of setServerUrl() that takes a QUrl.
     * @param serverUrl The new URL for the LLM server instance.
     */
    void setServerUrl(const QUrl &serverUrl);

    /**
     * @brief Get the API the server is addressed with.
     */
    [[nodiscard]] ApiStyle apiStyle() const;

    /**
     * @brief Set the API the server is addressed with.
     *
     * Only the Ollama style carries the advanced generation parameters.
     */
    void setApiStyle(ApiStyle apiStyle);

    /**
     * @brief Get the bearer token sent to the server.
     */
    [[nodiscard]] QString apiKey() const;

    /**
     * @brief Set the bearer token sent to the server, empty to send no authorization header.
     */
    void setApiKey(const QString &apiKey);

    /**
     * @brief Whether the server can report model info, which only the Ollama API does.
     */
    [[nodiscard]] bool supportsModelInfo() const;

public Q_SLOTS:
    /**
     * @brief Request a completion from the LLM.
     *
     * Calling this function starts a request to the LLM backend. You should use the returned KLLMReply pointer to track the
     * status of the LLM's response. Once the KLLMReply emits KLLMReply::finished(), it is your responsibility to either
     * track or delete the KLLMReply; auto-deleting is not implemented yet.// Parameters
     *
     * Ollama API for /chat:
     *     model: (required) the model name
     *     messages: the messages of the chat, this can be used to keep a chat memory
     *     tools: list of tools in JSON for the model to use if supported
     *     think: (for thinking models) should the model think before responding?
     *
     *     The message object has the following fields:
     *       role: the role of the message, either system, user, assistant, or tool
     *       content: the content of the message
     *       thinking: (for thinking models) the model's thinking process
     *       images (optional): a list of images to include in the message (for multimodal models such as llava)
     *       tool_calls (optional): a list of tools in JSON that the model wants to use
     *       tool_name (optional): add the name of the tool that was executed to inform the model of the result
     *
     * @param request The request object that will be used to create the actual LLM request.
     * @return Returns a pointer to a KLLMReply that can be used to track the progress of the reply,
     * or \c nullptr if the interface is not ready, or if the request names no model while the server
     * reports none.
     */
    KLLMReply *getCompletion(const KLLMRequest &request);

    /**
     * @brief Request model info from the LLM server.
     *
     * Calling this function starts a request to the LLM backend. You should use the returned KLLMReply pointer to track the
     * status of the LLM's response. Once the KLLMReply emits KLLMReply::finished(), it is your responsibility to either
     * track or delete the KLLMReply; auto-deleting is not implemented yet.
     *
     * @param request The request object that will be used to create the actual LLM request.
     * @return Returns a pointer to a KLLMReply that can be used to track the progress of the reply,
     * or \c nullptr if the interface is not ready, or if the request names no model while the server
     * reports none.
     */
    KLLMReply *getModelInfo(const KLLMRequest &request);

    /**
     * @brief Reload the LLM interface.
     *
     * Reloading the interface can be used to check if a network error is gone or to see if the available models have changed.
     */
    void reload();

Q_SIGNALS:
    /**
     * @brief This signal is emitted when any completion requested by the interface is completed.
     * @param replyText Contains the text of the completion.
     */
    void finished(const QString &replyText);

    void readyChanged();
    void hasErrorChanged();
    void modelsChanged();
    void serverUrlChanged();
    void apiStyleChanged();
    void apiKeyChanged();

    /**
     * @brief An error occurred while communicating with the interface.
     * @param message Contains the human readable error message.
     */
    void errorOccurred(const QString &message);

private:
    //! The request body for getCompletion(), shaped for the current API style.
    [[nodiscard]] QJsonObject completionPayload(const KLLMRequest &request) const;

    //! A request for \a path, carrying the API key when there is one.
    [[nodiscard]] QNetworkRequest networkRequest(const QString &path) const;

    QNetworkAccessManager *const m_manager;
    QStringList m_models;
    bool m_ready = false;
    bool m_hasError = false;
    QString m_serverUrl;
    QString m_apiKey;
    ApiStyle m_apiStyle = Ollama;
    QMetaObject::Connection m_serverCheck;
    //! The server-check reply currently in flight, freed by its handler or by the next reload().
    QPointer<QNetworkReply> m_serverCheckReply;
};
}
