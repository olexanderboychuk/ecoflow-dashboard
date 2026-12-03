/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecoflowengine.h"
#include "ecoclient.h"
#include "ecomodel.h"
#include "ecosign.h"

#include <KPluginFactory>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

#include <cmath>

namespace Eco {

namespace {

QString envOr(const char *name, const QString &value)
{
    if (!value.isEmpty()) {
        return value;
    }
    const QByteArray fromEnv = qgetenv(name);
    return fromEnv.isEmpty() ? value : QString::fromUtf8(fromEnv);
}

} // namespace

/** Synthetic DELTA 2 Max key set, in the API's own string-valued shape.
 *  Declared in ecoflowengine.h so the mock scenario is asserted in tests. */
QVariantMap mockRaw(int step)
{
    QVariantMap raw;
    // The design picture's steady state: full, taking and giving 256 W.
    const double soc = 100.0;
    const double vol = 51.2;
    const double fullMah = 41016.0; // 41016 mAh × 51.2 V ≈ 2.1 kWh
    const double wattsIn = qMin(256.0, step * 32.0); // the chart's rise
    const double wattsOut = 256.0;

    const auto put = [&raw](const char *key, double v) {
        raw.insert(QLatin1String(key), QString::number(qRound(v)));
    };

    put("bms_bmsStatus.soc", soc);
    raw.insert(QStringLiteral("bms_bmsStatus.f32ShowSoc"), QString::number(soc, 'f', 1));
    put("bms_bmsStatus.vol", vol * 1000.0);
    put("bms_bmsStatus.remainCap", fullMah * soc / 100.0);
    put("bms_bmsStatus.fullCap", fullMah);
    put("bms_bmsStatus.soh", 99);
    put("bms_bmsStatus.cycles", 75);
    put("bms_bmsStatus.maxVolDiff", 64);
    put("bms_bmsStatus.minCellVol", 3320);
    put("bms_bmsStatus.maxCellVol", 3384);
    put("bms_bmsStatus.minCellTemp", 24);
    put("bms_bmsStatus.maxCellTemp", 31);
    put("bms_bmsStatus.temp", 28);
    put("bms_bmsStatus.maxMosTemp", 34);

    // CV charge stage on a plugged-in pack: the device screen shows "Charging".
    put("bms_emsStatus.chgState", 2);
    put("bms_emsStatus.chgLinePlug", 1);
    put("bms_emsStatus.chgRemainTime", 0);
    put("bms_emsStatus.dsgRemainTime", 400);
    put("bms_emsStatus.maxChargeSoc", 90);
    put("bms_emsStatus.minDsgSoc", 20);

    put("pd.wattsInSum", wattsIn);
    put("pd.wattsOutSum", wattsOut);
    put("pd.chgDsgState", 2);
    put("pd.invInWatts", wattsIn);
    put("pd.invOutWatts", wattsOut);
    put("bms_bmsStatus.amp", 0);
    put("pd.carWatts", 0.0);
    put("pd.typec1Watts", 0.0);
    put("pd.typec2Watts", 0.0);
    put("pd.usb1Watts", 0.0);
    put("pd.usb2Watts", 0.0);
    put("pd.wireWatts", 0.0);
    put("pd.XT150Watts1", 0.0);
    put("pd.XT150Watts2", 0.0);

    put("inv.inputWatts", wattsIn);
    put("inv.outputWatts", wattsOut);
    put("inv.acInVol", 230.0 * 1000.0);
    put("inv.acInAmp", (wattsOut / 230.0) * 1000.0);
    put("inv.acInFreq", 50.0);
    put("inv.cfgAcEnabled", 1);
    put("inv.cfgAcXboost", 1);
    put("inv.standbyMins", 720);

    put("mppt.inWatts", 0.0);
    put("mppt.pv2InWatts", 0.0);
    put("mppt.mpptTemp", 36);

    put("bms_bmsInfo.accuChgEnergy", 164300);
    put("bms_bmsInfo.accuDsgEnergy", 98000);

    QJsonArray packs;
    for (int i = 0; i < 2; ++i) {
        QJsonObject pack;
        pack.insert(QStringLiteral("appState"), 1);
        pack.insert(QStringLiteral("curPower"), 128);
        pack.insert(QStringLiteral("soc"), qRound(soc));
        pack.insert(QStringLiteral("sn"), QStringLiteral("MOCKPACK%1").arg(i + 1));
        pack.insert(QStringLiteral("type"), 1);
        packs.append(pack);
    }
    raw.insert(QStringLiteral("bms_kitInfo.watts"), packs);
    put("bms_kitInfo.kitNum", 2);

    return raw;
}

Source::Source(const QString &source, QObject *parent)
    : Plasma5Support::DataContainer(parent)
{
    setObjectName(source);
    parse(source);

    m_nam = new QNetworkAccessManager(this);
    connect(this, &Plasma5Support::DataContainer::updateRequested, this, &Source::poll);

    // The source must exist immediately, even before the first reply.
    QVariantMap initial;
    switch (m_mode) {
    case Mode::Device:
        initial[QStringLiteral("online")] = false;
        initial[QStringLiteral("sn")] = m_sn;
        initial[QStringLiteral("soc")] = -1;
        initial[QStringLiteral("error")] = QStringLiteral("connecting");
        publish(initial);
        break;
    case Mode::List:
        initial[QStringLiteral("devices")] = QVariantList();
        initial[QStringLiteral("error")] = QStringLiteral("connecting");
        publish(initial);
        break;
    case Mode::Mock:
        publishMock();
        m_mockTimer = new QTimer(this);
        m_mockTimer->setInterval(m_mockIntervalMs);
        connect(m_mockTimer, &QTimer::timeout, this, [this] {
            ++m_mockStep;
            publishMock();
        });
        m_mockTimer->start();
        break;
    case Mode::Off:
        break;
    }

    if (m_mode != Mode::Mock && m_mode != Mode::Off) {
        poll();
    }
}

void Source::parse(const QString &source)
{
    const QStringList parts = source.split(QLatin1Char('|'));
    if (parts.isEmpty()) {
        m_mode = Mode::Off;
        return;
    }

    if (parts.at(0) == QLatin1String("mock")) {
        m_mode = Mode::Mock;
        m_mockIntervalMs = parts.size() > 1 ? parts.at(1).toInt() : 1000;
        if (m_mockIntervalMs < 250) {
            m_mockIntervalMs = 250;
        }
        return;
    }
    if (parts.at(0) == QLatin1String("off")) {
        m_mode = Mode::Off;
        return;
    }

    m_host = QStringLiteral("api-e.ecoflow.com");
    m_accessKey = envOr("ECOFLOW_ACCESS_KEY", parts.size() > 1 ? parts.at(1) : QString());
    m_secretKey = envOr("ECOFLOW_SECRET_KEY", parts.size() > 2 ? parts.at(2) : QString());
    m_host = envOr("ECOFLOW_HOST", parts.size() > 3 ? parts.at(3) : m_host);

    if (parts.at(0) == QLatin1String("list")) {
        m_mode = Mode::List;
        return;
    }
    if (parts.at(0) == QLatin1String("device")) {
        m_mode = Mode::Device;
        m_sn = envOr("ECOFLOW_SN", parts.size() > 4 ? parts.at(4) : QString());
        return;
    }

    m_mode = Mode::Off;
}

void Source::publish(const QVariantMap &data)
{
    for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
        setData(it.key(), it.value());
    }
    // Polling controls requests, not delivery of a completed response.
    forceImmediateUpdate();
}

