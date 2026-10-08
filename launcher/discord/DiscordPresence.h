#pragma once

#include <QString>

class MinecraftInstance;

class DiscordPresence
{
public:
    DiscordPresence();
    ~DiscordPresence();

    bool initialize();
    void shutdown();

    bool setLauncherActivity();

    bool setActivity(
        const QString& version,
        const QString& mode,
        const QString& assetKey
    );

    bool setMinecraftActivity(MinecraftInstance* instance);

    void clearActivity();

    bool isConnected() const;

private:
    bool m_initialized = false;
    qint64 m_startTime = 0;
};