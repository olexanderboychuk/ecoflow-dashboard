/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM

KCM.SimpleKCM {
    id: root

    property string cfg_accessKey: Plasmoid.configuration.accessKey
    property string cfg_secretKey: Plasmoid.configuration.secretKey
    property string cfg_host: Plasmoid.configuration.host
    property string cfg_serial: Plasmoid.configuration.serial
    property int cfg_pollSeconds: Plasmoid.configuration.pollSeconds
    property bool cfg_mock: Plasmoid.configuration.mock

    readonly property string credentialsSource: !cfg_mock && cfg_accessKey.trim() && cfg_secretKey.trim()
        ? "list|" + cfg_accessKey.trim() + "|" + cfg_secretKey.trim() + "|" + cfg_host
        : ""
    property string probeSource: ""

    onCredentialsSourceChanged: discoveryDelay.restart()
    Component.onCompleted: discoveryDelay.restart()

    Timer {
        id: discoveryDelay
        interval: 500
        onTriggered: root.probeSource = root.credentialsSource
    }

    Plasma5Support.DataSource {
        id: probe
        engine: "ecoflow"
        connectedSources: root.probeSource && root.probeSource === root.credentialsSource ? [root.probeSource] : []
        interval: 60000
    }

    readonly property var discovery: probe.connectedSources.length > 0 ? probe.data[root.probeSource] : undefined
    readonly property string discoveryError: discovery?.error ?? ""
    readonly property var devices: discoveryError ? [] : (discovery?.devices ?? [])

    Kirigami.FormLayout {
        TextField {
            Kirigami.FormData.label: i18n("Access key:")
            Layout.fillWidth: true
            placeholderText: i18n("Developer key from developer.ecoflow.com")
            text: cfg_accessKey
            onTextEdited: cfg_accessKey = text.trim()
        }

        RowLayout {
            Kirigami.FormData.label: i18n("Secret key:")
            Layout.fillWidth: true

            TextField {
                id: secretField
                Layout.fillWidth: true
                echoMode: reveal.checked ? TextInput.Normal : TextInput.Password
                placeholderText: i18n("Secret key")
                text: cfg_secretKey
                onTextEdited: cfg_secretKey = text.trim()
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
            currentIndex: Math.max(0, model.indexOf(cfg_host))
            onActivated: index => cfg_host = model[index]
        }

        ComboBox {
            id: deviceBox
            Kirigami.FormData.label: i18n("Devices in your account:")
            Layout.fillWidth: true
            enabled: count > 0
            textRole: "label"
            valueRole: "serial"
            model: root.devices.filter(device => device.sn).map(device => {
                const name = device.name || i18n("EcoFlow device");
                const label = i18n("%1 · …%2", name, device.sn.slice(-4));
                return { serial: device.sn, label: device.online ? label : i18n("%1 (offline)", label) };
            })
            currentIndex: model.findIndex(device => device.serial === root.cfg_serial)
            displayText: currentIndex < 0 ? i18n("Select a device") : currentText
            onActivated: index => root.cfg_serial = valueAt(index)
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            visible: text.length > 0
            text: {
                if (root.cfg_mock)
                    return i18n("Turn off mock data to choose a device.");
                if (!root.credentialsSource)
                    return i18n("Enter both developer keys to find your devices.");
                if (!root.discovery || root.discoveryError === "connecting")
                    return i18n("Looking for devices…");
                if (root.discoveryError)
                    return i18n("Could not load devices: %1", root.discoveryError);
                if (deviceBox.count === 0)
                    return i18n("No devices found in this account.");
                if (root.cfg_serial && deviceBox.currentIndex < 0)
                    return i18n("The saved device is not in this account. Select another device.");
                return "";
            }
        }

        SpinBox {
            Kirigami.FormData.label: i18n("Poll every (seconds):")
            from: 15
            to: 300
            stepSize: 5
            value: cfg_pollSeconds
            onValueChanged: cfg_pollSeconds = value
            Layout.fillWidth: true
        }

        CheckBox {
            id: mockBox
            Kirigami.FormData.label: i18n("Preview")
            text: i18n("Mock data (no keys, no network)")
            checked: cfg_mock
            onCheckedChanged: cfg_mock = checked
        }
    }
}
