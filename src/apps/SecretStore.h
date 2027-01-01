// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include <QObject>
#include <QString>

namespace KWallet
{
class Wallet;
}

/**
 * @class SecretStore
 *
 * Holds the bearer token outside the config file, in the user's wallet.
 *
 * The token used to live in alpakarc as a kcfg Password entry, which KConfigSkeleton stores as an
 * ordinary string, so it sat in the file in clear text. When no wallet can be opened the key is
 * kept in memory for the session only rather than falling back to the config file.
 */
class SecretStore : public QObject
{
    Q_OBJECT

    //! The bearer token, empty when none is set.
    Q_PROPERTY(QString apiKey READ apiKey WRITE setApiKey NOTIFY apiKeyChanged FINAL)
    //! False when no wallet could be opened, in which case the key is not persisted.
    Q_PROPERTY(bool walletAvailable READ walletAvailable NOTIFY walletAvailableChanged FINAL)

public:
    explicit SecretStore(QObject *parent = nullptr);
    ~SecretStore() override;

    static SecretStore &instance();

    //! The token, loading it from the wallet the first time it is asked for.
    QString apiKey();
    void setApiKey(const QString &apiKey);

    //! Whether a wallet could be opened; false means the key will not survive a restart.
    bool walletAvailable();

Q_SIGNALS:
    void apiKeyChanged();
    void walletAvailableChanged();

protected:
    //! Separated out so a test can stand in for a machine without a wallet.
    virtual KWallet::Wallet *openWallet();

private:
    //! Opens the wallet once and moves any plaintext key left behind by an older version.
    void openBackend();

    KWallet::Wallet *m_wallet = nullptr;
    QString m_apiKey;
    bool m_walletAvailable = false;
    bool m_backendTried = false;
};