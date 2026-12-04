/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#pragma once

#include <QVariantMap>
#include <QVariantList>

namespace EcoModel {

/**
 * The normalized contract between the engine and the plasmoid. Every value the
 * UI reads is published under these keys, already scaled to human units:
 *
 * identity   online (bool), sn, deviceName, productType (int), model (int),
 *            family (human name, empty when unknown),
 *            familySource ("name" | "shape" | "unknown": how `family` was
 *            identified; port rows are hidden only on "name"),
 *            ports (QStringList of solar/acIn/car/usbc/acOut/usbA/xt150/wireless)
 * battery    soc (int %), socExact (double), soh (int %), cycles (int),
 *            energyWh (Wh remaining), capacityWh (Wh full)
 * time       timeToFullMin, timeToEmptyMin (minutes)
 * power      inW, outW (device totals), acInW, acOutW, solarW (PV total),
 *            carW, typec1W, typec2W, typec3W, usb1W, usb2W, usb3W,
 *            wirelessW, xt150W1, xt150W2
 * grid       acVol (V), acAmp (A), acFreq (Hz)
 * health     minCellV, maxCellV, maxVolDiffV (V), minCellT, maxCellT, bmsT,
 *            mosT, mpptT (°C)
 * packs      packCount (int), packs (QVariantList of {soc, watts, sn, state})
 * settings   maxChgSoc, minDsgSoc, acOn, xboost, standbyMin
 * energy     chgWh, dsgWh (accumulated)
 * status     state ("charging"/"discharging"/"idle"), lastSeen (UTC ms),
 *            error ("" when clean)
 *
 * `state` comes from the device's own direction field: cmsChgDsgState on
 * DELTA Pro 3 / DELTA 3 / RIVER 3, pd.chgDsgState on DELTA 2 / DELTA 2 Max /
 * DELTA Max. Both encode 0 = idle, 1 = discharging, 2 = charging. When no
 * direction field exists, the physical readings decide — battery current first,
 * then the device power totals, then the inverter pair, then a plugged pack
 * that is still in a charge stage. ems.chgState is the charge stage (CC/CV/UPS),
 * not a direction.
 *
 * Every numeric key is -1 when the device did not report it (booleans false),
 * never a fabricated 0 — `0 W` means idle, `—` means unreported. Exceptions:
 * the grid values (acVol, acAmp, acFreq) and packCount fall back to 0, which
 * the UI never displays as a measurement.
 */
QVariantMap normalize(const QVariantMap &raw,
                      const QString &sn,
                      const QString &deviceName,
                      int productType,
                      int model,
                      bool online,
                      const QString &productName = QString());

/** One entry of /iot-open/sign/device/list → {sn, name, product, online}. */
QVariantMap normalizeDevice(const QVariantMap &entry);

/** Raw dotted keys → normalized. Exposed for tests. */
double pick(const QVariantMap &raw, std::initializer_list<const char *> keys, double factor, double fallback);

} // namespace EcoModel
