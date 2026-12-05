/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import "format.js" as F
import QtQuick.Layouts

import org.kde.plasma.core as PlasmaCore
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support

PlasmoidItem {
    id: root


    // plasmoidviewer preview hook: `plasmoidviewer -a <id> mock` renders the
    // mock telemetry, so the widget can be styled without EcoFlow keys.
    property bool externalMock: false
    // Session-only preview, never persisted: the applet always starts live.
    property bool previewMock: false
    readonly property bool mockMode: root.previewMock || root.externalMock
    onExternalData: (mimetype, data) => {
        root.externalMock = String(data).trim() === "mock";
    }
    // The engine parses the source string; the UI only formats it. Mock mode
    // drives the whole widget with synthetic telemetry, no keys, no network.
    property string sourceString: root.mockMode
        ? "mock|1000"
        : "device|" + Plasmoid.configuration.accessKey + "|" + Plasmoid.configuration.secretKey
            + "|" + Plasmoid.configuration.host + "|" + Plasmoid.configuration.serial

    readonly property bool configured: root.mockMode
        || (Plasmoid.configuration.accessKey.length > 0
            && Plasmoid.configuration.secretKey.length > 0
            && Plasmoid.configuration.serial.length > 0)

    readonly property bool keysConfigured: Plasmoid.configuration.accessKey.length > 0
        && Plasmoid.configuration.secretKey.length > 0

    readonly property string listSource: root.keysConfigured && !root.mockMode
        ? "list|" + Plasmoid.configuration.accessKey + "|" + Plasmoid.configuration.secretKey
            + "|" + Plasmoid.configuration.host + "|" + root.listGeneration
        : ""

    // Connected the first time the switcher opens, then kept at its own
    // cadence so reopening is instant. Bumped by Refresh: a different source
    // string makes Plasma5Support create a fresh container, whose first
    // visualization poll is immediate (disconnect+reconnect in one turn
    // reuses the old container and defers the request to the next interval).
    property int listGeneration: 0
    property bool deviceListWanted: false

    Plasma5Support.DataSource {
        id: deviceFeed
        engine: "ecoflow"
        connectedSources: root.deviceListWanted && root.listSource.length > 0
            ? [root.listSource] : []
        interval: 60000
    }

    readonly property var deviceList: root.listSource.length > 0
        ? (deviceFeed.data[root.listSource] ?? ({})) : ({})
    readonly property var devices: root.deviceList["devices"] ?? []
    readonly property bool devicesLoading: {
        if (!root.deviceListWanted || root.listSource.length === 0) {
            return false;
        }
        // The list source is pre-seeded with devices: [] and error: "connecting"
        // before the first reply; a clean reply publishes error: "" (and the
        // devices it found), so only an absent or "connecting" error is loading.
        const e = root.deviceList["error"];
        return e === undefined || e === "connecting";
    }
    readonly property string devicesError: {
        const e = root.deviceList["error"] ?? "";
        return e === "connecting" ? "" : e;
    }

    readonly property string currentDeviceName: {
        const serial = root.mockMode
            ? (root.d["sn"] ?? "") : Plasmoid.configuration.serial;
        // The telemetry map still belongs to the previous device until its
        // replacement answers, so never borrow its name for the new serial.
        if ((root.d["sn"] ?? "") === serial) {
            const reported = root.d["deviceName"] ?? "";
            if (reported.length > 0) {
                return reported;
            }
        }
        const row = root.devices.find(device => device.sn === serial);
        return row ? (row.name || row.product || "") : "";
    }

    function selectDevice(sn) {
        if (!sn || root.mockMode) {
            return;
        }
        Plasmoid.configuration.serial = sn;
    }

    function refreshDevices() {
        if (root.listSource.length === 0) {
            return;
        }
        // A new key, not a reconnect: the engine polls a new container at once.
        root.listGeneration += 1;
    }

    // The normalized key set for this source (see EcoModel::normalize).
    readonly property var d: feed.data[root.sourceString] ?? ({})

    Plasma5Support.DataSource {
        id: feed
        engine: "ecoflow"
        connectedSources: root.configured ? [root.sourceString] : []
        interval: root.mockMode ? 0 : Math.max(15, Plasmoid.configuration.pollSeconds) * 1000
    }

    // Desktop notifications for state changes. Silent in mock preview, while
    // unconfigured, and until the engine has reported a real sample.
    Notifications {
        values: root.d
        active: root.configured && !root.mockMode
        notifyCharging: Plasmoid.configuration.notifyCharging
        notifyDischarging: Plasmoid.configuration.notifyDischarging
        notifyFull: Plasmoid.configuration.notifyFull
        notifyLow: Plasmoid.configuration.notifyLow
        lowSoc: Plasmoid.configuration.lowSoc
        onActivated: Plasmoid.activated()
    }

    Plasmoid.icon: "battery-charging"
    Plasmoid.title: i18n("EcoFlow Dashboard")
    Plasmoid.status: PlasmaCore.Types.ActiveStatus
    Plasmoid.backgroundHints: PlasmaCore.Types.DefaultBackground | PlasmaCore.Types.ConfigurableBackground

    readonly property bool verticalPanel: Plasmoid.formFactor === PlasmaCore.Types.Vertical
    readonly property bool inPanel: verticalPanel || Plasmoid.formFactor === PlasmaCore.Types.Horizontal
    TextMetrics {
        id: compactTextMetrics
        font.pixelSize: 11
        font.weight: Font.DemiBold
        text: "100%"
    }
    // Off-panel (desktop, plasmoidviewer -f application) the widget asks for
    // the size the dashboard is designed at; panels keep their own sizing.
    readonly property real compactWidth: Kirigami.Units.iconSizes.small
        + Kirigami.Units.smallSpacing + compactTextMetrics.width
    Layout.minimumWidth: inPanel && !verticalPanel ? compactWidth : verticalPanel ? 0 : 340
    Layout.preferredWidth: inPanel && !verticalPanel ? compactWidth : verticalPanel ? -1 : 340
    Layout.minimumHeight: inPanel ? 0 : 620
    Layout.preferredHeight: inPanel ? -1 : 620

    readonly property string familyNote: root.d["family"] && root.d["familySource"] === "name"
        ? i18n(" · %1", root.d["family"])
        : ""

    toolTipMainText: root.configured
        ? (root.d["deviceName"] ? root.d["deviceName"] : i18n("EcoFlow Dashboard"))
        : i18n("EcoFlow Dashboard")
    toolTipSubText: root.configured
        ? (root.d["error"] && root.d["error"].length
            ? root.d["error"]
            : i18n("%1 · in %2 · out %3", F.fmtSoc(root.d["soc"]), F.fmtW(root.d["inW"]),
                F.fmtW(root.d["outW"])) + root.familyNote)
        : i18n("Right-click to configure")

    compactRepresentation: CompactRepresentation {
        values: root.d
        configured: root.configured
        vertical: root.verticalPanel
        onActivated: Plasmoid.activated()
    }

    fullRepresentation: FullRepresentation {
        values: root.d
        configured: root.configured
        inPopup: root.inPanel
        devices: root.devices
        devicesLoading: root.devicesLoading
        devicesError: root.devicesError
        keysConfigured: root.keysConfigured
        currentSerial: Plasmoid.configuration.serial
        currentName: root.currentDeviceName
        mockMode: root.mockMode
        onDeviceSelected: sn => root.selectDevice(sn)
        onDeviceListRequested: root.deviceListWanted = true
        onRefreshDevicesRequested: root.refreshDevices()
        onConfigureRequested: Plasmoid.internalAction("configure").trigger()
        Layout.preferredWidth: 340
        Layout.preferredHeight: 620
        showFlow: Plasmoid.configuration.showFlow
        showChart: Plasmoid.configuration.showChart
        showHealth: Plasmoid.configuration.showHealth
        showPacks: Plasmoid.configuration.showPacks
        showPorts: Plasmoid.configuration.showPorts
        showEnergy: Plasmoid.configuration.showEnergy
        showTemps: Plasmoid.configuration.showTemps
        showLimits: Plasmoid.configuration.showLimits
        showAcBoost: Plasmoid.configuration.showAcBoost
    }

    Plasmoid.contextualActions: [
        PlasmaCore.Action {
            visible: root.configured
            text: i18n("Refresh now")
            icon.name: "view-refresh"
            onTriggered: {
                feed.disconnectSource(root.sourceString);
                feed.connectSource(root.sourceString);
            }
        },
        PlasmaCore.Action {
            text: root.mockMode ? i18n("Stop mock preview") : i18n("Mock preview")
            icon.name: "applications-graphics"
            onTriggered: root.previewMock = !root.previewMock
        }
    ]
}
