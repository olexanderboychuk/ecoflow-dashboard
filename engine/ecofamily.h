/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace EcoFamily {

/** Battery power stations this dashboard knows how to scale. */
enum class Id {
    Unknown,
    Delta2,
    Delta2Max,
    Delta3,
    Delta3Plus,
    Delta3MaxPlus,
    Delta3_1500,
    DeltaMax,
    DeltaMini,
    DeltaPro,
    DeltaPro3,
    DeltaProUltra,
    River2,
    River2Max,
    River2Pro,
    River3,
    River3Plus,
    RiverMax,
    RiverPro,
    RiverMini,
};

/**
 * Static description of one family. The factors are the only places where the
 * same raw key means different units on different products:
 *
 *   solarFactor       mppt.inWatts / mppt.pv2InWatts (1.0 or 0.1)
 *   carFactor         pd.carWatts                   (1.0 or 0.1)
 *   dcOutFactor       mppt.carOutWatts / mppt.dcdc12vWatts (always 0.1)
 *   batteryVolFactor  bms_bmsStatus.vol             (0.001 mV or 1.0 V)
 *
 * `ports` is a space-separated token list from the set
 * solar acIn car usbc acOut usbA xt150 wireless.
 */
struct Profile {
    Id id = Id::Unknown;
    const char *key = "unknown";
    const char *name = "";
    double solarFactor = 1.0;
    double carFactor = 0.1;
    double dcOutFactor = 0.1;
    double batteryVolFactor = 0.001;
    const char *ports = "";
};

/**
 * Family from the /device/list productName, falling back to the raw key shape
 * when the name is empty or unrecognised. Never throws.
 */
Id detect(const QString &productName, const QVariantMap &raw);

/** Static profile for a family; never null. */
Profile profile(Id id);

/** Human name, e.g. "DELTA 2 Max"; empty for Id::Unknown. */
QString name(Id id);

/** Port tokens this family reports, for the detail view. */
QStringList ports(Id id);

/**
 * How `detect` would identify this device: "name" when the product name
 * identified it, "shape" when only the raw key layout suggested a family,
 * "unknown" when neither did. The detail view hides port rows only on a
 * "name" identification, so a guess never removes a row a real device has.
 */
QString provenance(const QString &productName, const QVariantMap &raw);

} // namespace EcoFamily
