/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import "format.js" as F
import "notify.js" as N
import org.kde.notification

Item {
    id: root

    // The normalized map from Eco::Source.
    required property var values

    // Suppressed in mock preview, while unconfigured, and until the first real sample.
    property bool active: false

    // Per-event switches, all on by default.
    property bool notifyCharging: true
    property bool notifyDischarging: true
    property bool notifyFull: true
    property bool notifyLow: true

    // Low-battery threshold (5–50 %).
    property int lowSoc: 20

    signal activated()

    // Internal state from notify.js.
    property var notifState: N.initial()

    // One Notification per event so repeated events replace instead of stacking.
    Notification {
        id: notifCharging
        componentName: "plasma_workspace"
        eventId: "notification"
        autoDelete: true
        defaultAction: openAction
    }
    Notification {
        id: notifDischarging
        componentName: "plasma_workspace"
        eventId: "notification"
        autoDelete: true
        defaultAction: openAction
    }
    Notification {
        id: notifFull
        componentName: "plasma_workspace"
        eventId: "notification"
        autoDelete: true
        defaultAction: openAction
    }
    Notification {
        id: notifLow
        componentName: "plasma_workspace"
        eventId: "notification"
        autoDelete: true
        defaultAction: openAction
        urgency: Notification.HighUrgency
    }

    // Default action: click opens the widget.
    NotificationAction {
        id: openAction
        label: i18n("Open")
        onActivated: root.activated()
    }

    // React to every new telemetry sample.
    onValuesChanged: {
        if (!root.active) return;
        const r = N.step(root.notifState, root.values, root.lowSoc);
        root.notifState = r.next;
        for (const ev of r.events) {
            root.send(ev);
        }
    }

    // Re-arm cleanly when the threshold changes.
    onLowSocChanged: {
        root.notifState = N.initial();
    }

    function send(name) {
        const d = root.values;
        if (!d) return;
        const dev = d["deviceName"] ? d["deviceName"] : qsTr("EcoFlow Dashboard");
        const soc = d["soc"];
        const toFull = d["timeToFullMin"];
        const toEmpty = d["timeToEmptyMin"];

        let n, title, text, icon;

        switch (name) {
        case "charging":
            if (!root.notifyCharging) return;
            n = notifCharging;
            title = i18n("EcoFlow: Charging started");
            icon = "battery-good-charging";
            text = i18n("%1 · %2%", dev, soc);
            if (toFull >= 0) text += " · " + i18n("%1 to full", F.fmtMin(toFull));
            break;
        case "discharging":
            if (!root.notifyDischarging) return;
            n = notifDischarging;
            title = i18n("EcoFlow: Discharging started");
            icon = "battery-good";
            text = i18n("%1 · %2%", dev, soc);
            if (toEmpty >= 0) text += " · " + i18n("%1 remaining", F.fmtMin(toEmpty));
            break;
        case "full":
            if (!root.notifyFull) return;
            n = notifFull;
            title = i18n("EcoFlow: Fully charged");
            icon = "battery-full-charged";
            text = i18n("%1 · %2%", dev, soc);
            break;
        case "low":
            if (!root.notifyLow) return;
            n = notifLow;
            title = i18n("EcoFlow: Battery low");
            icon = "battery-caution";
            text = i18n("%1 · %2%", dev, soc);
            if (toEmpty >= 0) text += " · " + i18n("%1 remaining", F.fmtMin(toEmpty));
            break;
        default:
            return;
        }

        n.title = title;
        n.text = text;
        n.iconName = icon;
        n.sendEvent();
    }
}