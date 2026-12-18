// SPDX-FileCopyrightText: 2023 Loren Burkholder <computersemiexpert@outlook.com>
//
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

FormCard.FormCardPage {
    id: root

    title: i18n("Provider")

    readonly property bool isOllamaApi: apiStyle.currentIndex === 0
    readonly property bool isResponsesApi: apiStyle.currentIndex === 2

    Component.onCompleted: {
        serverUrl.text = AlpakaSettings.serverUrl;
        apiKey.text = AlpakaSettings.apiKey;
        apiStyle.currentIndex = AlpakaSettings.apiStyle;
    }

    FormCard.FormCard {
        Layout.topMargin: Kirigami.Units.largeSpacing
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        Layout.fillWidth: true
        FormCard.FormComboBoxDelegate {
            id: apiStyle
            text: i18n("API")
            description: i18n("The API spoken by the server")
            model: [i18n("Ollama"), i18n("OpenAI chat completions"), i18n("OpenAI Responses")]
            onCurrentIndexChanged: AlpakaSettings.apiStyle = currentIndex
        }

        FormCard.FormTextFieldDelegate {
            id: serverUrl
            label: i18n("Server URL")
            placeholderText: "http://localhost:11434"
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
            onEditingFinished: AlpakaSettings.serverUrl = text
        }

        FormCard.FormTextFieldDelegate {
            id: apiKey
            label: i18n("API key")
            description: i18n("Required by hosted services, ignored by most local servers")
            echoMode: TextInput.Password
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
            onEditingFinished: AlpakaSettings.apiKey = text
        }
        
        FormCard.FormHeader {
            title: i18n("Advanced Parameters")
        }

        FormCard.FormSpinBoxDelegate {
            label: i18n("Context size")
            visible: root.isOllamaApi
            from: 1
            to: 65536
            value: AlpakaSettings.numCtx
            onValueChanged: AlpakaSettings.numCtx = value
        }

	  FormCard.FormSpinBoxDelegate {
            label: i18n("Repeat penalty lookback tokens")
            visible: root.isOllamaApi
            description: i18n("How far back to look for repeated tokens (0 = disabled, -1 = context size)")
            from: -1
            to: 4096
            value: AlpakaSettings.repeatLastN
            onValueChanged: AlpakaSettings.repeatLastN = value
        }
    
        FormDoubleSpinBoxDelegate {
            label: i18n("Repeat penalization factor")
            visible: root.isOllamaApi
            description: i18n("Sets how strongly to penalize repetitions (0 = disabled)")
            decimals: 1
            realFrom: 0.0
            realTo: 5.0
            realStepSize: 0.1
            realValue: AlpakaSettings.repeatPenalty
            onRealValueModified: value => AlpakaSettings.repeatPenalty = value
        }

        FormDoubleSpinBoxDelegate {
            label: i18n("Temperature")
            description: i18n("Higher = more creative/random, lower = more focused/deterministic")
            decimals: 1
            realFrom: 0.0
            realTo: 2.0
            realStepSize: 0.1
            realValue: AlpakaSettings.temperature
            onRealValueModified: value => AlpakaSettings.temperature = value
        }
    
        FormCard.FormSpinBoxDelegate {
            label: i18n("Seed (-1 = random)")
            visible: !root.isResponsesApi
            from: -1
            to: 999999999
            value: AlpakaSettings.seed
            onValueChanged: AlpakaSettings.seed = value
        }
    
        FormCard.FormSpinBoxDelegate {
            label: i18n("Maximum tokens to predict (-1 = unlimited)")
            from: -1
            to: 32768
            value: AlpakaSettings.numPredict
            onValueChanged: AlpakaSettings.numPredict = value
        }
    
        FormCard.FormSpinBoxDelegate {
            label: i18n("Top K")
            visible: root.isOllamaApi
            from: 0
            to: 500
            value: AlpakaSettings.topK
            onValueChanged: AlpakaSettings.topK = value
        }
    
        FormDoubleSpinBoxDelegate {
            label: i18n("Top P")
            description: i18n("Nucleus sampling – consider tokens that make up this cumulative probability")
            realFrom: 0.0
            realTo: 1.0
            realStepSize: 0.05
            realValue: AlpakaSettings.topP
            onRealValueModified: value => AlpakaSettings.topP = value
        }

        FormDoubleSpinBoxDelegate {
            label: i18n("Min P")
            visible: root.isOllamaApi
            description: i18n("Minimum probability a token must have to be considered, relative to the probability of the most likely token")
            realFrom: 0.0
            realTo: 1.0
            realStepSize: 0.05
            realValue: AlpakaSettings.minP
            onRealValueModified: value => AlpakaSettings.minP = value
        }
        
        FormCard.FormButtonDelegate {
            text: i18n("Reset to defaults")
            icon.name: "edit-undo-symbolic"
            description: i18n("Restore all settings to their recommended default values")
            onClicked: {
                // These are very common / sensible Ollama defaults in 2025–2026
                AlpakaSettings.numCtx       = 2048
                AlpakaSettings.repeatLastN  = 64
                AlpakaSettings.repeatPenalty= 1.1
                AlpakaSettings.temperature  = 0.8
                AlpakaSettings.seed         = -1
                AlpakaSettings.numPredict   = -1
                AlpakaSettings.topK         = 40
                AlpakaSettings.topP         = 0.9
                AlpakaSettings.minP         = 0.0
        
                // Force UI to update (important in some cases)
                serverUrl.text = AlpakaSettings.serverUrl;
            }
        }
    }
}
