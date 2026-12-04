/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecofamily.h"

#include <QtTest>

namespace {

QVariantMap withKeys(std::initializer_list<const char *> keys)
{
    QVariantMap raw;
    for (const char *key : keys) {
        raw.insert(QLatin1String(key), QStringLiteral("1"));
    }
    return raw;
}

} // namespace

class FamilyTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void detectsEveryProductName()
    {
        const QList<QPair<QString, EcoFamily::Id>> cases = {
            {QStringLiteral("DELTA 2"), EcoFamily::Id::Delta2},
            {QStringLiteral("DELTA 2 Max"), EcoFamily::Id::Delta2Max},
            {QStringLiteral("DELTA 3"), EcoFamily::Id::Delta3},
            {QStringLiteral("DELTA 3 Plus"), EcoFamily::Id::Delta3Plus},
            {QStringLiteral("DELTA 3 1500"), EcoFamily::Id::Delta3_1500},
            {QStringLiteral("DELTA 3 Max Plus"), EcoFamily::Id::Delta3MaxPlus},
            {QStringLiteral("DELTA Max"), EcoFamily::Id::DeltaMax},
            {QStringLiteral("DELTA Mini"), EcoFamily::Id::DeltaMini},
            {QStringLiteral("DELTA Pro"), EcoFamily::Id::DeltaPro},
            {QStringLiteral("DELTA Pro 3"), EcoFamily::Id::DeltaPro3},
            {QStringLiteral("DELTA Pro Ultra"), EcoFamily::Id::DeltaProUltra},
            {QStringLiteral("DELTA Pro Ultra X"), EcoFamily::Id::DeltaProUltra},
            {QStringLiteral("RIVER 2"), EcoFamily::Id::River2},
            {QStringLiteral("RIVER 2 Max"), EcoFamily::Id::River2Max},
            {QStringLiteral("RIVER 2 Pro"), EcoFamily::Id::River2Pro},
            {QStringLiteral("RIVER 3"), EcoFamily::Id::River3},
            {QStringLiteral("RIVER 3 Plus"), EcoFamily::Id::River3Plus},
            {QStringLiteral("RIVER Max"), EcoFamily::Id::RiverMax},
            {QStringLiteral("RIVER Pro"), EcoFamily::Id::RiverPro},
            {QStringLiteral("RIVER Mini"), EcoFamily::Id::RiverMini},
            {QStringLiteral("Delta Pro 3"), EcoFamily::Id::DeltaPro3},
            {QStringLiteral("EcoFlow DELTA 2 Max"), EcoFamily::Id::Delta2Max},
        };
        for (const auto &item : cases) {
            QCOMPARE(int(EcoFamily::detect(item.first, QVariantMap())), int(item.second));
        }
    }

    void nameMatchBeatsKeyShape()
    {
        const QVariantMap raw = withKeys({"bms_bmsStatus.soc", "mppt.pv2InWatts"});
        QCOMPARE(int(EcoFamily::detect(QStringLiteral("RIVER 2 Pro"), raw)),
                 int(EcoFamily::Id::River2Pro));
    }

    void keyShapeGroups()
    {
        const QList<QPair<QVariantMap, EcoFamily::Id>> cases = {
            {withKeys({"bms_bmsStatus.soc", "mppt.pv2InWatts"}), EcoFamily::Id::Delta2Max},
            {withKeys({"bms_bmsStatus.soc", "pd.typecChaWatts"}), EcoFamily::Id::River2},
            {withKeys({"bms_bmsStatus.soc", "bms_slave.soc"}), EcoFamily::Id::Delta3_1500},
            {withKeys({"bms_bmsStatus.soc", "bms_slave_bmsSlaveStatus_1.soc"}), EcoFamily::Id::Delta3_1500},
            {withKeys({"bmsMaster.soc", "mppt.inWatts", "bmsSlave2.soc"}), EcoFamily::Id::DeltaPro},
            {withKeys({"bmsMaster.soc", "mppt.inWatts"}), EcoFamily::Id::DeltaMax},
            {withKeys({"bmsMaster.soc", "bmsSlave1.soc"}), EcoFamily::Id::RiverMax},
            {withKeys({"bmsMaster.soc"}), EcoFamily::Id::DeltaMini},
            {withKeys({"bms_batt_soc", "pow_get_ac_in"}), EcoFamily::Id::Delta3},
            {withKeys({"bms_batt_soc", "plug_in_info_ac_in_vol"}), EcoFamily::Id::River3},
            {withKeys({"cmsBattSoc", "powGetAcIn"}), EcoFamily::Id::DeltaPro3},
            {withKeys({"cmsBattSoc", "powGetPv2"}), EcoFamily::Id::Delta3MaxPlus},
            {withKeys({"hs_yj751_pd_appshow_addr.soc"}), EcoFamily::Id::DeltaProUltra},
            {withKeys({"cms_batt_vol", "pow_get_ac"}), EcoFamily::Id::DeltaProUltra},
            {withKeys({"inv.soc"}), EcoFamily::Id::RiverMini},
            {QVariantMap(), EcoFamily::Id::Unknown},
        };
        for (const auto &item : cases) {
            QCOMPARE(int(EcoFamily::detect(QString(), item.first)), int(item.second));
        }
    }

    // The UI hides port rows only on a name-based identification, so the
    // provenance must say which of the three cases the device is in.
    void provenanceReportsTheIdentificationSource()
    {
        const QVariantMap shape = withKeys({"bms_bmsStatus.soc"});
        QCOMPARE(EcoFamily::provenance(QStringLiteral("DELTA 2 Max"), shape),
                 QStringLiteral("name"));
        QCOMPARE(EcoFamily::provenance(QString(), shape), QStringLiteral("shape"));
        QCOMPARE(EcoFamily::provenance(QStringLiteral("PowerStream 3"), shape),
                 QStringLiteral("shape"));
        QCOMPARE(EcoFamily::provenance(QString(), QVariantMap()), QStringLiteral("unknown"));
    }

    void profileFactors()
    {
        const EcoFamily::Profile delta2 = EcoFamily::profile(EcoFamily::Id::Delta2);
        QCOMPARE(delta2.solarFactor, 1.0);
        QCOMPARE(delta2.carFactor, 0.1);
        QCOMPARE(delta2.dcOutFactor, 0.1);
        QCOMPARE(delta2.batteryVolFactor, 0.001);

        QCOMPARE(EcoFamily::profile(EcoFamily::Id::DeltaMax).solarFactor, 0.1);

        const EcoFamily::Profile river2 = EcoFamily::profile(EcoFamily::Id::River2);
        QCOMPARE(river2.carFactor, 1.0);
        QCOMPARE(river2.batteryVolFactor, 1.0);

        const EcoFamily::Profile delta3 = EcoFamily::profile(EcoFamily::Id::Delta3);
        QCOMPARE(delta3.solarFactor, 1.0);
        QCOMPARE(delta3.batteryVolFactor, 1.0);
    }

    void portsPerFamily()
    {
        const QStringList max = EcoFamily::ports(EcoFamily::Id::Delta2Max);
        QVERIFY(max.contains(QStringLiteral("xt150")));
        QVERIFY(max.contains(QStringLiteral("wireless")));

        const QStringList river = EcoFamily::ports(EcoFamily::Id::River2);
        QVERIFY(river.contains(QStringLiteral("solar")));
        QVERIFY(!river.contains(QStringLiteral("xt150")));

        const QStringList mini = EcoFamily::ports(EcoFamily::Id::RiverMini);
        QCOMPARE(mini, QStringList({QStringLiteral("solar"), QStringLiteral("acIn"),
                                    QStringLiteral("acOut")}));
    }

    void unknownProfilePreservesLegacyFactors()
    {
        const EcoFamily::Profile unknown = EcoFamily::profile(EcoFamily::Id::Unknown);
        QCOMPARE(unknown.solarFactor, 1.0);
        QCOMPARE(unknown.carFactor, 0.1);
        QCOMPARE(unknown.dcOutFactor, 0.1);
        QCOMPARE(unknown.batteryVolFactor, 0.001);
        QCOMPARE(EcoFamily::name(EcoFamily::Id::Unknown), QString());
    }
};

QTEST_MAIN(FamilyTest)
#include "family_test.moc"
