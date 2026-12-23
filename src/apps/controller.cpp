// SPDX-FileCopyrightText: 2023-2024 Laurent Montel <montel.org>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "controller.h"
#include "kllmcoresettings.h"
#include "systemtray.h"
#include "windowcontroller.h"
#include <QApplication>

Controller::Controller(QObject *parent)
    : QObject{parent}
{
#ifndef Q_OS_ANDROID
    setQuitOnLastWindowClosed();
    connect(KLLMCoreSettings::self(), &KLLMCoreSettings::SystemTrayChanged, this, &Controller::setQuitOnLastWindowClosed);
    // KStatusNotifierItem's destructor touches the core app's event-loop state, so the tray has
    // to be destroyed while the app is still alive. This singleton is a function-local static and
    // is only torn down at exit(), by which point QApplication is already gone.
    connect(qApp, &QApplication::aboutToQuit, this, [this] {
        delete mTrayIcon;
        mTrayIcon = nullptr;
    });
#endif
}

Controller::~Controller() = default;

Controller &Controller::instance()
{
    static Controller controller;
    return controller;
}

Controller *Controller::create(QQmlEngine *engine, QJSEngine *)
{
    engine->setObjectOwnership(&instance(), QQmlEngine::CppOwnership);
    return &instance();
}

void Controller::setQuitOnLastWindowClosed()
{
#ifndef Q_OS_ANDROID
    // With the tray active, closing the last window must not quit the app, or the tray can never
    // reactivate it. QApplication keeps its own default of true, so it has to be set explicitly.
    QApplication::setQuitOnLastWindowClosed(!KLLMCoreSettings::self()->systemTray());
    if (KLLMCoreSettings::self()->systemTray()) {
        mTrayIcon = new SystemTray(this);
        mTrayIcon->show();
        connect(mTrayIcon, &SystemTray::toggleWindow, this, &Controller::toggleWindow);
    } else {
        if (mTrayIcon) {
            disconnect(mTrayIcon, &SystemTray::toggleWindow, this, &Controller::toggleWindow);
            delete mTrayIcon;
            mTrayIcon = nullptr;
        }
    }
#endif
}

void Controller::toggleWindow()
{
    auto &instance = WindowController::instance();
    auto window = instance.window();
    if (!window) {
        return;
    }
    if (window->isVisible()) {
        if (window->windowStates() & Qt::WindowMinimized) {
            window->showNormal();
            window->requestActivate();
        } else {
            window->close();
        }
    } else {
        instance.showAndRaiseWindow({});
        instance.window()->requestActivate();
    }
}

bool Controller::supportSystemTray() const
{
#ifdef Q_OS_ANDROID
    return false;
#else
    const auto de = QString::fromLatin1(qgetenv("XDG_CURRENT_DESKTOP"));
    return de != QStringLiteral("GNOME") && de != QStringLiteral("Pantheon");
#endif
}

void Controller::saveWindowGeometry()
{
    WindowController::instance().saveGeometry();
}

#include "moc_controller.cpp"
