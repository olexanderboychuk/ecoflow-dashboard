/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

// Live check of the signing and parsing path, using exactly the code the
// engine ships: `ecoflowprobe --list` prints the account's devices,
// `ecoflowprobe --sn …` prints the normalized telemetry for one device.
// Keys come from arguments or from the environment and are never printed.

#include "ecoclient.h"
#include "ecomodel.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <cstdio>

namespace {

QString pickValue(const QCommandLineParser &parser, const char *name, const char *env)
{
    const QString fromArg = parser.value(QString::fromLatin1(name));
    if (!fromArg.isEmpty()) {
        return fromArg;
    }
    const QByteArray fromEnv = qgetenv(env);
    return QString::fromUtf8(fromEnv);
}

void printRow(const QString &label, const QString &value)
{
    printf("%-14s %s\n", qPrintable(label), qPrintable(value));
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ecoflowprobe"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription("EcoFlow dashboard live probe");
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption accessKeyOption(QStringLiteral("access-key"), "Developer access key (or ECOFLOW_ACCESS_KEY)", QStringLiteral("key"));
    QCommandLineOption secretKeyOption(QStringLiteral("secret-key"), "Developer secret key (or ECOFLOW_SECRET_KEY)", QStringLiteral("secret"));
    QCommandLineOption hostOption(QStringLiteral("host"), "API host, default api-e.ecoflow.com", QStringLiteral("host"), QStringLiteral("api-e.ecoflow.com"));
    QCommandLineOption snOption(QStringLiteral("sn"), "Device serial (or ECOFLOW_SN)", QStringLiteral("sn"));
    QCommandLineOption productOption(QStringLiteral("product"),
        "Product name for family scaling (e.g. \"DELTA 2 Max\"); optional", QStringLiteral("name"));
    QCommandLineOption listOption(QStringLiteral("list"), "List devices bound to the key instead of reading one device");
    QCommandLineOption jsonOption(QStringLiteral("json"), "Print the normalized map as JSON");
    parser.addOptions({accessKeyOption, secretKeyOption, hostOption, snOption, productOption, listOption, jsonOption});
    parser.process(app);

    const QString accessKey = pickValue(parser, "access-key", "ECOFLOW_ACCESS_KEY");
    const QString secretKey = pickValue(parser, "secret-key", "ECOFLOW_SECRET_KEY");
    const QString host = pickValue(parser, "host", "ECOFLOW_HOST");
    const QString product = pickValue(parser, "product", "ECOFLOW_PRODUCT");
    if (accessKey.isEmpty() || secretKey.isEmpty()) {
        fprintf(stderr, "access key and secret key are required (--access-key/--secret-key or env)\n");
        return 2;
    }

    QNetworkAccessManager nam;

    QUrl url;
    QVector<QPair<QString, QString>> query;
    const QString sn = pickValue(parser, "sn", "ECOFLOW_SN");
    if (parser.isSet(listOption)) {
        url = EcoClient::listUrl(host);
    } else {
        if (sn.isEmpty()) {
            fprintf(stderr, "--sn is required (or ECOFLOW_SN)\n");
            return 2;
        }
        url = EcoClient::quotaUrl(host, sn);
        query = {{QStringLiteral("sn"), sn}};
    }

    QNetworkReply *reply = nam.get(EcoClient::signedGet(accessKey, secretKey, url, query));
    QObject::connect(reply, &QNetworkReply::finished, &app, &QCoreApplication::quit);
    app.exec();

    if (reply->error() != QNetworkReply::NoError) {
        fprintf(stderr, "network: %s\n", qPrintable(reply->errorString()));
        reply->deleteLater();
        return 1;
    }

    const QByteArray body = reply->readAll();
    reply->deleteLater();

    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (!doc.isObject()) {
        fprintf(stderr, "unparsable reply\n");
        return 1;
    }
    const QJsonObject root = doc.object();
    const QString apiError = EcoClient::apiError(root);
    if (!apiError.isEmpty()) {
        fprintf(stderr, "%s\n", qPrintable(apiError));
        return 1;
    }

    if (parser.isSet(listOption)) {
        for (const QJsonValue &v : EcoClient::deviceList(root)) {
            const QVariantMap device = EcoModel::normalizeDevice(v.toObject().toVariantMap());
            printf("%-14s %-14s %-10s %s\n",
                   qPrintable(device[QStringLiteral("sn")].toString()),
                   qPrintable(device[QStringLiteral("product")].toString()),
                   device[QStringLiteral("online")].toBool() ? "online" : "offline",
                   qPrintable(device[QStringLiteral("name")].toString()));
        }
        return 0;
    }

    const QVariantMap raw = EcoClient::quotaProperties(root);
    const QVariantMap d = EcoModel::normalize(raw, sn, QString(), 0, 0, true, product);

    if (parser.isSet(jsonOption)) {
        printf("%s\n", QJsonDocument(QJsonObject::fromVariantMap(d)).toJson(QJsonDocument::Compact).constData());
        return 0;
    }

    printRow("serial", d[QStringLiteral("sn")].toString());
    printRow("family", d[QStringLiteral("family")].toString().isEmpty()
        ? QStringLiteral("(key shape)")
        : d[QStringLiteral("family")].toString());
    printRow("source", d[QStringLiteral("familySource")].toString());
    printRow("ports", d[QStringLiteral("ports")].toStringList().join(QLatin1Char(' ')));
    printRow("state", d[QStringLiteral("state")].toString());
    printRow("soc", QString::number(d[QStringLiteral("soc")].toInt()) + "%");
    printRow("exact soc", QString::number(d[QStringLiteral("socExact")].toDouble(), 'f', 1) + "%");
    printRow("in", QString::number(d[QStringLiteral("inW")].toInt()) + " W");
    printRow("out", QString::number(d[QStringLiteral("outW")].toInt()) + " W");
    printRow("solar", QString::number(d[QStringLiteral("solarW")].toInt()) + " W");
    printRow("ac in", QString::number(d[QStringLiteral("acInW")].toInt()) + " W");
    printRow("ac out", QString::number(d[QStringLiteral("acOutW")].toInt()) + " W");
    printRow("ac vol", QString::number(d[QStringLiteral("acVol")].toDouble(), 'f', 1) + " V");
    printRow("ac amp", QString::number(d[QStringLiteral("acAmp")].toDouble(), 'f', 2) + " A");
    printRow("ac freq", QString::number(d[QStringLiteral("acFreq")].toDouble(), 'f', 1) + " Hz");
    printRow("to full", QString::number(d[QStringLiteral("timeToFullMin")].toInt()) + " min");
    printRow("to empty", QString::number(d[QStringLiteral("timeToEmptyMin")].toInt()) + " min");
    printRow("soh", QString::number(d[QStringLiteral("soh")].toInt()) + "%");
    printRow("cycles", QString::number(d[QStringLiteral("cycles")].toInt()));
    printRow("energy", QString::number(d[QStringLiteral("energyWh")].toInt()) + " Wh");
    printRow("capacity", QString::number(d[QStringLiteral("capacityWh")].toInt()) + " Wh");
    printRow("cell diff", QString::number(d[QStringLiteral("maxVolDiffV")].toDouble(), 'f', 3) + " V");
    printRow("cells", QString::number(d[QStringLiteral("minCellV")].toDouble(), 'f', 3) + " - " + QString::number(d[QStringLiteral("maxCellV")].toDouble(), 'f', 3) + " V");
    printRow("cell temp", QString::number(d[QStringLiteral("minCellT")].toDouble(), 'f', 0) + " - " + QString::number(d[QStringLiteral("maxCellT")].toDouble(), 'f', 0) + " °C");
    printRow("bms temp", QString::number(d[QStringLiteral("bmsT")].toDouble(), 'f', 0) + " °C");
    printRow("mos temp", QString::number(d[QStringLiteral("mosT")].toDouble(), 'f', 0) + " °C");
    printRow("mppt temp", QString::number(d[QStringLiteral("mpptT")].toDouble(), 'f', 0) + " °C");
    printRow("car", QString::number(d[QStringLiteral("carW")].toInt()) + " W");
    printRow("typec1", QString::number(d[QStringLiteral("typec1W")].toInt()) + " W");
    printRow("typec2", QString::number(d[QStringLiteral("typec2W")].toInt()) + " W");
    printRow("usb1", QString::number(d[QStringLiteral("usb1W")].toInt()) + " W");
    printRow("usb2", QString::number(d[QStringLiteral("usb2W")].toInt()) + " W");
    printRow("xt150 #1", QString::number(d[QStringLiteral("xt150W1")].toInt()) + " W");
    printRow("xt150 #2", QString::number(d[QStringLiteral("xt150W2")].toInt()) + " W");
    printRow("packs", QString::number(d[QStringLiteral("packCount")].toInt()));
    for (const QVariant &pack : d[QStringLiteral("packs")].toList()) {
        const QVariantMap p = pack.toMap();
        printf("  pack %-14s %3d%%  %d W\n", qPrintable(p[QStringLiteral("sn")].toString()), p[QStringLiteral("soc")].toInt(), p[QStringLiteral("watts")].toInt());
    }
    printRow("chg limit", QString::number(d[QStringLiteral("maxChgSoc")].toInt()) + "%");
    printRow("dsg limit", QString::number(d[QStringLiteral("minDsgSoc")].toInt()) + "%");
    printRow("ac out on", d[QStringLiteral("acOn")].toBool() ? "yes" : "no");
    printRow("x-boost", d[QStringLiteral("xboost")].toBool() ? "yes" : "no");
    printRow("standby", QString::number(d[QStringLiteral("standbyMin")].toInt()) + " min");
    printRow("chg total", QString::number(d[QStringLiteral("chgWh")].toInt()) + " Wh");
    printRow("dsg total", QString::number(d[QStringLiteral("dsgWh")].toInt()) + " Wh");
    printRow("raw keys", QString::number(raw.count()));
    return 0;
}
