#include "DiscordPresence.h"

#include <QDateTime>

#include <discord_rpc.h>

#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "modplatform/ModIndex.h"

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

bool DiscordPresence::setMinecraftActivity(MinecraftInstance* instance)
{
    if (!m_initialized || instance == nullptr) {
        return false;
    }

    QString version =
        instance
            ->getPackProfile()
            ->getComponentVersion(
                "net.minecraft"
            );

    QString assetKey =
        QStringLiteral(
            "minecraft_running"
        );

    QString loader =
        QStringLiteral(
            "Unknown"
        );

    const auto loaders =
        instance
            ->getPackProfile()
            ->getModLoadersList();

    const bool hasNeoForge =
        loaders.contains(
            ModPlatform::NeoForge
        );

    const bool hasForge =
        loaders.contains(
            ModPlatform::Forge
        );

    const bool hasLiteLoader =
        loaders.contains(
            ModPlatform::LiteLoader
        );

    const bool hasFabric =
        loaders.contains(
            ModPlatform::Fabric
        );

    const bool hasQuilt =
        loaders.contains(
            ModPlatform::Quilt
        );

    if (loaders.isEmpty()) {

        loader =
            QStringLiteral(
                "Vanilla"
            );

    } else if (
        hasLiteLoader
        && hasForge
    ) {

        loader =
            QStringLiteral(
                "LiteLoader + Forge"
            );

        assetKey =
            QStringLiteral(
                "minecraft_running_liteloader_forge"
            );

    } else if (hasNeoForge) {

        loader =
            QStringLiteral(
                "NeoForge"
            );

        assetKey =
            QStringLiteral(
                "minecraft_running_neoforge"
            );

    } else if (hasQuilt) {

        loader =
            QStringLiteral(
                "Quilt"
            );

        assetKey =
            QStringLiteral(
                "minecraft_running_quiltmc"
            );

    } else if (hasFabric) {

        loader =
            QStringLiteral(
                "Fabric"
            );

        assetKey =
            QStringLiteral(
                "minecraft_running_fabric"
            );

    } else if (hasForge) {

        loader =
            QStringLiteral(
                "Forge"
            );

        assetKey =
            QStringLiteral(
                "minecraft_running_forge"
            );

    } else if (hasLiteLoader) {

        loader =
            QStringLiteral(
                "LiteLoader"
            );

        assetKey =
            QStringLiteral(
                "minecraft_running_liteloader"
            );
    }

    return setActivity(
        version,
        loader,
        assetKey
    );
}

void DiscordPresence::clearActivity()
{
    setLauncherActivity();
}

bool DiscordPresence::isConnected() const
{
    return m_initialized;
}