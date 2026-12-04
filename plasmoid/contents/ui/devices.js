/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

// Pure device-list rows for the switcher. No Qt, no state.
// The engine's list entries are { sn, name, product, online }.

function maskSn(sn) {
    const s = String(sn ?? "");
    return s ? "…" + s.slice(-4) : "";
}

function rows(devices, currentSerial, currentName, currentOnline) {
    const current = String(currentSerial ?? "");
    const list = Array.isArray(devices) ? devices : [];
    const seen = new Set();
    const out = [];

    for (const entry of list) {
        if (!entry) continue;
        const sn = String(entry.sn ?? "");
        if (!sn || seen.has(sn)) continue;
        seen.add(sn);
        const product = String(entry.product ?? "");
        const name = String(entry.name ?? "") || product || "EcoFlow device";
        out.push({
            sn: sn,
            name: name,
            detail: product && product !== name ? product : "",
            serial: maskSn(sn),
            online: Boolean(entry.online),
            current: sn === current
        });
    }

    if (current && !seen.has(current)) {
        out.push({
            sn: current,
            name: String(currentName ?? "") || "EcoFlow device",
            detail: "",
            serial: maskSn(current),
            online: Boolean(currentOnline),
            current: true
        });
    }

    out.sort((a, b) => (b.current - a.current)
        || (b.online - a.online)
        || a.name.toLowerCase().localeCompare(b.name.toLowerCase())
        || a.sn.localeCompare(b.sn));
    return out;
}
