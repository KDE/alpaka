// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "secretstoretest.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QSignalSpy>
#include <QTest>

QTEST_GUILESS_MAIN(SecretStoreTest)

namespace
{
// Reaching a wallet needs a running daemon, which CI does not have, so the tests exercise the
// store on a machine where no wallet can be opened. The wallet path itself is covered manually.
class WalletlessSecretStore : public SecretStore
{
protected:
    KWallet::Wallet *openWallet() override
    {
        return nullptr;
    }
};

QString legacyEntry()
{
    return KSharedConfig::openConfig(QStringLiteral("alpakarc"))->group(QStringLiteral("LLM")).readEntry(QStringLiteral("ApiKey"), QString{});
}

// The store reads the same cached KConfig instance, so the entry only has to be visible in memory.
void setLegacyEntry(const QString &value)
{
    KSharedConfig::openConfig(QStringLiteral("alpakarc"))->group(QStringLiteral("LLM")).writeEntry(QStringLiteral("ApiKey"), value);
}

void clearLegacyEntry()
{
    KSharedConfig::openConfig(QStringLiteral("alpakarc"))->group(QStringLiteral("LLM")).deleteEntry(QStringLiteral("ApiKey"));
}
}

void SecretStoreTest::initTestCase()
{
    QVERIFY(m_configDir.isValid());
    qputenv("XDG_CONFIG_HOME", m_configDir.path().toUtf8());
}

void SecretStoreTest::shouldStartWithoutAKey()
{
    WalletlessSecretStore store;

    QVERIFY(store.apiKey().isEmpty());
    QVERIFY(!store.walletAvailable());
}

void SecretStoreTest::shouldKeepTheKeyInMemoryWithoutAWallet()
{
    WalletlessSecretStore store;
    QSignalSpy spy(&store, &SecretStore::apiKeyChanged);

    store.setApiKey(QStringLiteral("secret"));

    QCOMPARE(store.apiKey(), QStringLiteral("secret"));
    QVERIFY(!store.walletAvailable());
    QCOMPARE(spy.count(), 1);
}

void SecretStoreTest::shouldNotSignalWhenTheKeyIsUnchanged()
{
    WalletlessSecretStore store;
    store.setApiKey(QStringLiteral("secret"));
    QSignalSpy spy(&store, &SecretStore::apiKeyChanged);

    store.setApiKey(QStringLiteral("secret"));

    QCOMPARE(spy.count(), 0);
}

void SecretStoreTest::shouldClearTheKey()
{
    WalletlessSecretStore store;
    store.setApiKey(QStringLiteral("secret"));

    store.setApiKey(QString{});

    QVERIFY(store.apiKey().isEmpty());
}

void SecretStoreTest::shouldMoveALegacyPlaintextKeyOutOfTheConfig()
{
    setLegacyEntry(QStringLiteral("legacy-secret"));

    WalletlessSecretStore store;

    QCOMPARE(store.apiKey(), QStringLiteral("legacy-secret"));
    // The reason for the change: no copy may survive in alpakarc.
    QVERIFY(legacyEntry().isEmpty());
}

void SecretStoreTest::shouldLeaveACleanConfigAlone()
{
    clearLegacyEntry();

    WalletlessSecretStore store;

    QVERIFY(store.apiKey().isEmpty());
    QVERIFY(legacyEntry().isEmpty());
}

#include "moc_secretstoretest.cpp"