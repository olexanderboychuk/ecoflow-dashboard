/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecomodel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QDateTime>

namespace EcoModel {

namespace {

/** First numeric raw value in `keys`, as a double; NaN when none is usable. */
double firstValue(const QVariantMap &raw, std::initializer_list<const char *> keys)
{
    for (const char *key : keys) {
        const auto it = raw.find(QLatin1String(key));
        if (it != raw.end()) {
            bool ok = false;
            const double v = it->toDouble(&ok); // quota values also arrive as strings
            if (ok) {
                return v;
            }
        }
    }
    return std::nan("1");
}

} // namespace

double pick(const QVariantMap &raw, std::initializer_list<const char *> keys, double factor, double fallback)
{
    const double v = firstValue(raw, keys);
    if (std::isnan(v)) {
        return fallback;
    }
    return v * factor;
}

QVariantMap normalize(const QVariantMap &raw,
                      const QString &sn,
                      const QString &deviceName,
                      int productType,
                      int model,
                      bool online,
                      const QString &productName)
{
    Q_UNUSED(productName); // Step 4 (Task 2) consumes the family profile.

    QVariantMap d;
    d[QStringLiteral("online")] = online;
    d[QStringLiteral("sn")] = sn;
    d[QStringLiteral("deviceName")] = deviceName;
    d[QStringLiteral("productType")] = productType;
    d[QStringLiteral("model")] = model;
    d[QStringLiteral("lastSeen")] = QDateTime::currentMSecsSinceEpoch();

    // Battery. f32 variants carry the decimal the LCD shows; integer soc is the
    // headline number.
    const double socExact = pick(raw, {"bms_bmsStatus.f32ShowSoc", "bmsMaster.f32ShowSoc", "cmsBattSoc"}, 1.0, -1);
    const double soc = pick(raw, {"bms_bmsStatus.soc", "bmsMaster.soc", "cmsBattSoc", "bms_emsStatus.lcdShowSoc", "ems.lcdShowSoc", "pd.soc"}, 1.0, -1);
    d[QStringLiteral("soc")] = soc >= 0 ? int(qRound(soc)) : -1;
    d[QStringLiteral("socExact")] = socExact;

    d[QStringLiteral("soh")] = int(qRound(pick(raw, {"bms_bmsStatus.soh", "bmsMaster.soh", "cmsBattSoh", "bms_bmsInfo.soh"}, 1.0, -1)));
    d[QStringLiteral("cycles")] = int(qRound(pick(raw, {"bms_bmsStatus.cycles", "bmsMaster.cycles", "bms_bmsInfo.bsmCycles"}, 1.0, -1)));

    // Capacity: mAh × mV → Wh.
    const double volV = pick(raw, {"bms_bmsStatus.vol", "bmsMaster.vol", "ems.paraVolMax"}, 0.001, -1);
    const double remainMah = pick(raw, {"bms_bmsStatus.remainCap", "bmsMaster.remainCap"}, 1.0, -1);
    const double fullMah = pick(raw, {"bms_bmsStatus.fullCap", "bmsMaster.fullCap"}, 1.0, -1);
    if (volV > 0 && remainMah > 0) {
        d[QStringLiteral("energyWh")] = qRound(remainMah * volV / 1000.0);
    }
    if (volV > 0 && fullMah > 0) {
        d[QStringLiteral("capacityWh")] = qRound(fullMah * volV / 1000.0);
    }

    // Time, minutes as reported by the EMS.
    d[QStringLiteral("timeToFullMin")] = int(qRound(pick(raw, {"bms_emsStatus.chgRemainTime", "ems.chgRemainTime", "cmsChgRemTime"}, 1.0, -1)));
    d[QStringLiteral("timeToEmptyMin")] = int(qRound(pick(raw, {"bms_emsStatus.dsgRemainTime", "ems.dsgRemainTime", "cmsDsgRemTime"}, 1.0, -1)));

    // Power. Device totals and inverter/mppt channels are raw watts; BMS-side
    // watts and car/QC outputs carry a 0.1 factor. A channel the device never
    // reported is -1, not 0: `0 W` means "idle", `—` means "unreported".
    d[QStringLiteral("inW")] = qRound(pick(raw, {"pd.wattsInSum", "powInSumW"}, 1.0, -1));
    d[QStringLiteral("outW")] = qRound(pick(raw, {"pd.wattsOutSum", "powOutSumW"}, 1.0, -1));
    d[QStringLiteral("acInW")] = qRound(pick(raw, {"pd.invInWatts", "inv.inputWatts", "powGetAcIn"}, 1.0, -1));
    d[QStringLiteral("acOutW")] = qRound(pick(raw, {"pd.invOutWatts", "inv.outputWatts", "powGetAcLvOut"}, 1.0, -1));

    // Solar: DELTA 2 family reports two MPPT inputs; DELTA Pro 3 reports
    // powGetPvH/powGetPvL. Sum only the channels that reported.
    const double mppt1 = pick(raw, {"mppt.inWatts"}, 1.0, -1);
    const double mppt2 = pick(raw, {"mppt.pv2InWatts"}, 1.0, -1);
    const double pvH = pick(raw, {"powGetPvH"}, 1.0, -1);
    const double pvL = pick(raw, {"powGetPvL"}, 1.0, -1);
    const double mpptSum = (mppt1 < 0 ? 0.0 : mppt1) + (mppt2 < 0 ? 0.0 : mppt2);
    const double pvSum = (pvH < 0 ? 0.0 : pvH) + (pvL < 0 ? 0.0 : pvL);
    d[QStringLiteral("solarW")] = (mppt1 >= 0 || mppt2 >= 0)
        ? qRound(mpptSum)
        : ((pvH >= 0 || pvL >= 0) ? qRound(pvSum) : -1);

    d[QStringLiteral("carW")] = qRound(pick(raw, {"pd.carWatts", "mppt.carOutWatts"}, 0.1, -1));
    d[QStringLiteral("typec1W")] = qRound(pick(raw, {"pd.typec1Watts"}, 1.0, -1));
    d[QStringLiteral("typec2W")] = qRound(pick(raw, {"pd.typec2Watts"}, 1.0, -1));
    d[QStringLiteral("usb1W")] = qRound(pick(raw, {"pd.usb1Watts"}, 1.0, -1));
    d[QStringLiteral("usb2W")] = qRound(pick(raw, {"pd.usb2Watts"}, 1.0, -1));
    d[QStringLiteral("wirelessW")] = qRound(pick(raw, {"pd.wirelessWatts", "pd.wireWatts"}, 1.0, -1));
    d[QStringLiteral("xt150W1")] = qRound(pick(raw, {"pd.XT150Watts1"}, 1.0, -1));
    d[QStringLiteral("xt150W2")] = qRound(pick(raw, {"pd.XT150Watts2"}, 1.0, -1));

    d[QStringLiteral("acVol")] = pick(raw, {"inv.acInVol", "inv.invOutVol"}, 0.001, 0);
    d[QStringLiteral("acAmp")] = pick(raw, {"inv.acInAmp", "inv.invOutAmp"}, 0.001, 0);
    d[QStringLiteral("acFreq")] = pick(raw, {"inv.acInFreq", "inv.invOutFreq"}, 1.0, 0);

    // Health.
    d[QStringLiteral("minCellV")] = pick(raw, {"bms_bmsStatus.minCellVol", "bmsMaster.minCellVol"}, 0.001, -1);
    d[QStringLiteral("maxCellV")] = pick(raw, {"bms_bmsStatus.maxCellVol", "bmsMaster.maxCellVol"}, 0.001, -1);
    d[QStringLiteral("maxVolDiffV")] = pick(raw, {"bms_bmsStatus.maxVolDiff", "bmsMaster.maxVolDiff"}, 0.001, -1);
    d[QStringLiteral("minCellT")] = pick(raw, {"bms_bmsStatus.minCellTemp", "bmsMaster.minCellTemp"}, 1.0, -1);
    d[QStringLiteral("maxCellT")] = pick(raw, {"bms_bmsStatus.maxCellTemp", "bmsMaster.maxCellTemp"}, 1.0, -1);
    d[QStringLiteral("bmsT")] = pick(raw, {"bms_bmsStatus.temp", "bmsMaster.temp"}, 1.0, -1);
    d[QStringLiteral("mosT")] = pick(raw, {"bms_bmsStatus.maxMosTemp", "bmsMaster.maxMosTemp"}, 1.0, -1);
    d[QStringLiteral("mpptT")] = pick(raw, {"mppt.mpptTemp"}, 1.0, -1);

    // Extra packs / slaves: bms_kitInfo.watts is a list of per-pack objects.
    // It arrives as JSON inside the quota map, so accept both shapes.
    const QVariant kitVar = raw.value(QLatin1String("bms_kitInfo.watts"));
    QVariantList kitList;
    if (kitVar.canConvert<QJsonArray>()) {
        for (const QJsonValue &v : qvariant_cast<QJsonArray>(kitVar)) {
            if (v.isObject()) {
                kitList.append(v.toObject().toVariantMap());
            }
        }
    } else {
        kitList = kitVar.toList();
    }

    QVariantList packs;
    for (const QVariant &item : kitList) {
        const QVariantMap kitMap = item.toMap();
        if (kitMap.isEmpty()) {
            continue;
        }
        QVariantMap pack;
        pack[QStringLiteral("soc")] = kitMap.value(QStringLiteral("soc")).toInt();
        pack[QStringLiteral("watts")] = kitMap.value(QStringLiteral("curPower")).toInt();
        pack[QStringLiteral("sn")] = kitMap.value(QStringLiteral("sn")).toString();
        pack[QStringLiteral("state")] = kitMap.value(QStringLiteral("appState")).toInt();
        packs.append(pack);
    }
    d[QStringLiteral("packs")] = packs;
    d[QStringLiteral("packCount")] = packs.isEmpty()
        ? int(pick(raw, {"bms_kitInfo.kitNum"}, 1.0, 0))
        : packs.size();

    // Settings readback.
    d[QStringLiteral("maxChgSoc")] = int(qRound(pick(raw, {"bms_emsStatus.maxChargeSoc", "ems.maxChargeSoc", "cmsMaxChgSoc"}, 1.0, -1)));
    d[QStringLiteral("minDsgSoc")] = int(qRound(pick(raw, {"bms_emsStatus.minDsgSoc", "ems.minDsgSoc", "cmsMinDsgSoc"}, 1.0, -1)));
    d[QStringLiteral("acOn")] = pick(raw, {"inv.cfgAcEnabled"}, 1.0, 0) > 0;
    d[QStringLiteral("xboost")] = pick(raw, {"inv.cfgAcXboost"}, 1.0, 0) > 0;
    d[QStringLiteral("standbyMin")] = int(qRound(pick(raw, {"inv.standbyMins", "inv.standbyMin", "pd.standbyMin"}, 1.0, -1)));

    // Accumulated energy. Unreported totals are -1, so the lifetime row reads
    // `—` instead of `0.0 kWh`.
    d[QStringLiteral("chgWh")] = qRound(pick(raw, {"bms_bmsInfo.accuChgEnergy"}, 1.0, -1));
    d[QStringLiteral("dsgWh")] = qRound(pick(raw, {"bms_bmsInfo.accuDsgEnergy"}, 1.0, -1));

    // State: charging / discharging / idle.
    //
    // DELTA Pro 3 / DELTA 3 / RIVER 3 report cmsChgDsgState; DELTA 2 /
    // DELTA 2 Max / DELTA Max report pd.chgDsgState. Both use the same encoding:
    // 0 = idle, 1 = discharging, 2 = charging. The cms field wins when both are
    // present.
    //
    // bms_emsStatus/ems.chgState is the charge stage (CC/CV/UPS), not a
    // direction: on a full pack it can read CC while the cable is plugged and
    // no current flows, so it is only used as a last resort together with
    // chgLinePlug. When no direction field exists, the physical truth decides:
    //
    //   1. the battery current bms_bmsStatus.amp (mA, negative = discharging),
    //   2. the device power totals (all inputs vs all outputs),
    //   3. the inverter pair (pd.invInWatts/pd.invOutWatts, then inv.*).
    const double cmsState = firstValue(raw, {"cmsChgDsgState", "bmsChgDsgState"});
    const double pdState = firstValue(raw, {"pd.chgDsgState"});
    QString state = QStringLiteral("idle");
    if (!std::isnan(cmsState)) {
        if (cmsState == 2) {
            state = QStringLiteral("charging");
        } else if (cmsState == 1) {
            state = QStringLiteral("discharging");
        }
    } else if (!std::isnan(pdState)) {
        if (pdState == 2) {
            state = QStringLiteral("charging");
        } else if (pdState == 1) {
            state = QStringLiteral("discharging");
        }
    } else {
        const double batteryMa = firstValue(raw, {"bms_bmsStatus.amp", "bmsMaster.amp"});
        const double totalIn = firstValue(raw, {"pd.wattsInSum", "powInSumW"});
        const double totalOut = firstValue(raw, {"pd.wattsOutSum", "powOutSumW"});
        double invIn = firstValue(raw, {"pd.invInWatts", "inv.inputWatts", "powGetAcIn"});
        double invOut = firstValue(raw, {"pd.invOutWatts", "inv.outputWatts", "powGetAcLvOut"});
        if (std::isnan(invIn) || std::isnan(invOut)) {
            // No inverter figures: fall back to the device totals.
            if (std::isnan(invIn)) {
                invIn = totalIn;
            }
            if (std::isnan(invOut)) {
                invOut = totalOut;
            }
        }
        const double plug = firstValue(raw, {"bms_emsStatus.chgLinePlug", "ems.chgLinePlug"});
        const double emsChgState = firstValue(raw, {"bms_emsStatus.chgState", "ems.chgState"});

        if (!std::isnan(batteryMa) && batteryMa <= -500) {
            state = QStringLiteral("discharging");
        } else if (!std::isnan(batteryMa) && batteryMa >= 500) {
            state = QStringLiteral("charging");
        } else if (!std::isnan(totalIn) && !std::isnan(totalOut)) {
            // Totals include solar and car input as well as AC, unlike the
            // inverter pair.
            if (totalOut > totalIn + 5) {
                state = QStringLiteral("discharging");
            } else if (totalIn > totalOut + 5) {
                state = QStringLiteral("charging");
            } else if (!std::isnan(plug) && plug != 0 && !std::isnan(emsChgState)
                && (emsChgState == 1 || emsChgState == 2)) {
                state = QStringLiteral("charging");
            }
        } else if (!std::isnan(invIn) && !std::isnan(invOut)) {
            if (invOut > invIn + 5) {
                state = QStringLiteral("discharging");
            } else if (invIn > invOut + 5) {
                state = QStringLiteral("charging");
            } else if (!std::isnan(plug) && plug != 0 && !std::isnan(emsChgState)
                && (emsChgState == 1 || emsChgState == 2)) {
                state = QStringLiteral("charging");
            }
        }
    }
    d[QStringLiteral("state")] = state;

    d[QStringLiteral("error")] = QString();
    return d;
}

QVariantMap normalizeDevice(const QVariantMap &entry)
{
    QVariantMap d;
    d[QStringLiteral("sn")] = entry.value(QStringLiteral("sn")).toString();
    // deviceName is the user's nickname, and equals the serial when the device
    // was never renamed; the UI must not print it unmasked.
    const QString name = entry.value(QStringLiteral("deviceName")).toString();
    d[QStringLiteral("name")] = (name.isEmpty() || name == d[QStringLiteral("sn")].toString())
        ? entry.value(QStringLiteral("productName")).toString()
        : name;
    d[QStringLiteral("product")] = entry.value(QStringLiteral("productName")).toString();
    d[QStringLiteral("online")] = entry.value(QStringLiteral("online")).toInt() == 1;
    return d;
}

} // namespace EcoModel
