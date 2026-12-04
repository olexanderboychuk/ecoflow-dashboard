/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecoflowengine.h"
#include "ecomodel.h"

#include <QtTest>

class Receiver : public QObject
{
    Q_OBJECT
public:
    int updates = 0;
public Q_SLOTS:
    void dataUpdated(const QString &, const Plasma5Support::DataEngine::Data &) { ++updates; }
};

class SourceTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void responseDoesNotWaitForPollingInterval()
    {
        Eco::Source source(QStringLiteral("mock|250"));
        Receiver receiver;
        source.connectVisualization(&receiver, 60000, Plasma5Support::Types::NoAlignment);
        // Ignore the initial cached snapshot; the next produced value must be delivered promptly.
        QTest::qWait(50);
        const int previous = receiver.updates;
        QTRY_VERIFY_WITH_TIMEOUT(receiver.updates > previous, 1500);
    }

    // The synthetic feed must render the design picture: full ring, 256 W in and
    // out, the health headline numbers, and the lifetime total.
    void mockMatchesDesign()
    {
        const QVariantMap d = EcoModel::normalize(Eco::mockRaw(20),
            QStringLiteral("MOCK00000000"), QStringLiteral("EcoFlow DELTA 2 Max"), 81, 1, true,
            QStringLiteral("DELTA 2 Max"));
        QCOMPARE(d[QStringLiteral("family")].toString(), QStringLiteral("DELTA 2 Max"));
        QCOMPARE(d[QStringLiteral("familySource")].toString(), QStringLiteral("name"));
        QVERIFY(d[QStringLiteral("ports")].toStringList().contains(QStringLiteral("xt150")));
        QCOMPARE(d["soc"].toInt(), 100);
        QCOMPARE(d["state"].toString(), QStringLiteral("charging"));
        QCOMPARE(d["inW"].toInt(), 256);
        QCOMPARE(d["outW"].toInt(), 256);
        QCOMPARE(d["solarW"].toInt(), 0);
        QCOMPARE(d["acInW"].toInt(), 256);
        QCOMPARE(d["acOutW"].toInt(), 256);
        QCOMPARE(d["carW"].toInt(), 0);
        QCOMPARE(d["typec1W"].toInt() + d["typec2W"].toInt(), 0);
        QCOMPARE(d["usb1W"].toInt() + d["usb2W"].toInt(), 0);
        QCOMPARE(d["xt150W1"].toInt() + d["xt150W2"].toInt(), 0);
        QCOMPARE(d["wirelessW"].toInt(), 0);
        QCOMPARE(d["soh"].toInt(), 99);
        QCOMPARE(d["cycles"].toInt(), 75);
        QVERIFY(qAbs(d["maxVolDiffV"].toDouble() - 0.064) < 1e-9);
        QCOMPARE(d["energyWh"].toInt(), 2100);
        QCOMPARE(d["chgWh"].toInt(), 164300);
    }
};

QTEST_GUILESS_MAIN(SourceTest)
#include "source_test.moc"
