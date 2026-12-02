/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecoclient.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

class ClientTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void urls()
    {
        QCOMPARE(EcoClient::listUrl(QStringLiteral("api-e.ecoflow.com")).toString(),
                 QStringLiteral("https://api-e.ecoflow.com/iot-open/sign/device/list"));
        QCOMPARE(EcoClient::quotaUrl(QStringLiteral("api.ecoflow.com"), QStringLiteral("R351ZEB5PGC90303")).toString(),
                 QStringLiteral("https://api.ecoflow.com/iot-open/sign/device/quota/all?sn=R351ZEB5PGC90303"));
    }

    void signedHeaders()
    {
        const QNetworkRequest req = EcoClient::signedGet(QStringLiteral("Fp4SvIprYSDPXtYJidEtUAd1o"),
                                                         QStringLiteral("WIbFEKre0s6sLnh4ei7SPUeYnptHG6V"),
                                                         EcoClient::listUrl(QStringLiteral("api-e.ecoflow.com")),
                                                         {});
        QCOMPARE(req.rawHeader("accessKey"), QByteArray("Fp4SvIprYSDPXtYJidEtUAd1o"));
        QVERIFY(req.rawHeader("nonce").size() == 6);
        QVERIFY(req.rawHeader("timestamp").size() >= 13);
        QCOMPARE(req.rawHeader("sign").size(), 64); // lowercase hex sha256
        QVERIFY(req.url().toString().startsWith(QStringLiteral("https://")));
    }

    void quotaGetHasNoJsonContentType()
    {
        const QString sn = QStringLiteral("TEST123456789");
        const auto request = EcoClient::signedGet(QStringLiteral("test-access"), QStringLiteral("test-secret"),
                                                  EcoClient::quotaUrl(QStringLiteral("api-e.ecoflow.com"), sn),
                                                  {{QStringLiteral("sn"), sn}});
        QVERIFY(!request.hasRawHeader("Content-Type"));
    }

    void apiError()
    {
        QJsonObject ok;
        ok.insert(QStringLiteral("code"), QStringLiteral("0"));
        ok.insert(QStringLiteral("message"), QStringLiteral("Success"));
        QCOMPARE(EcoClient::apiError(ok), QString());

        QJsonObject offline;
        offline.insert(QStringLiteral("code"), QStringLiteral("1006"));
        offline.insert(QStringLiteral("message"), QStringLiteral("current device is not allowed to get device info"));
        QCOMPARE(EcoClient::apiError(offline),
                 QStringLiteral("code 1006: current device is not allowed to get device info"));
    }

    void quotaProperties()
    {
        QJsonObject inner;
        inner.insert(QStringLiteral("bms_bmsStatus.soc"), QStringLiteral("100"));
        inner.insert(QStringLiteral("pd.remainTime"), QStringLiteral("14781"));
        QJsonObject root;
        root.insert(QStringLiteral("code"), QStringLiteral("0"));
        root.insert(QStringLiteral("data"), inner);
        const QVariantMap props = EcoClient::quotaProperties(root);
        QCOMPARE(props.count(), 2);
        QCOMPARE(props[QStringLiteral("bms_bmsStatus.soc")].toString(), QStringLiteral("100"));
    }

    void deviceList()
    {
        QJsonObject device;
        device.insert(QStringLiteral("sn"), QStringLiteral("DCABZ1234567"));
        device.insert(QStringLiteral("online"), 1);
        device.insert(QStringLiteral("productName"), QStringLiteral("DELTA 2 Max"));
        QJsonObject root;
        root.insert(QStringLiteral("code"), QStringLiteral("0"));
        root.insert(QStringLiteral("data"), QJsonArray{device});
        const QJsonArray list = EcoClient::deviceList(root);
        QCOMPARE(list.count(), 1);
        QCOMPARE(list[0].toObject().value(QStringLiteral("sn")).toString(), QStringLiteral("DCABZ1234567"));
    }
};

QTEST_MAIN(ClientTest)
#include "client_test.moc"
