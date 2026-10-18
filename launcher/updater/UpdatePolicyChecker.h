#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QUrl>

class QNetworkReply;

class UpdatePolicyChecker : public QObject {
    Q_OBJECT

public:
    explicit UpdatePolicyChecker(
        const QString& currentVersion,
        QObject* parent = nullptr);

    void start();
    void checkNow();

signals:
    void policyChecked(
        const QString& latestVersion,
        const QString& releaseTag,
        const QString& updateType,
        const QUrl& releaseUrl,
        bool updateAvailable);

    void policyDisabled();

    void checkFailed(const QString& reason);

private:
    void handleReply(QNetworkReply* reply);

    QString m_currentVersion;
    QNetworkAccessManager m_network;
    QTimer m_checkTimer;
    QTimer m_requestTimeout;
    QNetworkReply* m_reply = nullptr;
};