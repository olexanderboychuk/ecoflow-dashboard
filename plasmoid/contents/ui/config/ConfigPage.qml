/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import org.kde.plasma.plasmoid
import org.kde.kcmutils as KCM

KCM.SimpleKCM {
    property var cfg_accessKey: Plasmoid.configuration.accessKey
    property var cfg_accessKeyDefault
    property var cfg_secretKey: Plasmoid.configuration.secretKey
    property var cfg_secretKeyDefault
    property var cfg_serial: Plasmoid.configuration.serial
    property var cfg_serialDefault
    property var cfg_host: Plasmoid.configuration.host
    property var cfg_hostDefault
    property var cfg_pollSeconds: Plasmoid.configuration.pollSeconds
    property var cfg_pollSecondsDefault

    property var cfg_showFlow: Plasmoid.configuration.showFlow
    property var cfg_showFlowDefault
    property var cfg_showChart: Plasmoid.configuration.showChart
    property var cfg_showChartDefault
    property var cfg_showHealth: Plasmoid.configuration.showHealth
    property var cfg_showHealthDefault
    property var cfg_showPacks: Plasmoid.configuration.showPacks
    property var cfg_showPacksDefault
    property var cfg_showPorts: Plasmoid.configuration.showPorts
    property var cfg_showPortsDefault
    property var cfg_showEnergy: Plasmoid.configuration.showEnergy
    property var cfg_showEnergyDefault
    property var cfg_showTemps: Plasmoid.configuration.showTemps
    property var cfg_showTempsDefault
    property var cfg_showLimits: Plasmoid.configuration.showLimits
    property var cfg_showLimitsDefault
    property var cfg_showAcBoost: Plasmoid.configuration.showAcBoost
    property var cfg_showAcBoostDefault

    property var cfg_notifyCharging: Plasmoid.configuration.notifyCharging
    property var cfg_notifyChargingDefault
    property var cfg_notifyDischarging: Plasmoid.configuration.notifyDischarging
    property var cfg_notifyDischargingDefault
    property var cfg_notifyFull: Plasmoid.configuration.notifyFull
    property var cfg_notifyFullDefault
    property var cfg_notifyLow: Plasmoid.configuration.notifyLow
    property var cfg_notifyLowDefault
    property var cfg_lowSoc: Plasmoid.configuration.lowSoc
    property var cfg_lowSocDefault
}
