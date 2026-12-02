/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecosign.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QDateTime>

namespace Eco {

QString canonical(const QVector<QPair<QString, QString>> &params,
                  const QString &accessKey,
                  const QString &nonce,
                  const QString &timestamp)
{
    const QString auth = QStringLiteral("accessKey=%1&nonce=%2&timestamp=%3").arg(accessKey, nonce, timestamp);
    if (params.isEmpty()) {
        return auth;
    }

    QVector<QPair<QString, QString>> sorted = params;
    std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) {
        return a.first < b.first;
    });

    QStringList parts;
    parts.reserve(sorted.size() + 1);
    for (const auto &p : sorted) {
        parts.append(QStringLiteral("%1=%2").arg(p.first, p.second));
    }
    parts.append(auth);
    return parts.join(QLatin1Char('&'));
}

QString hmacHex(const QString &secretKey, const QByteArray &message)
{
    return QString::fromLatin1(QMessageAuthenticationCode::hash(
        message, secretKey.toUtf8(), QCryptographicHash::Sha256).toHex());
}

QString makeNonce()
{
    // The docs ask for a 6-digit integer.
    return QString::number(QRandomGenerator::global()->bounded(100000, 1000000));
}

QString makeTimestamp()
{
    return QString::number(QDateTime::currentDateTimeUtc().toMSecsSinceEpoch());
}

QString signGet(const QString &accessKey,
                const QString &secretKey,
                const QString &nonce,
                const QString &timestamp,
                const QVector<QPair<QString, QString>> &params)
{
    return hmacHex(secretKey, canonical(params, accessKey, nonce, timestamp).toUtf8());
}

} // namespace Eco
