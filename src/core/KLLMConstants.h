// SPDX-FileCopyrightText: 2023-2024 Laurent Montel <montel.org>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once
#include "kllmcore_export.h"
#include <QMetaEnum>
#include <QUrl>
namespace KLLMCore
{
Q_NAMESPACE_EXPORT(KLLMCORE_EXPORT)

/**
 * @brief The API a server speaks.
 */
enum ApiStyle {
    Ollama,
    OpenAIChat,
    OpenAIResponses,
};
Q_ENUM_NS(ApiStyle)

/**
 * @brief Return default Ollama Url
 * @return default Ollama Url.
 */
[[nodiscard]] KLLMCORE_EXPORT QUrl ollamaUrl();
}
