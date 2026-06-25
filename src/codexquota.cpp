#include "codexquota.h"

#include "debug.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

namespace
{
constexpr auto CodexModelsUrl = "https://chatgpt.com/backend-api/codex/models?client_version=1.0.0";
constexpr auto CodexResponsesUrl = "https://chatgpt.com/backend-api/codex/responses";
constexpr int RequestTimeoutMs = 15000;

QString compactError(const QByteArray &data)
{
    const auto document = QJsonDocument::fromJson(data);
    if (document.isObject()) {
        const auto object = document.object();
        const auto detail = object.value(QStringLiteral("detail")).toString();
        if (!detail.isEmpty()) {
            return detail.left(240);
        }
        const auto message = object.value(QStringLiteral("message")).toString();
        if (!message.isEmpty()) {
            return message.left(240);
        }
        const auto error = object.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
        if (!error.isEmpty()) {
            return error.left(240);
        }
    }

    const auto text = QString::fromUtf8(data).simplified();
    return text.isEmpty() ? QStringLiteral("empty error response") : text.left(240);
}

void addCodexHeaders(QNetworkRequest &request, const CodexQuotaProbe::Credentials &credentials, const QByteArray &accept)
{
    request.setRawHeader("Authorization", QByteArray("Bearer ") + credentials.accessToken.toUtf8());
    request.setRawHeader("accept", accept);
    request.setRawHeader("openai-beta", "responses=experimental");
    request.setRawHeader("originator", "codex_cli_rs");
    if (!credentials.accountId.isEmpty()) {
        request.setRawHeader("chatgpt-account-id", credentials.accountId.toUtf8());
    }
}
}

CodexQuotaProbe::CodexQuotaProbe(QObject *parent)
    : QObject(parent)
{
}

const CodexQuotaSnapshot &CodexQuotaProbe::snapshot() const
{
    return m_snapshot;
}

bool CodexQuotaProbe::isRefreshing() const
{
    return m_refreshing;
}

void CodexQuotaProbe::refresh()
{
    if (m_refreshing) {
        return;
    }

    QString error;
    const auto credentials = loadCredentials(&error);
    if (!error.isEmpty()) {
        fail(QStringLiteral("auth"), error);
        return;
    }

    m_refreshing = true;
    const auto model = configuredModel();
    if (!model.isEmpty()) {
        requestQuota(credentials, model);
    } else {
        requestModels(credentials);
    }
}

void CodexQuotaProbe::requestModels(const Credentials &credentials)
{
    QNetworkRequest request(QUrl(QString::fromLatin1(CodexModelsUrl)));
    addCodexHeaders(request, credentials, "application/json");

    auto *reply = m_network.get(request);
    QTimer::singleShot(RequestTimeoutMs, reply, [reply]() {
        if (reply->isRunning()) {
            reply->abort();
        }
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, credentials]() {
        const auto guard = qScopeGuard([reply]() { reply->deleteLater(); });
        const auto data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            fail(QString::number(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()), compactError(data).isEmpty() ? reply->errorString() : compactError(data));
            return;
        }

        QString error;
        const auto model = firstModelFromResponse(data, &error);
        if (!error.isEmpty()) {
            fail(QStringLiteral("model"), error);
            return;
        }

        requestQuota(credentials, model);
    });
}

void CodexQuotaProbe::requestQuota(const Credentials &credentials, const QString &model)
{
    QNetworkRequest request(QUrl(QString::fromLatin1(CodexResponsesUrl)));
    addCodexHeaders(request, credentials, "text/event-stream");
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    QJsonObject body;
    body.insert(QStringLiteral("model"), model);
    body.insert(QStringLiteral("instructions"), QStringLiteral("You are a coding assistant."));
    body.insert(QStringLiteral("store"), false);
    body.insert(QStringLiteral("stream"), true);

    QJsonObject content;
    content.insert(QStringLiteral("type"), QStringLiteral("input_text"));
    content.insert(QStringLiteral("text"), QStringLiteral("reply ok"));

    QJsonObject input;
    input.insert(QStringLiteral("role"), QStringLiteral("user"));
    input.insert(QStringLiteral("content"), QJsonArray{content});
    body.insert(QStringLiteral("input"), QJsonArray{input});

    auto *reply = m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    QTimer::singleShot(RequestTimeoutMs, reply, [reply]() {
        if (reply->isRunning()) {
            reply->abort();
        }
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        const auto guard = qScopeGuard([reply]() { reply->deleteLater(); });
        const auto data = reply->readAll();
        const auto statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError) {
            fail(statusCode > 0 ? QString::number(statusCode) : QStringLiteral("network"), compactError(data).isEmpty() ? reply->errorString() : compactError(data));
            return;
        }

        CodexQuotaSnapshot snapshot;
        snapshot.statusCode = QString::number(statusCode);
        snapshot.primaryUsedPercent = headerPercent(reply, "x-codex-primary-used-percent");
        snapshot.secondaryUsedPercent = headerPercent(reply, "x-codex-secondary-used-percent");
        snapshot.primaryResetSeconds = headerInt(reply, "x-codex-primary-reset-after-seconds");
        snapshot.secondaryResetSeconds = headerInt(reply, "x-codex-secondary-reset-after-seconds");
        snapshot.primaryWindowMinutes = headerInt(reply, "x-codex-primary-window-minutes");
        snapshot.secondaryWindowMinutes = headerInt(reply, "x-codex-secondary-window-minutes");
        snapshot.plan = headerString(reply, "x-codex-plan-type");
        snapshot.profile = headerString(reply, "x-codex-bengalfox-limit-name");
        snapshot.probeTokens = totalTokensFromSse(data);
        snapshot.status = healthLabel(snapshot.primaryUsedPercent, snapshot.secondaryUsedPercent);
        snapshot.lastUpdate = QDateTime::currentDateTimeUtc();
        finish(snapshot);
    });
}

