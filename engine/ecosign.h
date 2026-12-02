/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

namespace Eco {

/**
 * Canonical string for a signed request: the request's own parameters, sorted
 * lexicographically, with the auth fields appended.
 *
 * Verified two ways:
 * - the official developer-portal POST test vector
 *   (accessKey Fp4SvIprYSDPXtYJidEtUAd1o, secretKey WIbFEKre0s6sLnh4ei7SPUeYnptHG6V,
 *   nonce 345164, timestamp 1671171709428, body {"sn":"123456789",
 *   "params":{"cmdSet":11,"id":24,"eps":0}} →
 *   07c13b65e037faf3b153d51613638fa80003c4c38d2407379a7f52851af1473e),
 *   whose canonical shape is `params.cmdSet=11&params.eps=0&params.id=24&sn=123456789`
 *   plus the auth fields;
 * - live GETs against api-e.ecoflow.com, where `?sn=…` signed as
 *   `sn=…&accessKey=…&nonce=…&timestamp=…` returns code 0 while auth-only,
 *   auth-then-param and path-then-param all return code 8521.
 */
QString canonical(const QVector<QPair<QString, QString>> &params,
                  const QString &accessKey,
                  const QString &nonce,
                  const QString &timestamp);

/** Lowercase hex HMAC-SHA256(secretKey, message). */
QString hmacHex(const QString &secretKey, const QByteArray &message);

/** 6-digit nonce, as the docs require. */
QString makeNonce();

/** Current UTC timestamp in milliseconds, as the docs require. */
QString makeTimestamp();

/** Signed GET: returns the signature for the given query parameters. */
QString signGet(const QString &accessKey,
                const QString &secretKey,
                const QString &nonce,
                const QString &timestamp,
                const QVector<QPair<QString, QString>> &params);

} // namespace Eco
