/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecoclient.h"
#include "ecosign.h"

#include <QJsonArray>
#include <QUrlQuery>

namespace EcoClient {

QUrl listUrl(const QString &host)
{
    return QUrl(QStringLiteral("https://%1/iot-open/sign/device/list").arg(host));
}

QUrl quotaUrl(const QString &host, const QString &sn)
{
    return QUrl(QStringLiteral("https://%1/iot-open/sign/device/quota/all?sn=%2").arg(host, sn));
}

QNetworkRequest signedGet(const QString &accessKey,
                          const QString &secretKey,
                          const QUrl &url,
                          const QVector<QPair<QString, QString>> &query)
{
    const QString nonce = Eco::makeNonce();
    const QString timestamp = Eco::makeTimestamp();
    const QString sign = Eco::signGet(accessKey, secretKey, nonce, timestamp, query);

    QNetworkRequest req(url);
    // EcoFlow rejects the signed query on a bodyless GET marked application/json.
    req.setRawHeader("accessKey", accessKey.toUtf8());
    req.setRawHeader("nonce", nonce.toUtf8());
    req.setRawHeader("timestamp", timestamp.toUtf8());
    req.setRawHeader("sign", sign.toUtf8());
    req.setTransferTimeout(15000);
    return req;
}

QString apiError(const QJsonObject &root)
{
    const QString code = root.value(QStringLiteral("code")).toString();
    if (code == QStringLiteral("0")) {
        return QString();
    }
    return QStringLiteral("code %1: %2").arg(code, root.value(QStringLiteral("message")).toString());
}

QVariantMap quotaProperties(const QJsonObject &root)
{
    return root.value(QStringLiteral("data")).toObject().toVariantMap();
}

QJsonArray deviceList(const QJsonObject &root)
{
    return root.value(QStringLiteral("data")).toArray();
}

} // namespace EcoClient
