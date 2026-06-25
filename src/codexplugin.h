#pragma once

#include "codexquota.h"

#include <memory>

#include <systemstats/SensorPlugin.h>

namespace KSysGuard
{
class SensorContainer;
class SensorObject;
class SensorProperty;
}

class CodexPlugin : public KSysGuard::SensorPlugin
{
    Q_OBJECT

public:
    CodexPlugin(QObject *parent, const QVariantList &args);
    ~CodexPlugin() override;

    QString providerName() const override;
    void update() override;

private:
    void publishSnapshot();
    KSysGuard::SensorProperty *addSensor(const QString &id, const QString &name, const QString &shortName, QVariant::Type type);

    KSysGuard::SensorContainer *m_container = nullptr;
    KSysGuard::SensorObject *m_quota = nullptr;
    KSysGuard::SensorObject *m_status = nullptr;
    CodexQuotaProbe m_probe;
    QDateTime m_lastRefreshAttempt;

    KSysGuard::SensorProperty *m_primaryUsed = nullptr;
    KSysGuard::SensorProperty *m_secondaryUsed = nullptr;
    KSysGuard::SensorProperty *m_primaryReset = nullptr;
    KSysGuard::SensorProperty *m_secondaryReset = nullptr;
    KSysGuard::SensorProperty *m_primaryWindow = nullptr;
    KSysGuard::SensorProperty *m_secondaryWindow = nullptr;
    KSysGuard::SensorProperty *m_probeTokens = nullptr;
    KSysGuard::SensorProperty *m_statusValue = nullptr;
    KSysGuard::SensorProperty *m_statusCode = nullptr;
    KSysGuard::SensorProperty *m_plan = nullptr;
    KSysGuard::SensorProperty *m_profile = nullptr;
    KSysGuard::SensorProperty *m_lastUpdate = nullptr;
    KSysGuard::SensorProperty *m_error = nullptr;
};
