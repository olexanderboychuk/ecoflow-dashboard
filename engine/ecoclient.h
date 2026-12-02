/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#pragma once

#include <QJsonObject>
#include <QNetworkRequest>
#include <QUrl>
#include <QVector>

#include <QPair>

namespace EcoClient {

/** Endpoints used by the dashboard. */
QUrl listUrl(const QString &host);
QUrl quotaUrl(const QString &host, const QString &sn);

/**
 * A signed GET request: headers accessKey, nonce, timestamp, sign, with the
 * query parameters sorted before the auth fields in the canonical string.
 */
QNetworkRequest signedGet(const QString &accessKey,
                          const QString &secretKey,
                          const QUrl &url,
                          const QVector<QPair<QString, QString>> &query);

/** Quota reply: the flat dotted-key property map, empty when the reply is not code 0. */
QVariantMap quotaProperties(const QJsonObject &root);

/** Device list reply. */
QJsonArray deviceList(const QJsonObject &root);

/** API-level failure description; empty string when code is "0". */
QString apiError(const QJsonObject &root);

} // namespace EcoClient
