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

    property alias cfg_showFlow: showFlow.checked
    property alias cfg_showChart: showChart.checked
    property alias cfg_showHealth: showHealth.checked
    property alias cfg_showPacks: showPacks.checked
    property alias cfg_showPorts: showPorts.checked
    property alias cfg_showEnergy: showEnergy.checked
    property alias cfg_showTemps: showTemps.checked
    property alias cfg_showLimits: showLimits.checked
    property alias cfg_showAcBoost: showAcBoost.checked

    Kirigami.FormLayout {
        CheckBox {
            id: showFlow
            text: i18n("Power channels")
            Kirigami.FormData.label: i18n("Panels:")
        }
        CheckBox {
            id: showPorts
            text: i18n("Ports")
        }
        CheckBox {
            id: showChart
            text: i18n("In/out history (last half hour)")
        }
        CheckBox {
            id: showHealth
            text: i18n("Battery health")
        }
        CheckBox {
            id: showEnergy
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
            text: i18n("Temperatures (cells, BMS, MOS, MPPT)")
        }
        CheckBox {
            id: showLimits
            text: i18n("Discharge total, charge limit, discharge floor")
        }
        CheckBox {
            id: showAcBoost
            text: i18n("AC / X-Boost state")
        }
        CheckBox {
            id: showPacks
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
