/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecofamily.h"

namespace EcoFamily {

namespace {

struct Entry {
    Id id;
    const char *key;
    const char *name;
    double solarFactor;
    double carFactor;
    double dcOutFactor;
    double batteryVolFactor;
    const char *ports;
};

// Factors come from the community integration's sensor entity classes:
//   InWattsSolarSensorEntity / OutWattsDcSensorEntity divide by 10,
//   MilliVoltSensorEntity divides by 1000, VoltSensorEntity does not.
const Entry table[] = {
    {Id::Delta2, "delta2", "DELTA 2", 1.0, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::Delta2Max, "delta2max", "DELTA 2 Max", 1.0, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA xt150 wireless"},
    {Id::Delta3, "delta3", "DELTA 3", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::Delta3Plus, "delta3plus", "DELTA 3 Plus", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::Delta3MaxPlus, "delta3maxplus", "DELTA 3 Max Plus", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::Delta3_1500, "delta31500", "DELTA 3 1500", 1.0, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::DeltaMax, "deltamax", "DELTA Max", 0.1, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA xt150"},
    {Id::DeltaMini, "deltamini", "DELTA Mini", 0.1, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::DeltaPro, "deltapro", "DELTA Pro", 0.1, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA xt150"},
    {Id::DeltaPro3, "deltapro3", "DELTA Pro 3", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::DeltaProUltra, "deltaproultra", "DELTA Pro Ultra", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River2, "river2", "RIVER 2", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River2Max, "river2max", "RIVER 2 Max", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River2Pro, "river2pro", "RIVER 2 Pro", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River3, "river3", "RIVER 3", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River3Plus, "river3plus", "RIVER 3 Plus", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::RiverMax, "rivermax", "RIVER Max", 1.0, 1.0, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::RiverPro, "riverpro", "RIVER Pro", 1.0, 1.0, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::RiverMini, "rivermini", "RIVER Mini", 1.0, 1.0, 0.1, 1.0, "solar acIn acOut"},
};

QString normalizedName(const QString &value)
{
    QString out;
    out.reserve(value.size());
    bool space = false;
    for (const QChar c : value) {
        if (c.isLetterOrNumber()) {
            out.append(c.toUpper());
            space = false;
        } else if (!space) {
            out.append(QLatin1Char(' '));
            space = true;
        }
    }
    return out.trimmed();
}

Id fromName(const QString &productName)
{
    const QString wanted = normalizedName(productName);
    if (wanted.isEmpty()) {
        return Id::Unknown;
    }

    // Exact match first, so "DELTA 2" cannot swallow "DELTA 2 Max".
    for (const Entry &entry : table) {
        if (wanted == normalizedName(QString::fromLatin1(entry.name))) {
            return entry.id;
        }
    }

    // Then the longest contained name, so "DELTA Pro Ultra X" resolves to
    // "DELTA Pro Ultra" and "EcoFlow DELTA 2 Max" resolves to "DELTA 2 Max".
    const Entry *best = nullptr;
    int bestLength = 0;
    for (const Entry &entry : table) {
        const QString candidate = normalizedName(QString::fromLatin1(entry.name));
        if (candidate.size() > bestLength && wanted.contains(candidate)) {
            best = &entry;
            bestLength = candidate.size();
        }
    }
    return best ? best->id : Id::Unknown;
}

bool has(const QVariantMap &raw, const char *key)
{
    return raw.contains(QLatin1String(key));
}

Id fromShape(const QVariantMap &raw)
{
    // DELTA Pro Ultra (the inverter model) exposes only the hs_yj751_* block.
    // DELTA Pro Ultra X speaks the DELTA Pro 3 dialect and adds cms_batt_vol +
    // pow_get_ac.
    if (has(raw, "hs_yj751_pd_appshow_addr.soc")
        || has(raw, "hs_yj751_pd_bp_addr.bpInfo.0.bpSoc")
        || (has(raw, "cms_batt_vol") && has(raw, "pow_get_ac"))) {
        return Id::DeltaProUltra;
    }

    // Flat snake_case: DELTA 3 / RIVER 3 / DELTA 3 Plus use bms_batt_*.
    if (has(raw, "bms_batt_soc") || has(raw, "pow_in_sum_w")) {
        if (has(raw, "plug_in_info_ac_in_vol") || has(raw, "all_err_code")) {
            return Id::River3;
        }
        return Id::Delta3;
    }

    // Flat camelCase: DELTA Pro 3 and DELTA 3 Max Plus.
    if (has(raw, "cmsBattSoc") || has(raw, "powGetAcIn")) {
        return has(raw, "powGetPv2") ? Id::Delta3MaxPlus : Id::DeltaPro3;
    }

    // Legacy bms_bmsStatus.*: DELTA 2 family, RIVER 2 family and DELTA 3 1500.
    if (has(raw, "bms_bmsStatus.soc") || has(raw, "bms_bmsStatus.vol")) {
        if (has(raw, "bms_slave.soc") || has(raw, "bms_slave_bmsSlaveStatus_1.soc")) {
            return Id::Delta3_1500;
        }
        if (has(raw, "pd.typecChaWatts") || has(raw, "mppt.chgType")) {
            return Id::River2;
        }
        if (has(raw, "mppt.pv2InWatts")) {
            return Id::Delta2Max;
        }
        return Id::Delta2;
    }

    // RIVER Mini reports only the inverter block.
    if (has(raw, "inv.soc")) {
        return Id::RiverMini;
    }

    // Legacy bmsMaster.*: DELTA Max/Mini/Pro use 0.1 solar; RIVER Max/Pro do
    // not report mppt.inWatts at all.
    if (has(raw, "bmsMaster.soc") || has(raw, "bmsMaster.vol")) {
        if (has(raw, "mppt.inWatts") || has(raw, "mppt.carOutWatts") || has(raw, "mppt.dcdc12vWatts")) {
            return has(raw, "bmsSlave2.soc") ? Id::DeltaPro : Id::DeltaMax;
        }
        if (has(raw, "bmsSlave2.soc")) {
            return Id::DeltaPro;
        }
        if (has(raw, "bmsSlave1.soc")) {
            return Id::RiverMax;
        }
        return Id::DeltaMini;
    }

    return Id::Unknown;
}

} // namespace

Id detect(const QString &productName, const QVariantMap &raw)
{
    const Id byName = fromName(productName);
    return byName == Id::Unknown ? fromShape(raw) : byName;
}

Profile profile(Id id)
{
    for (const Entry &entry : table) {
        if (entry.id == id) {
            Profile p;
            p.id = entry.id;
            p.key = entry.key;
            p.name = entry.name;
            p.solarFactor = entry.solarFactor;
            p.carFactor = entry.carFactor;
            p.dcOutFactor = entry.dcOutFactor;
            p.batteryVolFactor = entry.batteryVolFactor;
            p.ports = entry.ports;
            return p;
        }
    }

    // Unknown keeps the factors the engine shipped before family detection and
    // advertises every port, so an unrecognised device shows all rows.
    Profile p;
    p.id = Id::Unknown;
    p.key = "unknown";
    p.name = "";
    p.solarFactor = 1.0;
    p.carFactor = 0.1;
    p.dcOutFactor = 0.1;
    p.batteryVolFactor = 0.001;
    p.ports = "solar acIn car usbc acOut usbA xt150 wireless";
    return p;
}

QString name(Id id)
{
    return QString::fromLatin1(profile(id).name);
}

QStringList ports(Id id)
{
    return QString::fromLatin1(profile(id).ports).split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

QString provenance(const QString &productName, const QVariantMap &raw)
{
    const Id byName = fromName(productName);
    if (byName != Id::Unknown) {
        return QStringLiteral("name");
    }
    return fromShape(raw) == Id::Unknown ? QStringLiteral("unknown") : QStringLiteral("shape");
}

} // namespace EcoFamily
