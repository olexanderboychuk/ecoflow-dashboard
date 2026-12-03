/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecomodel.h"

#include <QtTest>
#include <QJsonArray>
#include <QJsonObject>

namespace {

// DELTA 2 Max key set, in the API's string-valued shape (the key names are the
// ones a live quota/all reply carries).
QVariantMap delta2Max()
{
    QVariantMap raw;
    raw.insert(QStringLiteral("bms_bmsStatus.soc"), QStringLiteral("78"));
    raw.insert(QStringLiteral("bms_bmsStatus.f32ShowSoc"), QStringLiteral("78.3"));
    raw.insert(QStringLiteral("bms_bmsStatus.vol"), QStringLiteral("51230"));
    raw.insert(QStringLiteral("bms_bmsStatus.remainCap"), QStringLiteral("798000"));
    raw.insert(QStringLiteral("bms_bmsStatus.fullCap"), QStringLiteral("1024000"));
    raw.insert(QStringLiteral("bms_bmsStatus.soh"), QStringLiteral("98"));
    raw.insert(QStringLiteral("bms_bmsStatus.cycles"), QStringLiteral("214"));
    raw.insert(QStringLiteral("bms_bmsStatus.maxVolDiff"), QStringLiteral("35"));
    raw.insert(QStringLiteral("bms_bmsStatus.minCellVol"), QStringLiteral("3320"));
    raw.insert(QStringLiteral("bms_bmsStatus.maxCellVol"), QStringLiteral("3355"));
    raw.insert(QStringLiteral("bms_bmsStatus.minCellTemp"), QStringLiteral("25"));
    raw.insert(QStringLiteral("bms_bmsStatus.maxCellTemp"), QStringLiteral("32"));
    raw.insert(QStringLiteral("bms_bmsStatus.temp"), QStringLiteral("28"));
    raw.insert(QStringLiteral("bms_bmsStatus.maxMosTemp"), QStringLiteral("34"));
    raw.insert(QStringLiteral("bms_emsStatus.chgState"), QStringLiteral("2"));
    raw.insert(QStringLiteral("bms_emsStatus.chgRemainTime"), QStringLiteral("46"));
    raw.insert(QStringLiteral("bms_emsStatus.dsgRemainTime"), QStringLiteral("0"));
    raw.insert(QStringLiteral("bms_emsStatus.maxChargeSoc"), QStringLiteral("90"));
    raw.insert(QStringLiteral("bms_emsStatus.minDsgSoc"), QStringLiteral("20"));
    raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("612"));
    raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("240"));
    raw.insert(QStringLiteral("pd.chgDsgState"), QStringLiteral("2"));
    raw.insert(QStringLiteral("pd.carWatts"), QStringLiteral("120"));
    raw.insert(QStringLiteral("pd.typec1Watts"), QStringLiteral("65"));
    raw.insert(QStringLiteral("pd.usb1Watts"), QStringLiteral("5"));
    raw.insert(QStringLiteral("pd.XT150Watts1"), QStringLiteral("96"));
    raw.insert(QStringLiteral("inv.inputWatts"), QStringLiteral("612"));
    raw.insert(QStringLiteral("inv.outputWatts"), QStringLiteral("240"));
    raw.insert(QStringLiteral("inv.acInVol"), QStringLiteral("229800"));
    raw.insert(QStringLiteral("inv.acInAmp"), QStringLiteral("2660"));
    raw.insert(QStringLiteral("inv.acInFreq"), QStringLiteral("50"));
    raw.insert(QStringLiteral("inv.cfgAcEnabled"), QStringLiteral("1"));
    raw.insert(QStringLiteral("inv.cfgAcXboost"), QStringLiteral("1"));
    raw.insert(QStringLiteral("inv.standbyMins"), QStringLiteral("720"));
    raw.insert(QStringLiteral("mppt.inWatts"), QStringLiteral("512"));
    raw.insert(QStringLiteral("mppt.pv2InWatts"), QStringLiteral("100"));
    raw.insert(QStringLiteral("mppt.mpptTemp"), QStringLiteral("38"));
    raw.insert(QStringLiteral("bms_bmsInfo.accuChgEnergy"), QStringLiteral("120000"));
    raw.insert(QStringLiteral("bms_bmsInfo.accuDsgEnergy"), QStringLiteral("98000"));

    QJsonArray packs;
    QJsonObject first;
    first.insert(QStringLiteral("appState"), 1);
    first.insert(QStringLiteral("curPower"), 96);
    first.insert(QStringLiteral("soc"), 78);
    first.insert(QStringLiteral("sn"), QStringLiteral("R351ZEB5PGC90303"));
    QJsonObject second;
    second.insert(QStringLiteral("appState"), 1);
    second.insert(QStringLiteral("curPower"), 24);
    second.insert(QStringLiteral("soc"), 81);
    second.insert(QStringLiteral("sn"), QStringLiteral("EXPAND0001"));
    packs.append(first);
    packs.append(second);
    raw.insert(QStringLiteral("bms_kitInfo.watts"), packs);
    raw.insert(QStringLiteral("bms_kitInfo.kitNum"), QStringLiteral("2"));
    return raw;
}

} // namespace

class ModelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void delta2MaxScaling()
    {
        const QVariantMap d = EcoModel::normalize(delta2Max(), QStringLiteral("R351ZEB5PGC90303"), QString(), 81, 1, true);

        QCOMPARE(d[QStringLiteral("soc")].toInt(), 78);
        QCOMPARE(d[QStringLiteral("socExact")].toDouble(), 78.3);
        QCOMPARE(d[QStringLiteral("soh")].toInt(), 98);
        QCOMPARE(d[QStringLiteral("cycles")].toInt(), 214);
        // mAh × V ÷ 1000
        QCOMPARE(d[QStringLiteral("energyWh")].toInt(), 40882);
        QCOMPARE(d[QStringLiteral("capacityWh")].toInt(), 52460);
        QCOMPARE(d[QStringLiteral("timeToFullMin")].toInt(), 46);
        QCOMPARE(d[QStringLiteral("timeToEmptyMin")].toInt(), 0);

        QCOMPARE(d[QStringLiteral("inW")].toInt(), 612);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 240);
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 612); // mppt + pv2
        QCOMPARE(d[QStringLiteral("acInW")].toInt(), 612);
        QCOMPARE(d[QStringLiteral("acOutW")].toInt(), 240);
        QCOMPARE(d[QStringLiteral("carW")].toInt(), 12); // ×0.1
        QCOMPARE(d[QStringLiteral("typec1W")].toInt(), 65);
        QCOMPARE(d[QStringLiteral("xt150W1")].toInt(), 96);

        QCOMPARE(d[QStringLiteral("acVol")].toDouble(), 229.8);
        QCOMPARE(d[QStringLiteral("acAmp")].toDouble(), 2.66);
        QCOMPARE(d[QStringLiteral("acFreq")].toDouble(), 50.0);

        QCOMPARE(d[QStringLiteral("maxVolDiffV")].toDouble(), 0.035);
        QCOMPARE(d[QStringLiteral("minCellV")].toDouble(), 3.320);
        QCOMPARE(d[QStringLiteral("maxCellV")].toDouble(), 3.355);
        QCOMPARE(d[QStringLiteral("minCellT")].toDouble(), 25.0);
        QCOMPARE(d[QStringLiteral("maxCellT")].toDouble(), 32.0);
        QCOMPARE(d[QStringLiteral("bmsT")].toDouble(), 28.0);
        QCOMPARE(d[QStringLiteral("mosT")].toDouble(), 34.0);
        QCOMPARE(d[QStringLiteral("mpptT")].toDouble(), 38.0);

        QCOMPARE(d[QStringLiteral("state")].toString(), QStringLiteral("charging"));
        QCOMPARE(d[QStringLiteral("acOn")].toBool(), true);
        QCOMPARE(d[QStringLiteral("xboost")].toBool(), true);
        QCOMPARE(d[QStringLiteral("standbyMin")].toInt(), 720);
        QCOMPARE(d[QStringLiteral("maxChgSoc")].toInt(), 90);
        QCOMPARE(d[QStringLiteral("minDsgSoc")].toInt(), 20);
        QCOMPARE(d[QStringLiteral("chgWh")].toInt(), 120000);
        QCOMPARE(d[QStringLiteral("dsgWh")].toInt(), 98000);
    }

    // Without the device's direction field, the battery current decides:
    // negative = out of the pack, positive = into it.
    void chargeStateFromBatteryCurrent()
    {
        QVariantMap raw = delta2Max();
        raw.remove(QStringLiteral("pd.chgDsgState"));
        raw.insert(QStringLiteral("bms_bmsStatus.amp"), QStringLiteral("-4953"));
        raw.insert(QStringLiteral("inv.inputWatts"), QStringLiteral("0"));
        raw.insert(QStringLiteral("inv.outputWatts"), QStringLiteral("217"));
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("discharging"));

        raw.insert(QStringLiteral("bms_bmsStatus.amp"), QStringLiteral("4953"));
        raw.insert(QStringLiteral("inv.inputWatts"), QStringLiteral("217"));
        raw.insert(QStringLiteral("inv.outputWatts"), QStringLiteral("0"));
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("charging"));
    }

    // Live DELTA 2 Max snapshot with the charging cable out: 217 W out, no
    // input, 4.953 A out of the pack, and pd.chgDsgState = 1 (discharging).
    void liveDelta2MaxDischarging()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("pd.chgDsgState"), QStringLiteral("1"));
        raw.insert(QStringLiteral("bms_emsStatus.chgState"), QStringLiteral("1"));
        raw.insert(QStringLiteral("bms_emsStatus.sysChgDsgState"), QStringLiteral("0"));
        raw.insert(QStringLiteral("bms_emsStatus.chgLinePlug"), QStringLiteral("0"));
        raw.insert(QStringLiteral("bms_bmsStatus.amp"), QStringLiteral("-4953"));
        raw.insert(QStringLiteral("bms_bmsStatus.soc"), QStringLiteral("93"));
        raw.insert(QStringLiteral("inv.inputWatts"), QStringLiteral("0"));
        raw.insert(QStringLiteral("inv.outputWatts"), QStringLiteral("217"));
        raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("0"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("217"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true);
        QCOMPARE(d[QStringLiteral("state")].toString(), QStringLiteral("discharging"));
        QCOMPARE(d[QStringLiteral("inW")].toInt(), 0);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 217);
    }

    // A plugged pack that is still in a charge stage (CC/CV) shows "Charging",
    // which is what the device screen shows while it only passes power through.
    void chargeStateFromPluggedChargeStage()
    {
        QVariantMap raw = delta2Max();
        raw.remove(QStringLiteral("pd.chgDsgState"));
        raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("224"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("224"));
        raw.insert(QStringLiteral("inv.inputWatts"), QStringLiteral("224"));
        raw.insert(QStringLiteral("inv.outputWatts"), QStringLiteral("224"));
        raw.insert(QStringLiteral("bms_emsStatus.chgState"), QStringLiteral("2")); // CV
        raw.insert(QStringLiteral("bms_emsStatus.chgLinePlug"), QStringLiteral("34"));
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("charging"));

        raw.insert(QStringLiteral("bms_emsStatus.chgLinePlug"), QStringLiteral("0")); // cable out
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("idle"));
    }

    // DELTA Pro 3 / DELTA 3 report cmsChgDsgState: 0 idle, 1 discharge,
    // 2 charge. It takes priority when both families' fields are present.
    void chargeStateFromCms()
    {
        QVariantMap raw;

        const QStringList values = {QStringLiteral("0"), QStringLiteral("1"), QStringLiteral("2")};
        const QStringList expected = {QStringLiteral("idle"), QStringLiteral("discharging"), QStringLiteral("charging")};
        for (int i = 0; i < values.size(); ++i) {
            raw.insert(QStringLiteral("cmsChgDsgState"), values.at(i));
            const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true);
            QCOMPARE(d[QStringLiteral("state")].toString(), expected.at(i));
        }
    }

    // DELTA 2 / DELTA 2 Max report pd.chgDsgState with the same encoding as
    // cmsChgDsgState: 0 idle, 1 discharging, 2 charging.
    void chargeStateFromPdDirection()
    {
        QVariantMap raw = delta2Max();
        raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("0"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("0"));

        const QStringList values = {QStringLiteral("0"), QStringLiteral("1"), QStringLiteral("2")};
        const QStringList expected = {QStringLiteral("idle"), QStringLiteral("discharging"), QStringLiteral("charging")};
        for (int i = 0; i < values.size(); ++i) {
            raw.insert(QStringLiteral("pd.chgDsgState"), values.at(i));
            QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                     expected.at(i));
        }
    }

    // Live DELTA 2 Max snapshot with the AC cable plugged and the pack full:
    // pd.chgDsgState = 2 (charging), 2201 W in through pd.invInWatts, 222 W out.
    // inv.inputWatts reports 0 and inv.outputWatts 226, which must not flip the
    // verdict to discharging.
    void liveDelta2MaxCharging()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bms_bmsStatus.soc"), QStringLiteral("100"));
        raw.insert(QStringLiteral("bms_bmsStatus.amp"), QStringLiteral("23"));
        raw.insert(QStringLiteral("bms_emsStatus.chgState"), QStringLiteral("1")); // CC
        raw.insert(QStringLiteral("bms_emsStatus.chgLinePlug"), QStringLiteral("0"));
        raw.insert(QStringLiteral("pd.chgDsgState"), QStringLiteral("2"));
        raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("2201"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("222"));
        raw.insert(QStringLiteral("pd.invInWatts"), QStringLiteral("2201"));
        raw.insert(QStringLiteral("pd.invOutWatts"), QStringLiteral("222"));
        raw.insert(QStringLiteral("inv.inputWatts"), QStringLiteral("0"));
        raw.insert(QStringLiteral("inv.outputWatts"), QStringLiteral("226"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true);
        QCOMPARE(d[QStringLiteral("state")].toString(), QStringLiteral("charging"));
        QCOMPARE(d[QStringLiteral("acInW")].toInt(), 2201);
        QCOMPARE(d[QStringLiteral("acOutW")].toInt(), 222);
    }

    // No direction field and no current: infer from the device power balance.
    void chargeStateFromPowerBalance()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("500"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("100"));
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("charging"));

        raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("100"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("500"));
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("discharging"));

        raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("240"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("240"));
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("idle"));
    }

    // bms_emsStatus.chgState is a CC/CV stage on the DELTA 2/Pro family, not a
    // direction: on its own it must never read as "discharging" nor as
    // "charging" while the cable is out.
    void chargeStageIsNotDirection()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bms_emsStatus.chgState"), QStringLiteral("1")); // CC
        raw.insert(QStringLiteral("inv.inputWatts"), QStringLiteral("224"));
        raw.insert(QStringLiteral("inv.outputWatts"), QStringLiteral("224"));
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("idle"));

        raw.insert(QStringLiteral("bms_emsStatus.chgState"), QStringLiteral("2")); // CV
        QCOMPARE(EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true)[QStringLiteral("state")].toString(),
                 QStringLiteral("idle"));
    }

    void extraPacks()
    {
        const QVariantMap d = EcoModel::normalize(delta2Max(), QStringLiteral("R351ZEB5PGC90303"), QString(), 81, 1, true);
        const QVariantList packs = d[QStringLiteral("packs")].toList();
        QCOMPARE(packs.count(), 2);
        QCOMPARE(packs[0].toMap()[QStringLiteral("soc")].toInt(), 78);
        QCOMPARE(packs[0].toMap()[QStringLiteral("watts")].toInt(), 96);
        QCOMPARE(packs[1].toMap()[QStringLiteral("sn")].toString(), QStringLiteral("EXPAND0001"));
        QCOMPARE(d[QStringLiteral("packCount")].toInt(), 2);
    }

    // DELTA Pro family uses bmsMaster.* and ems.* leaf names.
    void deltaProAliases()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bmsMaster.soc"), QStringLiteral("55"));
        raw.insert(QStringLiteral("bmsMaster.soh"), QStringLiteral("96"));
        raw.insert(QStringLiteral("bmsMaster.vol"), QStringLiteral("48100"));
        raw.insert(QStringLiteral("bmsMaster.remainCap"), QStringLiteral("600000"));
        raw.insert(QStringLiteral("ems.chgRemainTime"), QStringLiteral("120"));
        raw.insert(QStringLiteral("ems.maxChargeSoc"), QStringLiteral("85"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("1500"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("PRO0000000001"), QString(), 46, 1, true);
        QCOMPARE(d[QStringLiteral("soc")].toInt(), 55);
        QCOMPARE(d[QStringLiteral("soh")].toInt(), 96);
        QCOMPARE(d[QStringLiteral("energyWh")].toInt(), 28860);
        QCOMPARE(d[QStringLiteral("timeToFullMin")].toInt(), 120);
        QCOMPARE(d[QStringLiteral("maxChgSoc")].toInt(), 85);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 1500);
    }

    // DELTA Pro 3 reports flat camelCase keys.
    void deltaPro3Aliases()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("cmsBattSoc"), QStringLiteral("66"));
        raw.insert(QStringLiteral("cmsBattSoh"), QStringLiteral("99"));
        raw.insert(QStringLiteral("cmsChgRemTime"), QStringLiteral("33"));
        raw.insert(QStringLiteral("powInSumW"), QStringLiteral("900"));
        raw.insert(QStringLiteral("powOutSumW"), QStringLiteral("300"));
        raw.insert(QStringLiteral("powGetPvH"), QStringLiteral("600"));
        raw.insert(QStringLiteral("powGetPvL"), QStringLiteral("200"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("MR510000000001"), QString(), 171, 1, true);
        QCOMPARE(d[QStringLiteral("soc")].toInt(), 66);
        QCOMPARE(d[QStringLiteral("soh")].toInt(), 99);
        QCOMPARE(d[QStringLiteral("timeToFullMin")].toInt(), 33);
        QCOMPARE(d[QStringLiteral("inW")].toInt(), 900);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 300);
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 800);
    }

    // Absent keys report -1, never a made-up 0.
    void missingKeysAreNegative()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("100"));
        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("X"), QString(), 0, 0, true);
        QCOMPARE(d[QStringLiteral("soc")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("soh")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("cycles")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("maxVolDiffV")].toDouble(), -1.0);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 100);
        // Watts and lifetime totals the device never reported must stay
        // unreported: the UI shows `—`, never a fabricated 0 W / 0.0 kWh.
        QCOMPARE(d[QStringLiteral("inW")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("acInW")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("acOutW")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("carW")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("typec1W")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("typec2W")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("usb1W")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("usb2W")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("wirelessW")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("xt150W1")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("xt150W2")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("chgWh")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("dsgWh")].toInt(), -1);
    }

    // deviceName equals the serial when a device was never renamed; printing it
    // unmasked leaks the serial, so the engine substitutes the product name.
    void deviceNaming()
    {
        QVariantMap entry;
        entry.insert(QStringLiteral("sn"), QStringLiteral("DCABZ1234567"));
        entry.insert(QStringLiteral("deviceName"), QStringLiteral("DCABZ1234567"));
        entry.insert(QStringLiteral("productName"), QStringLiteral("DELTA 2 Max"));
        entry.insert(QStringLiteral("online"), 1);
        const QVariantMap device = EcoModel::normalizeDevice(entry);
        QCOMPARE(device[QStringLiteral("name")].toString(), QStringLiteral("DELTA 2 Max"));
        QCOMPARE(device[QStringLiteral("online")].toBool(), true);

        entry.insert(QStringLiteral("deviceName"), QStringLiteral("Cabin"));
        QCOMPARE(EcoModel::normalizeDevice(entry)[QStringLiteral("name")].toString(), QStringLiteral("Cabin"));
    }

    // Mock mode publishes the full contract through the same normalization.
    void mockPublishesContract()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bms_bmsStatus.soc"), QStringLiteral("50"));
        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("MOCK"), QStringLiteral("mock"), 81, 1, true);
        const QStringList expected = {QStringLiteral("online"), QStringLiteral("soc"), QStringLiteral("inW"),
                                     QStringLiteral("outW"), QStringLiteral("solarW"), QStringLiteral("soh"),
                                     QStringLiteral("packs"), QStringLiteral("state"), QStringLiteral("lastSeen"),
                                     QStringLiteral("error")};
        for (const QString &key : expected) {
            QVERIFY(d.contains(key));
        }
    }
};

QTEST_MAIN(ModelTest)
#include "model_test.moc"
