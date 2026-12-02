/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecosign.h"

#include <QDateTime>
#include <QtTest>

class SigningTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // Official developer-portal test vector: the body's flattened, sorted keys
    // sit before the auth fields.
    void officialTestVector()
    {
        const QVector<QPair<QString, QString>> body = {
            {QStringLiteral("sn"), QStringLiteral("123456789")},
            {QStringLiteral("params.cmdSet"), QStringLiteral("11")},
            {QStringLiteral("params.id"), QStringLiteral("24")},
            {QStringLiteral("params.eps"), QStringLiteral("0")},
        };
        QCOMPARE(Eco::canonical(body, kAccessKey, kNonce, kTimestamp),
                 QStringLiteral("params.cmdSet=11&params.eps=0&params.id=24&sn=123456789"
                                "&accessKey=Fp4SvIprYSDPXtYJidEtUAd1o&nonce=345164&timestamp=1671171709428"));
        QCOMPARE(Eco::signGet(kAccessKey, kSecretKey, kNonce, kTimestamp, body),
                 QStringLiteral("07c13b65e037faf3b153d51613638fa80003c4c38d2407379a7f52851af1473e"));
    }

    // The live-probed GET rule: query parameters come before the auth fields.
    void signedGetWithSerial()
    {
        const QVector<QPair<QString, QString>> query = {{QStringLiteral("sn"), QStringLiteral("R351ZEB5PGC90303")}};
        QCOMPARE(Eco::canonical(query, kAccessKey, kNonce, kTimestamp),
                 QStringLiteral("sn=R351ZEB5PGC90303&accessKey=Fp4SvIprYSDPXtYJidEtUAd1o&nonce=345164&timestamp=1671171709428"));
        QCOMPARE(Eco::signGet(kAccessKey, kSecretKey, kNonce, kTimestamp, query),
                 QStringLiteral("f7882d7345aeef59e8c6c85757271761d2d2c951593cd9b415ba202bd2278fff"));
    }

    // A GET with no parameters signs the auth fields alone.
    void signedGetWithoutParameters()
    {
        QCOMPARE(Eco::canonical({}, kAccessKey, kNonce, kTimestamp),
                 QStringLiteral("accessKey=Fp4SvIprYSDPXtYJidEtUAd1o&nonce=345164&timestamp=1671171709428"));
    }

    // Parameters sort lexicographically by name, no matter the input order.
    void parametersAreSorted()
    {
        const QVector<QPair<QString, QString>> unsorted = {
            {QStringLiteral("zeta"), QStringLiteral("1")},
            {QStringLiteral("alpha"), QStringLiteral("2")},
            {QStringLiteral("mid"), QStringLiteral("3")},
        };
        QCOMPARE(Eco::canonical(unsorted, kAccessKey, kNonce, kTimestamp),
                 QStringLiteral("alpha=2&mid=3&zeta=1&accessKey=Fp4SvIprYSDPXtYJidEtUAd1o&nonce=345164&timestamp=1671171709428"));
    }

    // Independent reference vector, RFC 4231 case 1.
    void hmacReferenceVector()
    {
        QCOMPARE(Eco::hmacHex(QStringLiteral("Jefe"), QByteArray("what do ya want for nothing?")),
                 QStringLiteral("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));
    }

    void nonceIsSixDigits()
    {
        const QString nonce = Eco::makeNonce();
        QVERIFY(nonce.length() == 6);
        QVERIFY(nonce.toInt() >= 100000);
    }

    void timestampIsUtcMillis()
    {
        const qint64 ts = Eco::makeTimestamp().toLongLong();
        const qint64 now = QDateTime::currentDateTimeUtc().toMSecsSinceEpoch();
        QVERIFY(qAbs(ts - now) < 5000);
    }

private:
    const QString kAccessKey = QStringLiteral("Fp4SvIprYSDPXtYJidEtUAd1o");
    const QString kSecretKey = QStringLiteral("WIbFEKre0s6sLnh4ei7SPUeYnptHG6V");
    const QString kNonce = QStringLiteral("345164");
    const QString kTimestamp = QStringLiteral("1671171709428");
};

QTEST_MAIN(SigningTest)
#include "signing_test.moc"
