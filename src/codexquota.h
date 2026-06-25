#pragma once

#include <QObject>
#include <QDateTime>
#include <QNetworkAccessManager>

struct CodexQuotaSnapshot {
    QString status = QStringLiteral("unknown");
    QString statusCode;
    QString plan;
    QString profile;
    int primaryUsedPercent = -1;
    int secondaryUsedPercent = -1;
    int primaryResetSeconds = -1;
    int secondaryResetSeconds = -1;
    int primaryWindowMinutes = -1;
    int secondaryWindowMinutes = -1;
    int probeTokens = -1;
    QString error;
    QDateTime lastUpdate;
};

class CodexQuotaProbe : public QObject
{
    Q_OBJECT

public:
    struct Credentials {
        QString accessToken;
        QString accountId;
    };

    explicit CodexQuotaProbe(QObject *parent = nullptr);

    const CodexQuotaSnapshot &snapshot() const;
    bool isRefreshing() const;
    void refresh();

Q_SIGNALS:
    void snapshotChanged();

private:
    void fail(const QString &statusCode, const QString &message);
    void requestModels(const Credentials &credentials);
    void requestQuota(const Credentials &credentials, const QString &model);
    void finish(CodexQuotaSnapshot snapshot);

    Credentials loadCredentials(QString *error) const;
    QString authPath() const;
    QString configuredModel() const;
    QString firstModelFromResponse(const QByteArray &data, QString *error) const;
    int headerPercent(QNetworkReply *reply, const QByteArray &name) const;
    int headerInt(QNetworkReply *reply, const QByteArray &name) const;
    QString headerString(QNetworkReply *reply, const QByteArray &name) const;
    int totalTokensFromSse(const QByteArray &data) const;
    QString healthLabel(int primary, int secondary) const;

    QNetworkAccessManager m_network;
    CodexQuotaSnapshot m_snapshot;
    bool m_refreshing = false;
};