void CodexQuotaProbe::finish(CodexQuotaSnapshot snapshot)
{
    m_refreshing = false;
    m_snapshot = std::move(snapshot);
    Q_EMIT snapshotChanged();
}

void CodexQuotaProbe::fail(const QString &statusCode, const QString &message)
{
    CodexQuotaSnapshot snapshot = m_snapshot;
    snapshot.status = QStringLiteral("error");
    snapshot.statusCode = statusCode.isEmpty() || statusCode == QStringLiteral("0") ? QStringLiteral("local") : statusCode;
    snapshot.error = message;
    snapshot.lastUpdate = QDateTime::currentDateTimeUtc();
    finish(snapshot);
}

CodexQuotaProbe::Credentials CodexQuotaProbe::loadCredentials(QString *error) const
{
    QFile file(authPath());
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("could not read OpenCode auth file: %1").arg(file.errorString());
        return {};
    }

    const auto document = QJsonDocument::fromJson(file.readAll());
    const auto openai = document.object().value(QStringLiteral("openai")).toObject();
    Credentials credentials;
    credentials.accessToken = openai.value(QStringLiteral("access")).toString().trimmed();
    credentials.accountId = openai.value(QStringLiteral("accountId")).toString().trimmed();
    if (credentials.accessToken.isEmpty()) {
        *error = QStringLiteral("missing OpenCode OpenAI access token");
    }
    return credentials;
}

QString CodexQuotaProbe::authPath() const
{
    const auto overridePath = qEnvironmentVariable("OPENCODE_AUTH_PATH");
    if (!overridePath.isEmpty()) {
        return overridePath;
    }

    const auto dataHome = qEnvironmentVariable("XDG_DATA_HOME", QDir::homePath() + QStringLiteral("/.local/share"));
    return dataHome + QStringLiteral("/opencode/auth.json");
}

QString CodexQuotaProbe::configuredModel() const
{
    return qEnvironmentVariable("OPENCODE_CODEX_QUOTA_MODEL").trimmed();
}

QString CodexQuotaProbe::firstModelFromResponse(const QByteArray &data, QString *error) const
{
    const auto document = QJsonDocument::fromJson(data);
    const auto models = document.object().value(QStringLiteral("models")).toArray();
    for (const auto &entry : models) {
        const auto slug = entry.toObject().value(QStringLiteral("slug")).toString().trimmed();
        if (!slug.isEmpty()) {
            return slug;
        }
    }
    *error = QStringLiteral("no supported Codex models returned for this account");
    return {};
}

int CodexQuotaProbe::headerPercent(QNetworkReply *reply, const QByteArray &name) const
{
    bool ok = false;
    const auto value = headerString(reply, name).toDouble(&ok);
    if (!ok) {
        return -1;
    }
    const auto normalized = value >= 0.0 && value <= 1.0 ? value * 100.0 : value;
    return std::clamp(qRound(normalized), 0, 100);
}

int CodexQuotaProbe::headerInt(QNetworkReply *reply, const QByteArray &name) const
{
    bool ok = false;
    const auto value = headerString(reply, name).toDouble(&ok);
    return ok ? qMax(0, qRound(value)) : -1;
}

QString CodexQuotaProbe::headerString(QNetworkReply *reply, const QByteArray &name) const
{
    for (const auto &header : reply->rawHeaderList()) {
        if (header.compare(name, Qt::CaseInsensitive) == 0) {
            return QString::fromUtf8(reply->rawHeader(header)).trimmed();
        }
    }
    return {};
}

int CodexQuotaProbe::totalTokensFromSse(const QByteArray &data) const
{
    const auto lines = data.split('\n');
    for (const auto &line : lines) {
        if (!line.startsWith("data:")) {
            continue;
        }
        const auto document = QJsonDocument::fromJson(line.mid(5).trimmed());
        const auto object = document.object();
        auto usage = object.value(QStringLiteral("usage")).toObject();
        if (usage.isEmpty()) {
            usage = object.value(QStringLiteral("response")).toObject().value(QStringLiteral("usage")).toObject();
        }
        const auto total = usage.value(QStringLiteral("total_tokens")).toInt(-1);
        if (total >= 0) {
            return total;
        }
    }
    return -1;
}

QString CodexQuotaProbe::healthLabel(int primary, int secondary) const
{
    const auto maxUsed = qMax(primary, secondary);
    if (maxUsed < 0) {
        return QStringLiteral("unknown");
    }
    if (maxUsed >= 95) {
        return QStringLiteral("critical");
    }
    if (maxUsed >= 80) {
        return QStringLiteral("warn");
    }
    return QStringLiteral("ok");
}
