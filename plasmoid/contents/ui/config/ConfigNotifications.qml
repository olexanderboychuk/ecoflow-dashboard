/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.plasma.plasmoid
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM

KCM.SimpleKCM {
    id: root

    property alias cfg_notifyCharging: notifyCharging.checked
    property alias cfg_notifyDischarging: notifyDischarging.checked
    property alias cfg_notifyFull: notifyFull.checked
    property alias cfg_notifyLow: notifyLow.checked
    property int cfg_lowSoc: Plasmoid.configuration.lowSoc

    Kirigami.FormLayout {
        Label {
            text: i18n("Notify when:")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Kirigami.FormData.isSection: true
        }

        CheckBox {
            id: notifyCharging
            text: i18n("Charging started")
            Kirigami.FormData.label: i18n("Events:")
        }
        CheckBox {
            id: notifyDischarging
            text: i18n("Discharging started")
        }
        CheckBox {
            id: notifyFull
            text: i18n("Fully charged")
        }
        CheckBox {
            id: notifyLow
            text: i18n("Battery low")
        }

        SpinBox {
            Kirigami.FormData.label: i18n("Low battery warning at (%1%):")
            from: 5
            to: 50
            stepSize: 5
            value: cfg_lowSoc
            onValueChanged: cfg_lowSoc = value
            enabled: notifyLow.checked
            Layout.fillWidth: true
        }

        Label {
            text: i18n("Notifications follow your Plasma notification settings.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
    }
}