#include "DiscordPresence.h"

#include <QDateTime>

#include <discord_rpc.h>

namespace
{
constexpr const char* CLIENT_ID = "1550532686572159009";
}

DiscordPresence::DiscordPresence() = default;

DiscordPresence::~DiscordPresence()
{
    shutdown();
}

bool DiscordPresence::initialize()
{
    if (m_initialized) {
        return true;
    }

    if (m_startTime == 0) {
        m_startTime = QDateTime::currentSecsSinceEpoch();
    }

    DiscordEventHandlers handlers{};

    Discord_Initialize(
        CLIENT_ID,
        &handlers,
        1,
        nullptr
    );

    m_initialized = true;

    Discord_RunCallbacks();

    return true;
}

void DiscordPresence::shutdown()
{
    if (!m_initialized) {
        return;
    }

    Discord_ClearPresence();
    Discord_Shutdown();

    m_initialized = false;
}

bool DiscordPresence::setLauncherActivity()
{
    if (!m_initialized) {
        return false;
    }

    Discord_RunCallbacks();

    DiscordRichPresence presence{};

    presence.startTimestamp = m_startTime;
    presence.instance = 1;

    Discord_UpdatePresence(&presence);

    return true;
}

bool DiscordPresence::setActivity(
    const QString& version,
    const QString& loader,
    const QString& assetKey
)
{
    if (!m_initialized) {
        return false;
    }

    Discord_RunCallbacks();

    const QByteArray details =
        QStringLiteral("Playing Minecraft (%1)")
            .arg(loader)
            .toUtf8();

    const QByteArray state =
        QStringLiteral("In58 Client %1")
            .arg(version)
            .toUtf8();

    const QByteArray asset =
        assetKey.toUtf8();

    DiscordRichPresence presence{};

    presence.details = details.constData();
    presence.state = state.constData();
    presence.startTimestamp = m_startTime;
    presence.instance = 1;

    if (!asset.isEmpty()) {
        presence.largeImageKey = asset.constData();
        presence.largeImageText = "Minecraft";
    }

    Discord_UpdatePresence(&presence);

    return true;
}

void DiscordPresence::clearActivity()
{
    setLauncherActivity();
}

bool DiscordPresence::isConnected() const
{
    return m_initialized;
}