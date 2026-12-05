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
        Label {
            text: i18n("Notify when:")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Kirigami.FormData.isSection: true
        }

        CheckBox {
            id: notifyCharging
            checked: root.cfg_notifyCharging
            onToggled: root.cfg_notifyCharging = checked
            text: i18n("Charging started")
            Kirigami.FormData.label: i18n("Events:")
        }
        CheckBox {
            id: notifyDischarging
            checked: root.cfg_notifyDischarging
            onToggled: root.cfg_notifyDischarging = checked
            text: i18n("Discharging started")
        }
        CheckBox {
            id: notifyFull
            checked: root.cfg_notifyFull
            onToggled: root.cfg_notifyFull = checked
            text: i18n("Fully charged")
        }
        CheckBox {
            id: notifyLow
            checked: root.cfg_notifyLow
            onToggled: root.cfg_notifyLow = checked
            text: i18n("Battery low")
        }

        SpinBox {
            Kirigami.FormData.label: i18n("Low battery warning at (%1%):")
            from: 5
            to: 50
            stepSize: 5
            value: root.cfg_lowSoc
            onValueChanged: root.cfg_lowSoc = value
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
