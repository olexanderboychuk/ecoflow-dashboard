/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick

import org.kde.plasma.configuration

ConfigModel {
    ConfigCategory {
        name: i18n("EcoFlow")
        icon: "battery-charging"
        source: "config/ConfigGeneral.qml"
    }
    ConfigCategory {
        name: i18n("Panels")
        icon: "view-split"
        source: "config/ConfigPanels.qml"
    }
    ConfigCategory {
        name: i18n("Notifications")
        icon: "preferences-desktop-notification"
        source: "config/ConfigNotifications.qml"
    }
}
