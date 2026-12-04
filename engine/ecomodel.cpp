/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecomodel.h"
#include "ecofamily.h"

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
    const EcoFamily::Id family = EcoFamily::detect(productName, raw);
    const EcoFamily::Profile profile = EcoFamily::profile(family);

    QVariantMap d;
    d[QStringLiteral("online")] = online;
    d[QStringLiteral("sn")] = sn;
    d[QStringLiteral("deviceName")] = deviceName;
    d[QStringLiteral("productType")] = productType;
    d[QStringLiteral("model")] = model;
    d[QStringLiteral("family")] = EcoFamily::name(family);
    d[QStringLiteral("familySource")] = EcoFamily::provenance(productName, raw);
    d[QStringLiteral("ports")] = EcoFamily::ports(family);
    d[QStringLiteral("lastSeen")] = QDateTime::currentMSecsSinceEpoch();

    // Battery. f32 variants carry the decimal the LCD shows; integer soc is the
    // headline number.
    const double socExact = pick(raw, {
        "bms_bmsStatus.f32ShowSoc", "bmsMaster.f32ShowSoc",
        "bms_batt_soc", "cmsBattSoc", "cms_batt_soc", "ems.f32LcdShowSoc"}, 1.0, -1);
    const double soc = pick(raw, {
        "bms_bmsStatus.soc", "bmsMaster.soc",
        "bms_batt_soc", "cmsBattSoc", "cms_batt_soc", "inv.soc",
        "hs_yj751_pd_appshow_addr.soc",
        "bms_emsStatus.lcdShowSoc", "ems.lcdShowSoc", "pd.soc"}, 1.0, -1);
    d[QStringLiteral("soc")] = soc >= 0 ? int(qRound(soc)) : -1;
    d[QStringLiteral("socExact")] = socExact;

    d[QStringLiteral("soh")] = int(qRound(pick(raw, {
        "bms_bmsStatus.soh", "bmsMaster.soh",
        "bms_batt_soh", "cmsBattSoh", "cms_batt_soh", "bms_bmsInfo.soh"}, 1.0, -1)));
    d[QStringLiteral("cycles")] = int(qRound(pick(raw, {
        "bms_bmsStatus.cycles", "bmsMaster.cycles",
        "bmsCycles", "inv.cycles", "bms_bmsInfo.bsmCycles"}, 1.0, -1)));

    // Capacity: mAh × V → Wh. Families disagree on the battery-voltage unit, so
    // bms_bmsStatus.vol uses the profile factor and the flat keys are volts.
    double volV = pick(raw, {"bms_bmsStatus.vol"}, profile.batteryVolFactor, -1);
    if (volV < 0) {
        volV = pick(raw, {"bmsMaster.vol"}, 0.001, -1);
    }
    if (volV < 0) {
        volV = pick(raw, {"bms_batt_vol", "cms_batt_vol", "bmsBattVol"}, 1.0, -1);
    }
    if (volV < 0) {
        volV = pick(raw, {"ems.paraVolMax"}, 0.001, -1);
    }
    const double remainMah = pick(raw, {
        "bms_bmsStatus.remainCap", "bmsMaster.remainCap",
        "bms_remain_cap", "bmsRemainCapMah"}, 1.0, -1);
    const double fullMah = pick(raw, {
        "bms_bmsStatus.fullCap", "bmsMaster.fullCap",
        "bms_full_cap", "bmsFullCapMah", "bmsDesignCap"}, 1.0, -1);
    // Derived energy is mAh × V ÷ 1000, so a wrong battery-voltage factor is a
    // 1000× error, and requirement 8 says an unverified family must degrade to
    // `—` rather than to a wrong number. A fully expanded DELTA Pro Ultra system
    // is documented at 102.4 kWh, which is the largest legitimate reading, so a
    // product outside [0, 120 kWh] is a unit mismatch and is reported as
    // unmeasured. Presence decides, not the value: a reported 0 stays 0.
    constexpr double kMaxEnergyWh = 120000.0;
    const double energyWhRaw = (volV > 0 && remainMah >= 0) ? remainMah * volV / 1000.0 : -1;
    const double capacityWhRaw = (volV > 0 && fullMah >= 0) ? fullMah * volV / 1000.0 : -1;
    d[QStringLiteral("energyWh")] =
        (energyWhRaw >= 0 && energyWhRaw <= kMaxEnergyWh) ? qRound(energyWhRaw) : -1;
    d[QStringLiteral("capacityWh")] =
        (capacityWhRaw >= 0 && capacityWhRaw <= kMaxEnergyWh) ? qRound(capacityWhRaw) : -1;

    // Time, minutes as reported by the EMS.
    d[QStringLiteral("timeToFullMin")] = int(qRound(pick(raw, {
        "bms_emsStatus.chgRemainTime", "ems.chgRemainTime", "cmsChgRemTime",
        "bms_chg_rem_time", "cms_chg_rem_time", "bmsChgRemTime"}, 1.0, -1)));
    d[QStringLiteral("timeToEmptyMin")] = int(qRound(pick(raw, {
        "bms_emsStatus.dsgRemainTime", "ems.dsgRemainTime", "cmsDsgRemTime",
        "bms_dsg_rem_time", "cms_dsg_rem_time", "bmsDsgRemTime"}, 1.0, -1)));

    // Power. Device totals and flat pow* channels are raw watts. DELTA Pro
    // Ultra keeps its totals inside the hs_yj751_pd_appshow_addr block.
    d[QStringLiteral("inW")] = qRound(pick(raw, {
        "pd.wattsInSum", "powInSumW", "pow_in_sum_w",
        "hs_yj751_pd_appshow_addr.wattsInSum"}, 1.0, -1));
    d[QStringLiteral("outW")] = qRound(pick(raw, {
        "pd.wattsOutSum", "powOutSumW", "pow_out_sum_w",
        "hs_yj751_pd_appshow_addr.wattsOutSum"}, 1.0, -1));
    d[QStringLiteral("acInW")] = qRound(pick(raw, {
        "pd.invInWatts", "inv.inputWatts", "powGetAcIn", "pow_get_ac_in",
        "hs_yj751_pd_appshow_addr.inAcC20Pwr"}, 1.0, -1));

    // AC output: the flat families report a total; the DELTA Pro Ultra splits
    // its AC output across six branch ports, and a split-phase DELTA Pro 3 /
    // DELTA 3 Max Plus reports its LV and HV outputs separately. Branch keys
    // are summed, never first-matched: picking one of two halves would show
    // roughly half the real 240 V output.
    double acOutW = pick(raw, {
        "pd.invOutWatts", "inv.outputWatts",
        "powGetAc", "pow_get_ac", "pow_get_ac_out"}, 1.0, -1);
    if (acOutW < 0) {
        double splitSum = 0;
        bool anySplit = false;
        for (const char *key : {"powGetAcLvOut", "powGetAcHvOut",
                                "pow_get_ac_lv_out", "pow_get_ac_hv_out"}) {
            const double v = firstValue(raw, {key});
            if (!std::isnan(v)) {
                splitSum += v;
                anySplit = true;
            }
        }
        if (anySplit) {
            acOutW = splitSum;
        }
    }
    if (acOutW < 0) {
        double branchSum = 0;
        bool anyBranch = false;
        for (const char *key : {"hs_yj751_pd_appshow_addr.outAcL11Pwr",
                                "hs_yj751_pd_appshow_addr.outAcL12Pwr",
                                "hs_yj751_pd_appshow_addr.outAcL21Pwr",
                                "hs_yj751_pd_appshow_addr.outAcL22Pwr",
                                "hs_yj751_pd_appshow_addr.outAcL14Pwr",
                                "hs_yj751_pd_appshow_addr.outAcTtPwr"}) {
            const double v = firstValue(raw, {key});
            if (!std::isnan(v)) {
                branchSum += v;
                anyBranch = true;
            }
        }
        if (anyBranch) {
            acOutW = branchSum;
        }
    }
    d[QStringLiteral("acOutW")] = qRound(acOutW);

    // Solar: legacy families report one or two MPPT inputs; the flat families
    // report powGetPv/powGetPv2 or powGetPvH/powGetPvL; DELTA Pro Ultra reports
    // an HV/LV pair; RIVER Max/Pro/Mini report a DC voltage × current pair.
    // Only mppt.inWatts carries a family-dependent factor.
    const double mppt1 = pick(raw, {"mppt.inWatts"}, profile.solarFactor, -1);
    const double mppt2 = pick(raw, {"mppt.pv2InWatts"}, profile.solarFactor, -1);
    const double pvH = pick(raw, {"powGetPvH"}, 1.0, -1);
    const double pvL = pick(raw, {"powGetPvL"}, 1.0, -1);
    const double pv = pick(raw, {"powGetPv", "pow_get_pv"}, 1.0, -1);
    const double pv2 = pick(raw, {"powGetPv2", "pow_get_pv2"}, 1.0, -1);
    const double hv = pick(raw, {"hs_yj751_pd_appshow_addr.inHvMpptPwr"}, 1.0, -1);
    const double lv = pick(raw, {"hs_yj751_pd_appshow_addr.inLvMpptPwr"}, 1.0, -1);

    const double dcInVolRaw = firstValue(raw, {"inv.dcInVol"});
    const double dcInAmpRaw = firstValue(raw, {"inv.dcInAmp"});
    // A reported 0 V / 0 A pair is a real reading of "no solar attached", so
    // presence decides, not the value: -1 only when a key is absent.
    const double dcInSolar = (!std::isnan(dcInVolRaw) && !std::isnan(dcInAmpRaw))
        ? (dcInVolRaw * 0.001) * (dcInAmpRaw * 0.001)
        : -1;

    const double mpptSum = (mppt1 < 0 ? 0.0 : mppt1) + (mppt2 < 0 ? 0.0 : mppt2);
    const double pvSum = (pvH < 0 ? 0.0 : pvH) + (pvL < 0 ? 0.0 : pvL)
        + (pv < 0 ? 0.0 : pv) + (pv2 < 0 ? 0.0 : pv2)
        + (hv < 0 ? 0.0 : hv) + (lv < 0 ? 0.0 : lv);
    const bool hasPv = pvH >= 0 || pvL >= 0 || pv >= 0 || pv2 >= 0 || hv >= 0 || lv >= 0;
    d[QStringLiteral("solarW")] = (mppt1 >= 0 || mppt2 >= 0)
        ? qRound(mpptSum)
        : (hasPv ? qRound(pvSum) : (dcInSolar >= 0 ? qRound(dcInSolar) : -1));

    // Car / 12 V DC output. pd.carWatts is the only family-dependent one.
    double carW = pick(raw, {"pd.carWatts"}, profile.carFactor, -1);
    if (carW < 0) {
        carW = pick(raw, {"mppt.carOutWatts", "mppt.dcdc12vWatts"}, profile.dcOutFactor, -1);
    }
    if (carW < 0) {
        carW = pick(raw, {"powGet12v", "powGet24v", "pow_get_12v"}, 1.0, -1);
    }
    if (carW < 0) {
        // `hs_yj751_pd_appshow_addr.outAdsPwr` is watts (DELTA Pro Ultra);
        // legacy `mppt.outWatts` is deciwatts, so the two need separate factors.
        carW = pick(raw, {"hs_yj751_pd_appshow_addr.outAdsPwr"}, 1.0, -1);
    }
    if (carW < 0) {
        carW = pick(raw, {"mppt.outWatts"}, profile.dcOutFactor, -1);
    }
    d[QStringLiteral("carW")] = qRound(carW);

    d[QStringLiteral("typec1W")] = qRound(pick(raw, {
        "pd.typec1Watts", "pd.typecWatts", "powGetTypec1", "pow_get_typec1",
        "hs_yj751_pd_appshow_addr.outTypec1Pwr"}, 1.0, -1));
    d[QStringLiteral("typec2W")] = qRound(pick(raw, {
        "pd.typec2Watts", "powGetTypec2", "pow_get_typec2",
        "hs_yj751_pd_appshow_addr.outTypec2Pwr"}, 1.0, -1));
    d[QStringLiteral("typec3W")] = qRound(pick(raw, {
        "powGetTypec3", "pow_get_typec3"}, 1.0, -1));
    d[QStringLiteral("usb1W")] = qRound(pick(raw, {
        "pd.usb1Watts", "pd.qcUsb1Watts", "powGetQcusb1", "pow_get_qcusb1",
        "hs_yj751_pd_appshow_addr.outUsb1Pwr"}, 1.0, -1));
    d[QStringLiteral("usb2W")] = qRound(pick(raw, {
        "pd.usb2Watts", "pd.qcUsb2Watts", "powGetQcusb2", "pow_get_qcusb2",
        "hs_yj751_pd_appshow_addr.outUsb2Pwr"}, 1.0, -1));
    d[QStringLiteral("usb3W")] = qRound(pick(raw, {
        "pd.usb3Watts", "powGetQcusb3", "pow_get_qcusb3"}, 1.0, -1));
    d[QStringLiteral("wirelessW")] = qRound(pick(raw, {
        "pd.wirelessWatts", "pd.wireWatts"}, 1.0, -1));
    d[QStringLiteral("xt150W1")] = qRound(pick(raw, {"pd.XT150Watts1"}, 1.0, -1));
    d[QStringLiteral("xt150W2")] = qRound(pick(raw, {"pd.XT150Watts2"}, 1.0, -1));

    // Grid. The legacy inverter block is millivolts/milliamps; the flat
    // families report volts directly.
    double acVol = pick(raw, {"inv.acInVol", "inv.invOutVol"}, 0.001, 0);
    if (acVol <= 0) {
        acVol = pick(raw, {"plug_in_info_ac_in_vol", "plug_in_info_ac_out_vol",
                           "hs_yj751_pd_backend_addr.inAcC20Vol"}, 1.0, 0);
    }
    double acAmp = pick(raw, {"inv.acInAmp", "inv.invOutAmp"}, 0.001, 0);
    if (acAmp <= 0) {
        acAmp = pick(raw, {"plug_in_info_ac_in_amp",
                           "hs_yj751_pd_backend_addr.inAcC20Amp"}, 1.0, 0);
    }
    d[QStringLiteral("acVol")] = acVol;
    d[QStringLiteral("acAmp")] = acAmp;
    d[QStringLiteral("acFreq")] = pick(raw, {
        "inv.acInFreq", "inv.invOutFreq", "ac_out_freq", "plugInInfoAcInFeq"}, 1.0, 0);

    // Health.
    double minCellV = pick(raw, {
        "bms_bmsStatus.minCellVol", "bmsMaster.minCellVol",
        "bms_min_cell_vol", "min_cell_vol"}, 0.001, -1);
    if (minCellV < 0) {
        minCellV = pick(raw, {"bmsMinCellVol"}, 1.0, -1);
    }
    double maxCellV = pick(raw, {
        "bms_bmsStatus.maxCellVol", "bmsMaster.maxCellVol",
        "bms_max_cell_vol", "max_cell_vol"}, 0.001, -1);
    if (maxCellV < 0) {
        maxCellV = pick(raw, {"bmsMaxCellVol"}, 1.0, -1);
    }
    d[QStringLiteral("minCellV")] = minCellV;
    d[QStringLiteral("maxCellV")] = maxCellV;
    d[QStringLiteral("maxVolDiffV")] = pick(raw, {
        "bms_bmsStatus.maxVolDiff", "bmsMaster.maxVolDiff", "max_vol_diff"}, 0.001, -1);
    d[QStringLiteral("minCellT")] = pick(raw, {
        "bms_bmsStatus.minCellTemp", "bmsMaster.minCellTemp",
        "bms_min_cell_temp", "bmsMinCellTemp"}, 1.0, -1);
    d[QStringLiteral("maxCellT")] = pick(raw, {
        "bms_bmsStatus.maxCellTemp", "bmsMaster.maxCellTemp",
        "bms_max_cell_temp", "bmsMaxCellTemp"}, 1.0, -1);
    d[QStringLiteral("bmsT")] = pick(raw, {
        "bms_bmsStatus.temp", "bmsMaster.temp", "temp_pcs_dc"}, 1.0, -1);
    d[QStringLiteral("mosT")] = pick(raw, {
        "bms_bmsStatus.maxMosTemp", "bmsMaster.maxMosTemp",
        "bms_max_mos_temp", "bmsMaxMosTemp"}, 1.0, -1);
    d[QStringLiteral("mpptT")] = pick(raw, {
        "mppt.mpptTemp", "temp_pcs_ac"}, 1.0, -1);

    // Settings readback.
    d[QStringLiteral("maxChgSoc")] = int(qRound(pick(raw, {
        "bms_emsStatus.maxChargeSoc", "ems.maxChargeSoc",
        "cmsMaxChgSoc", "cms_max_chg_soc"}, 1.0, -1)));
    d[QStringLiteral("minDsgSoc")] = int(qRound(pick(raw, {
        "bms_emsStatus.minDsgSoc", "ems.minDsgSoc",
        "cmsMinDsgSoc", "cms_min_dsg_soc"}, 1.0, -1)));
    d[QStringLiteral("acOn")] = pick(raw, {"inv.cfgAcEnabled"}, 1.0, 0) > 0;
    d[QStringLiteral("xboost")] = pick(raw, {"inv.cfgAcXboost"}, 1.0, 0) > 0;
    d[QStringLiteral("standbyMin")] = int(qRound(pick(raw, {
        "inv.standbyMins", "inv.standbyMin", "pd.standbyMin", "devStandbyTime"}, 1.0, -1)));

    // Accumulated energy. Unreported totals are -1, so the lifetime row reads
    // `—` instead of `0.0 kWh`.
    d[QStringLiteral("chgWh")] = qRound(pick(raw, {
        "bms_bmsInfo.accuChgEnergy"}, 1.0, -1));
    d[QStringLiteral("dsgWh")] = qRound(pick(raw, {
        "bms_bmsInfo.accuDsgEnergy"}, 1.0, -1));

    // State: charging / discharging / idle.
    //
    // DELTA Pro 3 / DELTA 3 / RIVER 3 / DELTA Pro Ultra report a direction
    // field (camelCase cmsChgDsgState or snake_case cms_chg_dsg_state /
    // bms_chg_dsg_state); DELTA 2 / DELTA 2 Max / DELTA Max report
    // pd.chgDsgState. Both encodings are 0 = idle, 1 = discharging,
    // 2 = charging. The flat field wins when both are present.
    //
    // bms_emsStatus/ems.chgState is the charge stage (CC/CV/UPS), not a
    // direction: on a full pack it can read CC while the cable is plugged and
    // no current flows, so it is only used as a last resort together with
    // chgLinePlug. When no direction field exists, the physical truth decides:
    //
    //   1. the battery current (mA, negative = discharging),
    //   2. the device power totals (all inputs vs all outputs),
    //   3. the inverter pair (pd.invInWatts/pd.invOutWatts, then inv.*).
    const double cmsState = firstValue(raw, {
        "cmsChgDsgState", "cms_chg_dsg_state", "bms_chg_dsg_state", "bmsChgDsgState"});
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
        double flatAmp = firstValue(raw, {"cms_batt_amp"});
        if (!std::isnan(flatAmp)) {
            flatAmp *= 1000.0; // cms_batt_amp is amperes
        }
        const double currentMa = std::isnan(batteryMa) ? flatAmp : batteryMa;
        const double totalIn = firstValue(raw, {
            "pd.wattsInSum", "powInSumW", "pow_in_sum_w",
            "hs_yj751_pd_appshow_addr.wattsInSum"});
        const double totalOut = firstValue(raw, {
            "pd.wattsOutSum", "powOutSumW", "pow_out_sum_w",
            "hs_yj751_pd_appshow_addr.wattsOutSum"});
        double invIn = firstValue(raw, {
            "pd.invInWatts", "inv.inputWatts", "powGetAcIn", "pow_get_ac_in",
            "hs_yj751_pd_appshow_addr.inAcC20Pwr"});
        double invOut = firstValue(raw, {
            "pd.invOutWatts", "inv.outputWatts", "powGetAc", "powGetAcLvOut",
            "pow_get_ac", "pow_get_ac_lv_out"});
        if (std::isnan(invIn) || std::isnan(invOut)) {
            // No inverter figures: fall back to the device totals.
            if (std::isnan(invIn)) {
                invIn = totalIn;
            }
            if (std::isnan(invOut)) {
                invOut = totalOut;
            }
        }
        const double plug = firstValue(raw, {
            "bms_emsStatus.chgLinePlug", "ems.chgLinePlug"});
        const double emsChgState = firstValue(raw, {
            "bms_emsStatus.chgState", "ems.chgState"});

        if (!std::isnan(currentMa) && currentMa <= -500) {
            state = QStringLiteral("discharging");
        } else if (!std::isnan(currentMa) && currentMa >= 500) {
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

    // Extra packs. bms_kitInfo.watts is the public-API array; the legacy and
    // flat families expose one dotted block per pack instead.
    QVariantList packs;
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

    if (packs.isEmpty()) {
        const auto number = [&raw](const QString &key) -> double {
            bool ok = false;
            const double value = raw.value(key).toDouble(&ok);
            return ok ? value : std::nan("1");
        };
        const auto addPack = [&](const QString &socKey,
                                 const QString &wattsKey,
                                 const QString &snKey) {
            const double soc = number(socKey);
            if (std::isnan(soc)) {
                return;
            }
            QVariantMap pack;
            pack[QStringLiteral("soc")] = int(qRound(soc));
            const double watts = number(wattsKey);
            pack[QStringLiteral("watts")] = std::isnan(watts) ? -1 : int(qRound(watts));
            pack[QStringLiteral("sn")] = snKey.isEmpty()
                ? QString()
                : raw.value(snKey).toString();
            pack[QStringLiteral("state")] = -1;
            packs.append(pack);
        };

        // DELTA 3 1500 single slave.
        addPack(QStringLiteral("bms_slave.soc"),
                QStringLiteral("bms_slave.outputWatts"), QString());

        // DELTA 2 Max / DELTA Max / DELTA Pro / RIVER Max / RIVER Pro.
        for (int i = 1; i <= 2; ++i) {
            const QString master = QStringLiteral("bmsSlave%1.").arg(i);
            addPack(master + QStringLiteral("soc"),
                    master + QStringLiteral("outputWatts"), QString());
            const QString max = QStringLiteral("bms_slave_bmsSlaveStatus_%1.").arg(i);
            addPack(max + QStringLiteral("soc"),
                    max + QStringLiteral("outputWatts"), QString());
        }

        // DELTA Pro Ultra per-slot summary.
        for (int i = 0; i < 5; ++i) {
            const QString base = QStringLiteral("hs_yj751_pd_bp_addr.bpInfo.%1.").arg(i);
            const double soc = number(base + QStringLiteral("bpSoc"));
            if (std::isnan(soc)) {
                continue;
            }
            QVariantMap pack;
            pack[QStringLiteral("soc")] = int(qRound(soc));
            const double watts = number(base + QStringLiteral("bpPwr"));
            pack[QStringLiteral("watts")] = std::isnan(watts) ? -1 : int(qRound(watts));
            pack[QStringLiteral("sn")] = QString();
            pack[QStringLiteral("state")] = -1;
            packs.append(pack);
        }
    }

    d[QStringLiteral("packs")] = packs;
    int packCount = packs.size();
    if (packCount == 0) {
        packCount = int(pick(raw, {"bms_kitInfo.kitNum"}, 1.0, 0));
    }
    if (packCount == 0) {
        const double bpNum = raw.value(
            QLatin1String("hs_yj751_pd_appshow_addr.bpNum")).toDouble();
        if (bpNum > 0) {
            packCount = int(qRound(bpNum));
        }
    }
    d[QStringLiteral("packCount")] = packCount;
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
