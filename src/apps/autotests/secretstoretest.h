// SPDX-FileCopyrightText: 2026 Siavosh Kasravi <siavosh.kasravi@gmail.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include <QObject>
#include <QTemporaryDir>

#include "SecretStore.h"

class SecretStoreTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void shouldStartWithoutAKey();
    void shouldKeepTheKeyInMemoryWithoutAWallet();
    void shouldNotSignalWhenTheKeyIsUnchanged();
    void shouldClearTheKey();
    void shouldMoveALegacyPlaintextKeyOutOfTheConfig();
    void shouldLeaveACleanConfigAlone();

private:
    //! KSharedConfig caches by file name, so the sandbox has to exist before the first open.
    QTemporaryDir m_configDir;
};