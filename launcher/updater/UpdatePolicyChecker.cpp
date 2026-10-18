#include "UpdatePolicyChecker.h"

#include "Version.h"

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

namespace {
const QUrl POLICY_URL(
    QStringLiteral(
        "https://raw.githubusercontent.com/"
        "RealIn58/In58-Launcher/update-policy/update-policy.json"));

constexpr int CHECK_INTERVAL_MS = 10 * 60 * 1000;
constexpr int REQUEST_TIMEOUT_MS = 15000;

bool isValidVersionString(const QString& version)
{
    static const QRegularExpression pattern(
        QStringLiteral(
            R"(^\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$)"));

    return pattern.match(version).hasMatch();
}

bool isValidReleaseTag(const QString& tag)
{
    static const QRegularExpression pattern(
        QStringLiteral(
            R"(^[0-9A-Za-z][0-9A-Za-z._+-]*$)"));

    return !tag.isEmpty()
        && tag.size() <= 128
        && pattern.match(tag).hasMatch();
}
}

UpdatePolicyChecker::UpdatePolicyChecker(
    const QString& currentVersion,
    QObject* parent)
    : QObject(parent),
      m_currentVersion(currentVersion)
{
    m_checkTimer.setInterval(CHECK_INTERVAL_MS);

    m_requestTimeout.setSingleShot(true);
    m_requestTimeout.setInterval(REQUEST_TIMEOUT_MS);

    connect(
        &m_checkTimer,
        &QTimer::timeout,
        this,
        &UpdatePolicyChecker::checkNow);

    connect(
        &m_requestTimeout,
        &QTimer::timeout,
        this,
        [this]() {
            if (m_reply) {
                qWarning() << "Update policy request timed out.";
                m_reply->abort();
            }
        });
}

void UpdatePolicyChecker::start()
{
    if (!m_checkTimer.isActive()) {
        m_checkTimer.start();
    }

    checkNow();
}

void UpdatePolicyChecker::checkNow()
{
    if (m_reply) {
        return;
    }

    QNetworkRequest request(POLICY_URL);

    request.setHeader(
        QNetworkRequest::UserAgentHeader,
        QStringLiteral("In58Launcher"));

    request.setAttribute(
        QNetworkRequest::RedirectPolicyAttribute,
        QNetworkRequest::NoLessSafeRedirectPolicy);

    m_reply = m_network.get(request);

    connect(
        m_reply,
        &QNetworkReply::finished,
        this,
        [this]() {
            QNetworkReply* reply = m_reply;

            m_requestTimeout.stop();
            m_reply = nullptr;

            if (reply) {
                handleReply(reply);
                reply->deleteLater();
            }
        });

    m_requestTimeout.start();
}

void UpdatePolicyChecker::handleReply(QNetworkReply* reply)
{
    if (reply->error() != QNetworkReply::NoError) {
        const QString reason = reply->errorString();

        qWarning() << "Update policy request failed:" << reason;
        emit checkFailed(reason);
        return;
    }

    const QByteArray data = reply->readAll();

    QJsonParseError parseError;

    const QJsonDocument document =
        QJsonDocument::fromJson(data, &parseError);

    if (parseError.error != QJsonParseError::NoError
        || !document.isObject()) {
        emit checkFailed(
            QStringLiteral("Invalid update policy JSON."));
        return;
    }

    const QJsonObject object = document.object();

    const QJsonValue schemaValue =
        object.value(QStringLiteral("schemaVersion"));

    const QJsonValue versionValue =
        object.value(QStringLiteral("latestVersion"));

    const QJsonValue tagValue =
        object.value(QStringLiteral("releaseTag"));

    const QJsonValue typeValue =
        object.value(QStringLiteral("updateType"));

    const QJsonValue urlValue =
        object.value(QStringLiteral("releaseUrl"));

    const QJsonValue enabledValue =
        object.value(QStringLiteral("enabled"));

    if (!schemaValue.isDouble()
        || schemaValue.toInt(-1) != 1
        || !versionValue.isString()
        || !tagValue.isString()
        || !typeValue.isString()
        || !urlValue.isString()
        || !enabledValue.isBool()) {
        emit checkFailed(
            QStringLiteral("Missing or invalid policy fields."));
        return;
    }

    const QString latestVersionString =
        versionValue.toString().trimmed();

    const QString releaseTag =
        tagValue.toString().trimmed();

    const QString updateType =
        typeValue.toString().trimmed();

    const QUrl releaseUrl(urlValue.toString().trimmed());

    if (!isValidVersionString(latestVersionString)
        || !isValidVersionString(m_currentVersion)) {
        emit checkFailed(
            QStringLiteral("Invalid launcher version format."));
        return;
    }

    if (!isValidReleaseTag(releaseTag)) {
        emit checkFailed(
            QStringLiteral("Invalid release tag."));
        return;
    }

    if (updateType != QStringLiteral("optional")
        && updateType != QStringLiteral("recommended")
        && updateType != QStringLiteral("mandatory")) {
        emit checkFailed(
            QStringLiteral("Unknown update type."));
        return;
    }

    if (!releaseUrl.isValid()
        || releaseUrl.scheme() != QStringLiteral("https")
        || releaseUrl.host().isEmpty()) {
        emit checkFailed(
            QStringLiteral("Invalid release URL."));
        return;
    }

    if (!enabledValue.toBool()) {
        emit policyDisabled();
        return;
    }

    const Version currentVersion(m_currentVersion);
    const Version latestVersion(latestVersionString);

    const bool updateAvailable =
        latestVersion > currentVersion;

    emit policyChecked(
        latestVersionString,
        releaseTag,
        updateType,
        releaseUrl,
        updateAvailable);
}