void Source::publishMock()
{
    QVariantMap d = EcoModel::normalize(mockRaw(m_mockStep), QStringLiteral("MOCK00000000"),
                                        QStringLiteral("EcoFlow DELTA 2 Max"), 81, 1, true,
                                        QStringLiteral("DELTA 2 Max"));
    d[QStringLiteral("mock")] = true;
    publish(d);
}

void Source::get(const QUrl &url,
                 const QVector<QPair<QString, QString>> &query,
                 std::function<void(const QJsonObject &)> onReply,
                 bool reportErrors)
{
    if (m_accessKey.isEmpty() || m_secretKey.isEmpty()) {
        if (reportErrors) {
            QVariantMap d;
            d[QStringLiteral("error")] = QStringLiteral("access key and secret key are not configured");
            publish(d);
        }
        return;
    }

    QNetworkReply *reply = m_nam->get(EcoClient::signedGet(m_accessKey, m_secretKey, url, query));
    connect(reply, &QNetworkReply::finished, this, [this, reply, onReply, reportErrors] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            if (reportErrors) {
                QVariantMap d;
                d[QStringLiteral("error")] = QStringLiteral("network: %1").arg(reply->errorString());
                d[QStringLiteral("online")] = false;
                publish(d);
            }
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) {
            if (reportErrors) {
                QVariantMap d;
                d[QStringLiteral("error")] = QStringLiteral("unparsable reply");
                publish(d);
            }
            return;
        }
        onReply(doc.object());
    });
}

