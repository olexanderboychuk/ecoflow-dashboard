/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#pragma once

#include <Plasma5Support/DataContainer>
#include <Plasma5Support/DataEngine>

#include <functional>
#include <QJsonObject>
#include <QVariantMap>

class QNetworkAccessManager;
class QTimer;

namespace Eco {

/** Synthetic DELTA 2 Max key set, in the API's own string-valued shape. The
 *  design picture's scenario (100 %, 256 W in and out, 99 % SOH, 75 cycles,
 *  64 mV, 2.1 kWh remaining, 164.3 kWh lifetime), ramping the input watts over
 *  the first 8 steps so the history chart shows the rise. Asserted by
 *  tests/source_test.cpp, so it is part of the public test surface. */
QVariantMap mockRaw(int step);

/**
 * One EcoFlow source. The source string decides the mode; everything the
 * plasmoid needs is published as normalized keys (see EcoModel::normalize).
 *
 *   list|<accessKey>|<secretKey>|<host>   device enumeration → `devices`
 *   device|<accessKey>|<secretKey>|<host>|<sn>   telemetry, polled at the
 *                                                consumer's interval
 *   mock|<intervalMs>                     synthetic telemetry, no network
 *   off                                   no data
 *
 * Empty key fields fall back to ECOFLOW_ACCESS_KEY / ECOFLOW_SECRET_KEY /
 * ECOFLOW_HOST / ECOFLOW_SN — a documented test seam for
 * `ecoflowprobe`, plasmoidviewer and CI.
 */
class Source : public Plasma5Support::DataContainer
{
    Q_OBJECT
public:
    enum class Mode {
        Off,
        List,
        Device,
        Mock,
    };

    explicit Source(const QString &source, QObject *parent = nullptr);

public Q_SLOTS:
    /** Called when a connected visualization's polling interval expires. */
    void poll();

private:
    void parse(const QString &source);
    void get(const QUrl &url,
             const QVector<QPair<QString, QString>> &query,
             std::function<void(const QJsonObject &)> onReply,
             bool reportErrors = true);
    void publishMock();
    void publish(const QVariantMap &data);
    void fetchProductName();

    Mode m_mode = Mode::Off;
    QString m_accessKey;
    QString m_secretKey;
    QString m_host;
    QString m_sn;
    QString m_productName;
    bool m_identityResolved = false;
    int m_mockIntervalMs = 1000;

    QNetworkAccessManager *m_nam = nullptr;
    QTimer *m_mockTimer = nullptr;

    int m_mockStep = 0;
};

class Engine : public Plasma5Support::DataEngine
{
    Q_OBJECT
public:
    explicit Engine(QObject *parent);

protected:
    bool sourceRequestEvent(const QString &source) override;
    bool updateSourceEvent(const QString &source) override;
};

} // namespace Eco
