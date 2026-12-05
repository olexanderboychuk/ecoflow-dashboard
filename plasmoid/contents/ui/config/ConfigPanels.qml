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
        CheckBox {
            id: showFlow
            checked: root.cfg_showFlow
            onToggled: root.cfg_showFlow = checked
            text: i18n("Power channels")
            Kirigami.FormData.label: i18n("Panels:")
        }
        CheckBox {
            id: showPorts
            checked: root.cfg_showPorts
            onToggled: root.cfg_showPorts = checked
            text: i18n("Ports")
        }
        CheckBox {
            id: showChart
            checked: root.cfg_showChart
            onToggled: root.cfg_showChart = checked
            text: i18n("In/out history (last half hour)")
        }
        CheckBox {
            id: showHealth
            checked: root.cfg_showHealth
            onToggled: root.cfg_showHealth = checked
            text: i18n("Battery health")
        }
        CheckBox {
            id: showEnergy
            checked: root.cfg_showEnergy
            onToggled: root.cfg_showEnergy = checked
            text: i18n("Total charged (lifetime)")
        }

        Label {
            text: i18n("Extra rows, off by default:")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Kirigami.FormData.isSection: true
        }
        CheckBox {
            id: showTemps
            checked: root.cfg_showTemps
            onToggled: root.cfg_showTemps = checked
            text: i18n("Temperatures (cells, BMS, MOS, MPPT)")
        }
        CheckBox {
            id: showLimits
            checked: root.cfg_showLimits
            onToggled: root.cfg_showLimits = checked
            text: i18n("Discharge total, charge limit, discharge floor")
        }
        CheckBox {
            id: showAcBoost
            checked: root.cfg_showAcBoost
            onToggled: root.cfg_showAcBoost = checked
            text: i18n("AC / X-Boost state")
        }
        CheckBox {
            id: showPacks
            checked: root.cfg_showPacks
            onToggled: root.cfg_showPacks = checked
            text: i18n("Extra packs")
        }

        Label {
            text: i18n("Panels appear as the widget grows; small sizes always show the gauge.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
    }
}
