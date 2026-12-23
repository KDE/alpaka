// SPDX-FileCopyrightText: 2023-2024 Laurent Montel <montel.org>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "KLLMContext.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QMimeDatabase>

using namespace Qt::StringLiterals;
using namespace KLLMCore;

KLLMContext::KLLMContext(QObject *parent)
    : QObject{parent}
{
}

void KLLMContext::handleFileUrl(const QUrl &url, QString &replacement, QString &error, QVector<KLLMImage> &imagesOut)
{
    const QString localPath = url.toLocalFile();
    QFileInfo info(localPath);

    if (!info.exists()) {
        error = error % QStringLiteral("File does not exist: %1\n").arg(localPath);
        return;
    }

    if (info.isDir()) {
        QDirIterator it(info.absoluteFilePath(), QDir::NoDotAndDotDot | QDir::AllEntries, QDirIterator::Subdirectories);
        QString concatenator;
        while (it.hasNext()) {
            it.next();
            handleFileUrl(QUrl::fromLocalFile(it.fileInfo().absoluteFilePath()), concatenator, error, imagesOut);
            replacement = replacement % concatenator;
            concatenator.clear();
        }
        return;
    }

    if (!info.isFile()) {
        error = error % QStringLiteral("Not a regular file: %1\n").arg(localPath);
        return;
    }

    QMimeDatabase db;
    QMimeType mime = db.mimeTypeForFile(info, QMimeDatabase::MatchContent);
    replacement = localPath + QStringLiteral(":\r"); // Giving the model the path will give some context
    QFile file(localPath);
    if (!file.open(QIODevice::ReadOnly)) {
        error += QStringLiteral("Cannot open file: %1\n").arg(localPath);
        return;
    }

    if (mime.name().startsWith(QStringLiteral("image/"))) {
        imagesOut.append(KLLMImage{mime.name(), file.readAll().toBase64()});
        return;
    }

    if (mime.name().startsWith(QStringLiteral("text/")) || mime.name() == QStringLiteral("application/x-shellscript")
        || mime.name() == QStringLiteral("application/json") || mime.name() == QStringLiteral("application/xml")
        || mime.name() == QStringLiteral("application/javascript")) {
        QByteArray data = file.readAll();
        replacement = replacement % QString::fromUtf8(data);
        return;
    }

    error += QStringLiteral("Unsupported file type (%1): %2\n").arg(mime.name(), localPath);
    return;
}

QString KLLMContext::parseMentions(const QString &message, QVector<KLLMImage> &imagesOut, QString &error)
{
    QString result = message;

    static const QRegularExpression re(QStringLiteral(R"(@\[\[([^\]]+)\]\])"));

    QRegularExpressionMatchIterator it = re.globalMatch(message);

    int offset = 0;

    while (it.hasNext()) {
        QRegularExpressionMatch match = it.next();

        QString urlString = match.captured(1);

        QUrl url(urlString);
        if (!url.isValid())
            continue;

        QString replacement;
        QString scheme = url.scheme().toLower();

        if (scheme == QStringLiteral("file")) {
            handleFileUrl(url, replacement, error, imagesOut);
        } else if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")) {
            // TODO: Handle URLs
            // QNetworkReply *reply = manager->get(QNetworkRequest(url));

            // connect(reply, &QNetworkReply::metaDataChanged, this, [reply]() {
            //     QString contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();

            //     if (contentType != QStringLiteral("application/json")) {
            //         qWarning() << "Wrong content type, aborting:" << contentType;
            //         reply->abort();
            //     }
            // });
            replacement = QString(QStringLiteral("<a href=\"%1\">%1</a>")).arg(url.toString());

        } else {
            replacement = url.toString();
        }

        int start = match.capturedStart(0) + offset;
        int length = match.capturedLength(0);

        result.replace(start, length, replacement);

        offset += replacement.length() - length;
    }

    return result;
}

void KLLMContext::addUserMessage(const QString &content)
{
    QVector<KLLMImage> extractedImages;
    QString error;
    const QString parsedContent = parseMentions(content, extractedImages, error);
    if (!error.isEmpty()) {
        // A degraded attachment would silently change what the model sees, so the message is not added.
        Q_EMIT attachmentError(error);
        return;
    }
    m_messages.append(KLLMMessage("user"_L1, parsedContent, extractedImages));
}

void KLLMContext::addAssistantMessage(const QString &content)
{
    m_messages.append(KLLMMessage("assistant"_L1, content));
}

void KLLMContext::setSystemPrompt(const QString &prompt)
{
    m_systemPrompt = prompt;
}

QString KLLMContext::systemPrompt() const
{
    return m_systemPrompt;
}

const QVector<KLLMMessage> &KLLMContext::messages() const
{
    return m_messages;
}

void KLLMContext::clear()
{
    m_messages.clear();
}

int KLLMContext::size() const
{
    return m_messages.size();
}

bool KLLMContext::isEmpty() const
{
    return m_messages.isEmpty();
}

QJsonArray KLLMContext::toJsonArray(ApiStyle style) const
{
    QJsonArray array;
    if (!m_systemPrompt.isEmpty()) {
        array.append(KLLMMessage("system"_L1, m_systemPrompt).toJson(style));
    }
    for (const auto &msg : std::as_const(m_messages))
        array.append(msg.toJson(style));
    return array;
}

QJsonDocument KLLMContext::toJsonDocument() const
{
    return QJsonDocument(toJsonArray());
}

QString KLLMImage::toDataUri() const
{
    return QStringLiteral("data:%1;base64,%2").arg(mimeType, QString::fromUtf8(base64));
}

KLLMMessage::KLLMMessage(const QString &role, const QString &content, const QVector<KLLMImage> &images)
    : role(role)
    , content(content)
    , images(images)
{
}

QJsonObject KLLMMessage::toJson(ApiStyle style) const
{
    QJsonObject obj;
    obj.insert("role"_L1, role);
    if (style == OpenAIResponses)
        obj.insert("type"_L1, "message"_L1);

    if (style == Ollama) {
        obj.insert("content"_L1, content);
        if (!images.isEmpty()) {
            QJsonArray imageArray;
            for (const auto &img : images)
                imageArray.append(QString::fromUtf8(img.base64));

            obj.insert("images"_L1, imageArray);
        }
        return obj;
    }

    if (images.isEmpty()) {
        obj.insert("content"_L1, content);
        return obj;
    }

    const bool responses = style == OpenAIResponses;
    QJsonArray parts;
    parts.append(QJsonObject{{"type"_L1, responses ? "input_text"_L1 : "text"_L1}, {"text"_L1, content}});
    for (const auto &img : images) {
        if (responses) {
            parts.append(QJsonObject{{"type"_L1, "input_image"_L1}, {"image_url"_L1, img.toDataUri()}});
        } else {
            parts.append(QJsonObject{{"type"_L1, "image_url"_L1}, {"image_url"_L1, QJsonObject{{"url"_L1, img.toDataUri()}}}});
        }
    }
    obj.insert("content"_L1, parts);

    return obj;
}

#include "moc_KLLMContext.cpp"
