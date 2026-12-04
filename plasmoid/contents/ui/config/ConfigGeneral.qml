/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.kirigami as Kirigami

ConfigPage {
    id: root

    Kirigami.FormLayout {
        TextField {
            Kirigami.FormData.label: i18n("Access key:")
            Layout.fillWidth: true
            placeholderText: i18n("Developer key from developer.ecoflow.com")
            text: root.cfg_accessKey
            onTextEdited: root.cfg_accessKey = text.trim()
        }

        RowLayout {
            Kirigami.FormData.label: i18n("Secret key:")
            Layout.fillWidth: true

            TextField {
                id: secretField
                Layout.fillWidth: true
                echoMode: reveal.checked ? TextInput.Normal : TextInput.Password
                placeholderText: i18n("Secret key")
                text: root.cfg_secretKey
                onTextEdited: root.cfg_secretKey = text.trim()
            }

            Button {
                id: reveal
                checkable: true
                text: i18n("Show")
            }
        }

        ComboBox {
            id: hostBox
            Kirigami.FormData.label: i18n("API host:")
            Layout.fillWidth: true
            model: ["api-e.ecoflow.com", "api.ecoflow.com", "api-ap.ecoflow.com"]
            currentIndex: Math.max(0, model.indexOf(root.cfg_host))
            onActivated: index => root.cfg_host = model[index]
        }

        SpinBox {
            Kirigami.FormData.label: i18n("Poll every (seconds):")
            from: 15
            to: 300
            stepSize: 5
            value: root.cfg_pollSeconds
            onValueChanged: root.cfg_pollSeconds = value
            Layout.fillWidth: true
        }
    }
}
