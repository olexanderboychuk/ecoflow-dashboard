/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import "format.js" as F
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.kirigami as Kirigami

Flickable {
    id: full

    required property var values
    property bool configured: true
    property bool inPopup: false
    property var devices: []
    property bool devicesLoading: false
    property string devicesError: ""
    property bool keysConfigured: false
    property string currentSerial: ""
    property string currentName: ""
    property bool mockMode: false
    signal configureRequested()
    signal deviceSelected(string sn)
    signal deviceListRequested()
    signal refreshDevicesRequested()

    // Section switches, so the widget renders without a plasmoid
    // configuration (preview, tests) and is tunable in Configuration.
    // The five picture sections are on; the extra rows default off.
    property bool showFlow: true
    property bool showChart: true
    property bool showHealth: true
    property bool showPacks: false
    property bool showPorts: true
    property bool showEnergy: true
    property bool showTemps: false
    property bool showLimits: false
    property bool showAcBoost: false

    implicitWidth: 340
    implicitHeight: 620
    clip: true
    contentWidth: width
    contentHeight: Math.max(height, dashboard.implicitHeight)
    flickableDirection: Flickable.VerticalFlick
    ScrollBar.vertical: ScrollBar {
        id: scrollBar
    }

    // The desktop view hides detail at small sizes. The scrollable popup
    // always offers every enabled section, even when the screen clips it.
    // Each threshold is the height at which the section fits completely:
    // header + ring ≈ 165, + flow row ≈ 205, + ports ≈ 355, + chart ≈ 520,
    // + health ≈ 575, + lifetime row ≈ 615. The extra rows share the last.
    property bool flowVisible: showFlow && configured && (inPopup || height >= 210)
    property bool portsVisible: showPorts && configured && (inPopup || height >= 360)
    property bool chartVisible: showChart && configured && (inPopup || height >= 520)
    property bool healthVisible: showHealth && configured && (inPopup || height >= 580)
    property bool energyVisible: showEnergy && configured && (inPopup || height >= 620)
    property bool tempsVisible: showTemps && configured && (inPopup || height >= 620)
    property bool limitsVisible: showLimits && configured && (inPopup || height >= 620)
    property bool acBoostVisible: showAcBoost && configured && (inPopup || height >= 620)
    property bool packsVisible: showPacks && configured && (inPopup || height >= 620)
        && (values["packs"] ?? []).length >= 1
    readonly property bool ultraFamily: values["family"] === "DELTA Pro Ultra"

    readonly property color line: Qt.hsla(Kirigami.Theme.textColor.hslHue,
        Kirigami.Theme.textColor.hslSaturation,
        Kirigami.Theme.textColor.hslLightness, 0.22)

    // A family that does not report a port hides its row — but only when the
    // family came from the device list. A shape guess must not remove a row a
    // real device has (a DELTA Pro with no expansion packs guesses as DELTA
    // Mini, which lists no XT150). An older engine publishes no `ports` key,
    // so every row is shown.
    function hasPort(name) {
        const ports = full.values["ports"];
        if (full.values["familySource"] !== "name") {
            return true;
        }
        return !ports || ports.indexOf(name) >= 0;
    }

    function inputPorts() {
        const d = full.values;
        return [
            { port: "solar", glyph: "solar", label: qsTr("Solar"), watts: F.watts(d["solarW"]) },
            { port: "acIn", glyph: "plug", label: qsTr("AC in"), watts: F.watts(d["acInW"]) },
            { port: "car", glyph: "car", label: qsTr("Car"), watts: F.watts(d["carW"]) },
            { port: "usbc", glyph: "usbc", label: qsTr("USB-C"),
              watts: F.wattsSum(F.wattsSum(d["typec1W"], d["typec2W"]), d["typec3W"]) }
        ].filter(row => full.hasPort(row.port))
         .map(row => ({ glyph: row.glyph, label: row.label, value: F.fmtW(row.watts), active: row.watts > 0 }));
    }

    function outputPorts() {
        const d = full.values;
        return [
            { port: "acOut", glyph: "outlet", label: qsTr("AC out"), watts: F.watts(d["acOutW"]) },
            { port: "usbA", glyph: "usba", label: qsTr("USB-A"),
              watts: F.wattsSum(F.wattsSum(d["usb1W"], d["usb2W"]), d["usb3W"]) },
            { port: "xt150", glyph: "xt150", label: qsTr("XT150"),
              watts: F.wattsSum(d["xt150W1"], d["xt150W2"]) },
            { port: "wireless", glyph: "wireless", label: qsTr("Wireless"), watts: F.watts(d["wirelessW"]) }
        ].filter(row => full.hasPort(row.port))
         .map(row => ({ glyph: row.glyph, label: row.label, value: F.fmtW(row.watts), active: row.watts > 0 }));
    }

    // The hero pill: the full-charge badge, otherwise the reported state.
    // Empty when the device never reported one, so the hero shows no pill.
    function heroBadge() {
        const d = full.values;
        return (d["state"] === "charging" && d["soc"] >= 100)
            ? qsTr("Fully charged")
            : F.stateLabel(d["state"]);
    }

    function healthTop() {
        const d = full.values;
        return [
            { label: qsTr("SOH"), value: F.fmtSoc(d["soh"]) },
            { label: qsTr("Cycles"), value: d["cycles"] >= 0 ? String(d["cycles"]) : "—" },
            { label: qsTr("Cell delta"), value: F.fmtDiff(d["maxVolDiffV"]) }
        ];
    }

    function healthBottom() {
        const d = full.values;
        return [
            { label: qsTr("Cells"), value: F.fmtTemp(d["minCellT"]) + " – " + F.fmtTemp(d["maxCellT"]) },
            { label: full.ultraFamily ? qsTr("PCS DC") : qsTr("BMS"), value: F.fmtTemp(d["bmsT"]) },
            { label: qsTr("MOS"), value: F.fmtTemp(d["mosT"]) },
            { label: full.ultraFamily ? qsTr("PCS AC") : qsTr("MPPT"), value: F.fmtTemp(d["mpptT"]) }
        ];
    }

    function energyMetrics() {
        const d = full.values;
        return [
            { label: qsTr("Total discharged"), value: F.fmtWh(d["dsgWh"]) },
            { label: qsTr("Charge limit"), value: F.fmtSoc(d["maxChgSoc"]) },
            { label: qsTr("Discharge floor"), value: F.fmtSoc(d["minDsgSoc"]) }
        ];
    }

    ColumnLayout {
        id: dashboard
        x: Kirigami.Units.largeSpacing
        width: Math.max(0, full.width - scrollBar.width - 2 * Kirigami.Units.largeSpacing)
        spacing: Kirigami.Units.largeSpacing

        // Header: who is reporting, when it last answered, and settings.
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            DeviceSwitcher {
                id: switcher
                Layout.fillWidth: true
                devices: full.devices
                currentSerial: full.currentSerial
                currentName: full.currentName
                currentOnline: values["online"] ?? false
                loading: full.devicesLoading
                error: full.devicesError
                keysConfigured: full.keysConfigured
                enabled: full.keysConfigured && !full.mockMode
                onOpened: full.deviceListRequested()
                onSelected: sn => full.deviceSelected(sn)
                onRefreshRequested: full.refreshDevicesRequested()
            }
            Label {
                text: F.fmtAgo(values["lastSeen"])
                color: Kirigami.Theme.disabledTextColor
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            }
            Kirigami.Icon {
                source: "settings-menu"
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                TapHandler {
                    onTapped: full.configureRequested()
                }
            }
        }

        Label {
            visible: full.configured && (values["error"] ?? "").length > 0
            text: values["error"] ?? ""
            color: Kirigami.Theme.negativeTextColor
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        Divider {
            Layout.fillWidth: true
        }

        // Hero: the ring, the state, the energy left, and the badge.
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            Gauge {
                id: gaugeHero
                values: full.values
                visible: full.configured
                Layout.preferredWidth: Math.min(Math.max(full.width * 0.34, 100), Math.max(full.height * 0.26, 130))
                Layout.preferredHeight: Layout.preferredWidth
            }

            // Hairline between the ring and the state column. It sits next to
            // the state text, so it stays hidden when the device never
            // reported a state.
            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: gaugeHero.Layout.preferredWidth
                color: full.line
                visible: full.configured && F.stateLabel(values["state"]).length > 0
            }

            ColumnLayout {
                visible: full.configured
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Label {
                    text: F.stateLabel(values["state"])
                    color: Kirigami.Theme.textColor
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize * 1.8
                    font.weight: Font.Bold
                    visible: text.length > 0
                }
                Label {
                    text: F.fmtWh(values["energyWh"]) + " " + qsTr("remaining")
                    color: Kirigami.Theme.disabledTextColor
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize * 1.1
                }
                Badge {
                    text: full.heroBadge()
                    accent: gaugeHero.accent
                    visible: text.length > 0
                }
            }
        }

        Divider {
            Layout.fillWidth: true
        }

        PowerFlow {
            values: full.values
            visible: full.flowVisible
            Layout.fillWidth: true
        }

        Divider {
            visible: full.portsVisible
            Layout.fillWidth: true
        }

        // Ports: input channels on the left, output channels on the right.
        RowLayout {
            visible: full.portsVisible
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Repeater {
                    model: full.inputPorts()
                    delegate: Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing
                        color: "transparent"
                        PortRow {
                            anchors.fill: parent
                            glyph: modelData.glyph
                            label: modelData.label
                            value: modelData.value
                            active: modelData.active
                        }
                    }
                }
            }

            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: full.line
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Repeater {
                    model: full.outputPorts()
                    delegate: Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing
                        color: "transparent"
                        PortRow {
                            anchors.fill: parent
                            glyph: modelData.glyph
                            label: modelData.label
                            value: modelData.value
                            active: modelData.active
                        }
                    }
                }
            }
        }

        Divider {
            visible: full.chartVisible
            Layout.fillWidth: true
        }

        HistoryChart {
            values: full.values
            visible: full.chartVisible
            Layout.fillWidth: true
            Layout.preferredHeight: 150
        }

        Divider {
            visible: full.healthVisible
            Layout.fillWidth: true
        }

        SectionTitle {
            glyph: "shield"
            title: qsTr("Battery health")
            visible: full.healthVisible
        }
        MetricRow {
            items: full.healthTop()
            big: true
            visible: full.healthVisible
        }

        Divider {
            visible: full.energyVisible
            Layout.fillWidth: true
        }

        // Lifetime totals: the picture's last row. The extra rows the picture
        // omits follow, each behind its own Configuration switch.
        RowLayout {
            visible: full.energyVisible
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Glyph {
                glyph: "battery"
                box: true
                color: Kirigami.Theme.textColor
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
            }
            Label {
                text: qsTr("Total charged (lifetime)")
                color: Kirigami.Theme.textColor
                elide: Qt.ElideRight
                Layout.fillWidth: true
            }
            Label {
                text: F.fmtWh(values["chgWh"])
                color: Kirigami.Theme.textColor
                font.weight: Font.DemiBold
            }
        }

        Divider {
            visible: full.tempsVisible
            Layout.fillWidth: true
        }
        MetricRow {
            items: full.healthBottom()
            visible: full.tempsVisible
        }

        Divider {
            visible: full.limitsVisible
            Layout.fillWidth: true
        }
        MetricRow {
            items: full.energyMetrics()
            visible: full.limitsVisible
        }

        Divider {
            visible: full.acBoostVisible
            Layout.fillWidth: true
        }
        MetricRow {
            items: [{ label: qsTr("AC / X-Boost"),
                      value: (values["acOn"] ? qsTr("on") : qsTr("off")) + " · " + (values["xboost"] ? qsTr("on") : qsTr("off")) }]
            visible: full.acBoostVisible
        }

        // Extra battery packs, when the device reports them.
        Divider {
            visible: full.packsVisible
            Layout.fillWidth: true
        }
        SectionTitle {
            glyph: "battery"
            title: qsTr("Extra packs")
            visible: full.packsVisible
        }
        GridLayout {
            visible: full.packsVisible
            Layout.fillWidth: true
            columns: 2
            columnSpacing: Kirigami.Units.largeSpacing

            Repeater {
                model: values["packs"] ?? []

                delegate: Metric {
                    label: qsTr("Pack %1").arg(index + 1)
                    value: F.fmtSoc(modelData["soc"])
                    hint: F.fmtW(modelData["watts"])
                    Layout.fillWidth: true
                }
            }
        }

        // Nothing configured yet: say so. Configuration is on right-click.
        ColumnLayout {
            visible: !full.configured
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                source: "battery-charging"
                Layout.preferredWidth: Kirigami.Units.iconSizes.large
                Layout.preferredHeight: Kirigami.Units.iconSizes.large
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                text: full.keysConfigured
                    ? qsTr("Choose a device to start monitoring.")
                    : qsTr("Enter your EcoFlow developer keys in Settings.")
                color: Kirigami.Theme.textColor
                wrapMode: Text.Wrap
                horizontalAlignment: Qt.AlignHCenter
                Layout.fillWidth: true
            }
            Button {
                visible: full.keysConfigured
                text: qsTr("Select device")
                Layout.alignment: Qt.AlignHCenter
                onClicked: switcher.open()
            }
            Button {
                visible: !full.keysConfigured
                text: qsTr("Configure EcoFlow")
                Layout.alignment: Qt.AlignHCenter
                onClicked: full.configureRequested()
            }
        }
    }
}