void Source::fetchProductName()
{
    get(EcoClient::listUrl(m_host), {}, [this](const QJsonObject &root) {
        for (const QJsonValue &v : EcoClient::deviceList(root)) {
            const QJsonObject device = v.toObject();
            if (device.value(QStringLiteral("sn")).toString().compare(m_sn, Qt::CaseInsensitive) == 0) {
                m_productName = device.value(QStringLiteral("productName")).toString();
                // A device whose productName is empty still stops the retries;
                // key-shape detection covers it from then on.
                m_identityResolved = true;
                return;
            }
        }
    }, false);
}

void Source::poll()
{
    switch (m_mode) {
    case Mode::Mock:
        publishMock();
        return;
    case Mode::Off:
        return;
    case Mode::List: {
        get(EcoClient::listUrl(m_host), {}, [this](const QJsonObject &root) {
            const QString error = EcoClient::apiError(root);
            QVariantMap d;
            if (!error.isEmpty()) {
                d[QStringLiteral("error")] = error;
                publish(d);
                return;
            }
            QVariantList devices;
            for (const QJsonValue &v : EcoClient::deviceList(root)) {
                devices.append(EcoModel::normalizeDevice(v.toObject().toVariantMap()));
            }
            d[QStringLiteral("devices")] = devices;
            d[QStringLiteral("error")] = QString();
            publish(d);
        });
        return;
    }
    case Mode::Device: {
        if (m_sn.isEmpty()) {
            QVariantMap d;
            d[QStringLiteral("error")] = QStringLiteral("no serial configured");
            publish(d);
            return;
        }
        if (!m_identityResolved) {
            fetchProductName();
        }
        const QVector<QPair<QString, QString>> query = {{QStringLiteral("sn"), m_sn}};
        get(EcoClient::quotaUrl(m_host, m_sn), query, [this](const QJsonObject &root) {
            const QString error = EcoClient::apiError(root);
            if (!error.isEmpty()) {
                QVariantMap d;
                d[QStringLiteral("error")] = error;
                d[QStringLiteral("online")] = false;
                publish(d);
                return;
            }
            publish(EcoModel::normalize(EcoClient::quotaProperties(root), m_sn, QString(), 0, 0, true, m_productName));
        });
        return;
    }
    }
}

Engine::Engine(QObject *parent)
    : Plasma5Support::DataEngine(parent)
{
    // The device slows its pushes when nobody polls; the docs treat ≥30 s as
    // safe, and one developer key serves one consumer, so the engine refuses
    // anything faster than 15 s.
    setMinimumPollingInterval(15000);
}

bool Engine::sourceRequestEvent(const QString &source)
{
    addSource(new Source(source, this));
    return true;
}

bool Engine::updateSourceEvent(const QString &source)
{
    Q_UNUSED(source)
    // Updates arrive through the consumer's polling interval
    // (DataSource.interval), which emits updateRequested().
    return false;
}

K_PLUGIN_CLASS_WITH_JSON(Engine, "plasma-dataengine-ecoflow.json")

} // namespace Eco

#include "ecoflowengine.moc"
#include "moc_ecoflowengine.cpp"
