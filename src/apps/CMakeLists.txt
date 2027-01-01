# SPDX-FileCopyrightText: 2023 Loren Burkholder <computersemiexpert@outlook.com>
# SPDX-FileCopyrightText: 2023 Klarälvdalens Datakonsult AB, a KDAB Group company <info@kdab.com>
#
# SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

add_executable(alpaka)
ecm_add_qml_module(alpaka
    URI org.kde.alpaka
    VERSION 1.0
)

# KLLMCORE_LOG cannot be used here: ECM's EXPORT argument only registers category metadata, so the
# category's definition stays a hidden symbol inside libkllmcore.
ecm_qt_declare_logging_category(alpaka HEADER alpaka_debug.h IDENTIFIER ALPAKA_LOG
        CATEGORY_NAME org.kde.alpaka)

configure_file(config-alpaka.h.in ${CMAKE_CURRENT_BINARY_DIR}/config-alpaka.h)

target_sources(alpaka PRIVATE
    main.cpp

    ChatModel.cpp
    ChatModel.h

    SecretStore.cpp
    SecretStore.h

    windowcontroller.cpp
    windowcontroller.h

    controller.h
    controller.cpp

    systemtray.h
    systemtray.cpp
)

ecm_target_qml_sources(alpaka
    SOURCES
        qml/ChatView.qml
        qml/ConfigurationView.qml
        qml/FormDoubleSpinBoxDelegate.qml
        qml/GeneralSettingsPage.qml
        qml/LLMSettingsPage.qml
        qml/Main.qml
        qml/MessageDelegate.qml
        qml/OllamaSettingsPage.qml
        qml/TypingIndicator.qml
)

target_link_libraries(alpaka PRIVATE
    Qt6::Quick
    Qt6::Qml
    Qt6::Gui
    Qt6::QuickControls2
    KF6::I18n
    KF6::Kirigami
    KF6::IconThemes
    KF6::CoreAddons
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::Crash
    KF6::Wallet
    KLLMCore
    KF6::StatusNotifierItem
    KF6::WindowSystem
)

target_include_directories(alpaka PRIVATE ${CMAKE_BINARY_DIR})

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()

install(TARGETS alpaka ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
