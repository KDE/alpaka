// SPDX-FileCopyrightText: 2023-2024 Laurent Montel <montel.org>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include "KLLMConstants.h"
#include "kllmcore_export.h"
#include <KLocalizedString>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QVector>

namespace KLLMCore
{
/**
 * @brief An image attached to a message, kept base64 encoded as every API expects it that way.
 */
struct KLLMCORE_EXPORT KLLMImage {
    QString mimeType;
    QByteArray base64;

    /**
     * @brief The image as a data URI, the form used by the OpenAI APIs.
     */
    [[nodiscard]] QString toDataUri() const;
};

/**
 * @brief The KLLMMessage class keeps data of each message.
 *
 * Model options like 'thinking' should be placed in this class
 */
class KLLMCORE_EXPORT KLLMMessage
{
public:
    QString role;
    QString content;
    QVector<KLLMImage> images;

    KLLMMessage() = default;

    KLLMMessage(const QString &role, const QString &content, const QVector<KLLMImage> &images = {});

    /**
     * @brief Serializes the message in the format expected by \a style.
     */
    [[nodiscard]] QJsonObject toJson(ApiStyle style = Ollama) const;
};
/**
 * @brief The KLLMContent class provides a container for history of messages sent and received.
 *
 * This class provides methods to add messages with different roles so it can transfer it between modules.
 *
 * Eventually its content will be converted to the appropriate format to be sent to a target model by the interface layer.
 *
 * Methods are self explaining
 */
class KLLMCORE_EXPORT KLLMContext : public QObject
{
    Q_OBJECT

public:
    KLLMContext(QObject *parent);

    /**
     * @brief Adds a user message, expanding \c @[[...]] mentions of local files.
     *
     * If an attachment cannot be read or is unsupported, the message is not added and
     * attachmentError() is emitted instead, so a silently degraded prompt never reaches the server.
     */
    void addUserMessage(const QString &content);

    void addAssistantMessage(const QString &content);

    /**
     * @brief Sets the prompt sent as the system message, replacing whatever was set before.
     *
     * The prompt is held apart from the conversation history: it is replayed on every request and survives
     * clear(), so setting it repeatedly cannot accumulate duplicates.
     */
    void setSystemPrompt(const QString &prompt);

    [[nodiscard]] QString systemPrompt() const;

    [[nodiscard]] const QVector<KLLMMessage> &messages() const;

    /**
     * @brief Drops the conversation history, keeping the system prompt.
     */
    void clear();

    /**
     * @brief The number of conversation messages, excluding the system prompt.
     */
    [[nodiscard]] int size() const;

    //! Whether the conversation holds no message yet, ignoring the system prompt.
    [[nodiscard]] bool isEmpty() const;

    [[nodiscard]] QJsonArray toJsonArray(ApiStyle style = Ollama) const;

    [[nodiscard]] QJsonDocument toJsonDocument() const;

Q_SIGNALS:
    /**
     * @brief Emitted when an attachment in a message could not be included.
     *
     * addUserMessage() emits this and adds nothing when parsing fails.
     *
     * @param message A human readable description of what failed.
     */
    void attachmentError(const QString &message);

private:
    QVector<KLLMMessage> m_messages;
    QString m_systemPrompt;
    QString parseMentions(const QString &message, QVector<KLLMImage> &imagesOut, QString &errorOut);
    void handleFileUrl(const QUrl &url, QString &replacement, QString &error, QVector<KLLMImage> &imagesOut);
};
}
