// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "SecretStore.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <KWallet>

#include "alpaka_debug.h"

namespace
{
//! The config file the kcfg entries live in, and the group the pre-wallet ApiKey entry was in.
const auto ConfigName = QStringLiteral("alpakarc");
const auto LegacyGroup = QStringLiteral("LLM");
const auto LegacyKey = QStringLiteral("ApiKey");
//! The wallet entry holding the token.
const auto WalletKey = QStringLiteral("Alpaka API key");
}

SecretStore::SecretStore(QObject *parent)
    : QObject{parent}
{
}

SecretStore::~SecretStore() = default;

SecretStore &SecretStore::instance()
{
    static SecretStore store;
    return store;
}

QString SecretStore::apiKey()
{
    openBackend();
    return m_apiKey;
}

void SecretStore::setApiKey(const QString &apiKey)
{
    openBackend();

    if (m_apiKey == apiKey) {
        return;
    }
    m_apiKey = apiKey;

    if (m_wallet) {
        const int result = apiKey.isEmpty() ? m_wallet->removeEntry(WalletKey) : m_wallet->writePassword(WalletKey, apiKey);
        if (result != 0) {
            // The key still works for this session, but it will not be there after a restart.
            qCWarning(ALPAKA_LOG) << "Could not write the API key to the wallet";
        }
    }

    Q_EMIT apiKeyChanged();
}

bool SecretStore::walletAvailable()
{
    openBackend();
    return m_walletAvailable;
}

KWallet::Wallet *SecretStore::openWallet()
{
    if (!KWallet::Wallet::isEnabled()) {
        return nullptr;
    }
    // Synchronous so the token is ready for whoever asked. The wallet is normally already open by
    // the time the app runs, so this does not wait; a locked wallet raises the daemon's prompt here.
    return KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Synchronous);
}

void SecretStore::openBackend()
{
    if (m_backendTried) {
        return;
    }
    m_backendTried = true;

    m_wallet = openWallet();
    m_walletAvailable = (m_wallet != nullptr);
    if (m_walletAvailable) {
        const auto folder = KWallet::Wallet::PasswordFolder();
        if ((!m_wallet->hasFolder(folder) && !m_wallet->createFolder(folder)) || !m_wallet->setFolder(folder)) {
            qCWarning(ALPAKA_LOG) << "Could not use the wallet folder" << folder;
            delete m_wallet;
            m_wallet = nullptr;
            m_walletAvailable = false;
        }
    }

    // An older version kept the token in alpakarc in clear text. Pick it up and drop the copy,
    // whether or not a wallet is available: leaving it behind would defeat the point.
    auto config = KSharedConfig::openConfig(ConfigName);
    auto legacyGroup = config->group(LegacyGroup);
    const QString legacyKey = legacyGroup.readEntry(LegacyKey, QString{});
    if (!legacyKey.isEmpty()) {
        legacyGroup.deleteEntry(LegacyKey);
        // The deletion has to reach the file, or the next start migrates the same key again.
        // syncNow() only exists from 6.33, where sync() is the deprecated one.
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
        config->syncNow();
#else
        config->sync();
#endif
    }

    QString stored;
    if (m_wallet && m_wallet->readPassword(WalletKey, stored) == 0 && !stored.isEmpty()) {
        m_apiKey = stored;
    } else if (!legacyKey.isEmpty()) {
        m_apiKey = legacyKey;
        if (m_wallet && m_wallet->writePassword(WalletKey, legacyKey) != 0) {
            qCWarning(ALPAKA_LOG) << "Could not move the API key into the wallet";
        }
    }

    Q_EMIT walletAvailableChanged();
    if (!m_apiKey.isEmpty()) {
        Q_EMIT apiKeyChanged();
    }
}

#include "moc_SecretStore.cpp"