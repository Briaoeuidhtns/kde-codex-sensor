#include "codexplugin.h"

#include <KLocalizedString>
#include <KPluginFactory>

#include <systemstats/SensorContainer.h>
#include <systemstats/SensorObject.h>
#include <systemstats/SensorProperty.h>

namespace
{
constexpr qint64 RefreshIntervalMs = 10 * 60 * 1000;

QVariant sensorNumber(int value)
{
    return value >= 0 ? QVariant(value) : QVariant();
}
}

CodexPlugin::CodexPlugin(QObject *parent, const QVariantList &args)
    : SensorPlugin(parent, args)
    , m_container(new KSysGuard::SensorContainer(QStringLiteral("codex"), i18n("Codex"), this))
    , m_quota(new KSysGuard::SensorObject(QStringLiteral("quota"), i18n("Quota"), m_container))
    , m_status(new KSysGuard::SensorObject(QStringLiteral("status"), i18n("Status"), m_container))
{
    m_primaryUsed = new KSysGuard::SensorProperty(QStringLiteral("primary_used_percent"), i18n("Primary Used"), 0, m_quota);
    m_secondaryUsed = new KSysGuard::SensorProperty(QStringLiteral("secondary_used_percent"), i18n("Secondary Used"), 0, m_quota);
    m_primaryReset = new KSysGuard::SensorProperty(QStringLiteral("primary_reset_seconds"), i18n("Primary Reset"), 0, m_quota);
    m_secondaryReset = new KSysGuard::SensorProperty(QStringLiteral("secondary_reset_seconds"), i18n("Secondary Reset"), 0, m_quota);
    m_primaryWindow = new KSysGuard::SensorProperty(QStringLiteral("primary_window_minutes"), i18n("Primary Window"), 0, m_quota);
    m_secondaryWindow = new KSysGuard::SensorProperty(QStringLiteral("secondary_window_minutes"), i18n("Secondary Window"), 0, m_quota);
    m_probeTokens = new KSysGuard::SensorProperty(QStringLiteral("probe_tokens"), i18n("Probe Tokens"), 0, m_quota);

    for (auto *sensor : {m_primaryUsed, m_secondaryUsed}) {
        sensor->setUnit(KSysGuard::UnitPercent);
        sensor->setVariantType(QVariant::Int);
        sensor->setMin(0);
        sensor->setMax(100);
    }

    for (auto *sensor : {m_primaryReset, m_secondaryReset}) {
        sensor->setUnit(KSysGuard::UnitSecond);
        sensor->setVariantType(QVariant::Int);
        sensor->setMin(0);
    }

    for (auto *sensor : {m_primaryWindow, m_secondaryWindow}) {
        sensor->setVariantType(QVariant::Int);
        sensor->setMin(0);
    }
    m_probeTokens->setVariantType(QVariant::Int);
    m_probeTokens->setMin(0);

    m_statusValue = new KSysGuard::SensorProperty(QStringLiteral("status"), i18n("Status"), QStringLiteral("unknown"), m_status);
    m_statusCode = new KSysGuard::SensorProperty(QStringLiteral("status_code"), i18n("Status Code"), QString(), m_status);
    m_plan = new KSysGuard::SensorProperty(QStringLiteral("plan"), i18n("Plan"), QString(), m_status);
    m_profile = new KSysGuard::SensorProperty(QStringLiteral("profile"), i18n("Profile"), QString(), m_status);
    m_lastUpdate = new KSysGuard::SensorProperty(QStringLiteral("last_update"), i18n("Last Update"), QString(), m_status);
    m_error = new KSysGuard::SensorProperty(QStringLiteral("error"), i18n("Error"), QString(), m_status);

    for (auto *sensor : {m_statusValue, m_statusCode, m_plan, m_profile, m_lastUpdate, m_error}) {
        sensor->setVariantType(QVariant::String);
    }

    connect(&m_probe, &CodexQuotaProbe::snapshotChanged, this, &CodexPlugin::publishSnapshot);
}

CodexPlugin::~CodexPlugin() = default;

QString CodexPlugin::providerName() const
{
    return QStringLiteral("codex");
}

void CodexPlugin::update()
{
    const auto now = QDateTime::currentDateTimeUtc();
    if (!m_lastRefreshAttempt.isValid() || m_lastRefreshAttempt.msecsTo(now) >= RefreshIntervalMs) {
        m_lastRefreshAttempt = now;
        m_probe.refresh();
    }
}

void CodexPlugin::publishSnapshot()
{
    const auto &snapshot = m_probe.snapshot();
    m_primaryUsed->setValue(sensorNumber(snapshot.primaryUsedPercent));
    m_secondaryUsed->setValue(sensorNumber(snapshot.secondaryUsedPercent));
    m_primaryReset->setValue(sensorNumber(snapshot.primaryResetSeconds));
    m_secondaryReset->setValue(sensorNumber(snapshot.secondaryResetSeconds));
    m_primaryWindow->setValue(sensorNumber(snapshot.primaryWindowMinutes));
    m_secondaryWindow->setValue(sensorNumber(snapshot.secondaryWindowMinutes));
    m_probeTokens->setValue(sensorNumber(snapshot.probeTokens));
    m_statusValue->setValue(snapshot.status);
    m_statusCode->setValue(snapshot.statusCode);
    m_plan->setValue(snapshot.plan);
    m_profile->setValue(snapshot.profile);
    m_lastUpdate->setValue(snapshot.lastUpdate.isValid() ? snapshot.lastUpdate.toString(Qt::ISODate) : QString());
    m_error->setValue(snapshot.error);
}

K_PLUGIN_CLASS_WITH_JSON(CodexPlugin, "metadata.json")

#include "codexplugin.moc"
