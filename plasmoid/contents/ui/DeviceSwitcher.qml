/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import "devices.js" as Devices

import org.kde.kirigami as Kirigami
import org.kde.kirigami.primitives as KirigamiPrimitives

// Header chip plus an in-window sheet for switching the monitored device.
// The widget owns the list source and the configuration write; this component
// only renders the normalized device rows and emits what the user chose.
Item {
    id: switcher

    property var devices: []
    property string currentSerial: ""
    property string currentName: ""
    property bool currentOnline: false
    property bool loading: false
    property string error: ""
    property bool keysConfigured: false

    signal opened()
    signal selected(string sn)
    signal refreshRequested()

    readonly property var rows: Devices.rows(devices, currentSerial, currentName, currentOnline)
    readonly property string chipLabel: currentName
        || (currentSerial ? qsTr("Device %1").arg(Devices.maskSn(currentSerial))
            : keysConfigured ? qsTr("Select device") : qsTr("EcoFlow Dashboard"))

    implicitHeight: Kirigami.Units.gridUnit * 1.7
    implicitWidth: Kirigami.Units.gridUnit * 12

    activeFocusOnTab: switcher.enabled
    Accessible.name: switcher.chipLabel
    Accessible.role: Accessible.Button
    Accessible.onPressAction: if (switcher.enabled) switcher.open()

    // Ask for the list before the sheet paints, so it never flashes the
    // "no devices" state while the first request is in flight.
    function open() {
        switcher.opened();
        sheet.open();
    }

    // One path for a click and for Return/Enter on the highlighted row.
    function activateRow(index) {
        const row = switcher.rows[index];
        if (!row) {
            return;
        }
        switcher.selected(row.sn);
        sheet.close();
    }

    Keys.onReturnPressed: if (switcher.enabled) switcher.open()
    Keys.onSpacePressed: if (switcher.enabled) switcher.open()

    Rectangle {
        id: chip
        anchors.fill: parent
        radius: height / 2
        color: Qt.hsla(Kirigami.Theme.textColor.hslHue,
            Kirigami.Theme.textColor.hslSaturation,
            Kirigami.Theme.textColor.hslLightness,
            hover.hovered && switcher.enabled ? 0.12 : 0.06)
        border.width: switcher.activeFocus ? 2 : 1
        border.color: switcher.activeFocus
            ? Kirigami.Theme.highlightColor
            : Qt.hsla(Kirigami.Theme.textColor.hslHue,
                Kirigami.Theme.textColor.hslSaturation,
                Kirigami.Theme.textColor.hslLightness, 0.14)
        scale: tap.pressed ? 0.98 : 1.0

        Behavior on color { ColorAnimation { duration: 120 } }
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }

        HoverHandler {
            id: hover
            enabled: switcher.enabled
            cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
            id: tap
            enabled: switcher.enabled
            onTapped: switcher.open()
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Kirigami.Units.smallSpacing * 1.5
            anchors.rightMargin: Kirigami.Units.smallSpacing
            spacing: Kirigami.Units.smallSpacing

            Rectangle {
                Layout.preferredWidth: 7
                Layout.preferredHeight: 7
                radius: 3.5
                Layout.alignment: Qt.AlignVCenter
                visible: switcher.currentSerial.length > 0 || switcher.currentName.length > 0
                color: switcher.currentOnline
                    ? Kirigami.Theme.positiveTextColor
                    : Kirigami.Theme.negativeTextColor
            }

            Label {
                Layout.fillWidth: true
                text: switcher.chipLabel
                elide: Text.ElideRight
                font.weight: Font.DemiBold
                color: switcher.enabled
                    ? Kirigami.Theme.textColor
                    : Kirigami.Theme.disabledTextColor
            }

            Kirigami.Icon {
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                source: "arrow-down-symbolic"
                visible: switcher.enabled
                rotation: sheet.visible ? 180 : 0
                Behavior on rotation {
                    NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
                }
            }
        }
    }

    Popup {
        id: sheet
        parent: switcher
        modal: true
        dim: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        padding: Kirigami.Units.largeSpacing
        width: switcher.parent ? switcher.parent.width : Kirigami.Units.gridUnit * 18
        x: 0
        y: switcher.height + Kirigami.Units.smallSpacing
        transformOrigin: Item.Top

        enter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: 160
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                property: "scale"
                from: 0.97
                to: 1
                duration: 160
                easing.type: Easing.OutCubic
            }
        }
        exit: Transition {
            NumberAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: 120
                easing.type: Easing.InCubic
            }
            NumberAnimation {
                property: "scale"
                from: 1
                to: 0.97
                duration: 120
                easing.type: Easing.InCubic
            }
        }

        onOpened: {
            if (list.visible) {
                list.currentIndex = 0;
                list.forceActiveFocus();
            }
        }

        background: KirigamiPrimitives.ShadowedRectangle {
            radius: Kirigami.Units.gridUnit
            color: Kirigami.Theme.backgroundColor
            border.width: 1
            border.color: Qt.hsla(Kirigami.Theme.textColor.hslHue,
                Kirigami.Theme.textColor.hslSaturation,
                Kirigami.Theme.textColor.hslLightness, 0.12)
            shadow.size: Kirigami.Units.gridUnit * 1.5
            shadow.yOffset: 4
            shadow.color: Qt.rgba(0, 0, 0, 0.35)
        }

        contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Switch device")
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                ToolButton {
                    icon.name: "window-close-symbolic"
                    Accessible.name: qsTr("Close")
                    onClicked: sheet.close()
                }
            }

            Divider {
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing
                visible: switcher.loading

                BusyIndicator {
                    running: switcher.loading
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Looking for devices…")
                    color: Kirigami.Theme.disabledTextColor
                    elide: Text.ElideRight
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing
                visible: !switcher.loading && switcher.error.length > 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Kirigami.Icon {
                        Layout.preferredWidth: Kirigami.Units.iconSizes.small
                        Layout.preferredHeight: Kirigami.Units.iconSizes.small
                        source: "dialog-warning-symbolic"
                        color: Kirigami.Theme.negativeTextColor
                    }
                    Label {
                        Layout.fillWidth: true
                        text: switcher.error
                        wrapMode: Text.Wrap
                        color: Kirigami.Theme.negativeTextColor
                    }
                }

                Button {
                    text: qsTr("Retry")
                    icon.name: "view-refresh-symbolic"
                    Layout.alignment: Qt.AlignRight
                    onClicked: switcher.refreshRequested()
                }
            }

            Label {
                Layout.fillWidth: true
                visible: !switcher.loading && switcher.error.length === 0
                    && switcher.rows.length === 0
                text: switcher.keysConfigured
                    ? qsTr("No devices found in this account.")
                    : qsTr("Add your developer keys in Settings first.")
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.Wrap
            }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(switcher.rows.length, 6)
                    * Kirigami.Units.gridUnit * 2.5
                // The synthetic current row is the only row while the account
                // list is loading or failed, and the spec keeps it visible.
                visible: switcher.rows.length > 0
                clip: true
                model: switcher.rows
                keyNavigationWraps: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }

                // Return activates the highlighted row; key events bubble here
                // from the focused delegate.
                Keys.onReturnPressed: switcher.activateRow(currentIndex)
                Keys.onEnterPressed: switcher.activateRow(currentIndex)

                // Deferred: focusing during the visible binding's own
                // evaluation re-enters the rows binding.
                onVisibleChanged: Qt.callLater(function() {
                    if (list.visible && sheet.visible) {
                        list.currentIndex = 0;
                        list.forceActiveFocus();
                    }
                })

                delegate: ItemDelegate {
                    id: row
                    width: ListView.view.width
                    height: Kirigami.Units.gridUnit * 2.5
                    hoverEnabled: true
                    Accessible.name: modelData.name + " " + modelData.serial
                    Accessible.description: modelData.online
                        ? qsTr("Online") : qsTr("Offline")
                    onClicked: switcher.activateRow(index)

                    background: Rectangle {
                        radius: Kirigami.Units.smallSpacing
                        color: modelData.current
                            ? Qt.hsla(Kirigami.Theme.highlightColor.hslHue,
                                Kirigami.Theme.highlightColor.hslSaturation,
                                Kirigami.Theme.highlightColor.hslLightness, 0.14)
                            : row.pressed
                                ? Qt.hsla(Kirigami.Theme.textColor.hslHue,
                                    Kirigami.Theme.textColor.hslSaturation,
                                    Kirigami.Theme.textColor.hslLightness, 0.12)
                                : row.hovered
                                    ? Qt.hsla(Kirigami.Theme.textColor.hslHue,
                                        Kirigami.Theme.textColor.hslSaturation,
                                        Kirigami.Theme.textColor.hslLightness, 0.08)
                                    : "transparent"
                        Behavior on color { ColorAnimation { duration: 120 } }
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Rectangle {
                            Layout.preferredWidth: 7
                            Layout.preferredHeight: 7
                            radius: 3.5
                            Layout.alignment: Qt.AlignVCenter
                            color: modelData.online
                                ? Kirigami.Theme.positiveTextColor
                                : Kirigami.Theme.disabledTextColor
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0

                            Label {
                                Layout.fillWidth: true
                                text: modelData.name
                                elide: Text.ElideRight
                                font.weight: modelData.current ? Font.DemiBold : Font.Normal
                            }
                            Label {
                                Layout.fillWidth: true
                                text: [modelData.detail, modelData.serial,
                                    modelData.online ? "" : qsTr("Offline")]
                                    .filter(Boolean).join(" · ")
                                color: Kirigami.Theme.disabledTextColor
                                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                                elide: Text.ElideRight
                            }
                        }

                        Kirigami.Icon {
                            Layout.preferredWidth: Kirigami.Units.iconSizes.small
                            Layout.preferredHeight: Kirigami.Units.iconSizes.small
                            source: "checkmark-symbolic"
                            visible: modelData.current
                            color: Kirigami.Theme.highlightColor
                        }
                    }
                }
            }

            Divider {
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true

                Item { Layout.fillWidth: true }

                Button {
                    text: qsTr("Refresh")
                    icon.name: "view-refresh-symbolic"
                    enabled: !switcher.loading
                    onClicked: switcher.refreshRequested()
                }
            }
        }
    }
}
