// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "LauncherPartLaunch.h"

#include <QRegularExpression>
#include <QStandardPaths>

#include "Application.h"
#include "Commandline.h"
#include "FileSystem.h"
#include "launch/LaunchTask.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "modplatform/ModIndex.h"

#ifdef Q_OS_WIN
#include "ClientBranding.h"
#endif

#ifdef Q_OS_LINUX
#include "gamemode_client.h"
#endif

LauncherPartLaunch::LauncherPartLaunch(LaunchTask* parent)
    : LaunchStep(parent)
    , m_process(parent->instance()->getJavaVersion().defaultsToUtf8()
                     ? QStringConverter::Utf8
                     : QStringConverter::System)
{
    if (parent->instance()->settings()->get("CloseAfterLaunch").toBool()) {
        static const QRegularExpression s_settingUser(
            ".*Setting user.+",
            QRegularExpression::CaseInsensitiveOption
        );

        std::shared_ptr<QMetaObject::Connection> connection{
            new QMetaObject::Connection
        };

        *connection =
            connect(
                &m_process,
                &LoggedProcess::log,
                this,
                [connection](
                    const QStringList& lines,
                    [[maybe_unused]] MessageLevel level
                ) {
                    qDebug() << lines;

                    if (lines.filter(s_settingUser).length() != 0) {
                        APPLICATION->closeAllWindows();
                        disconnect(*connection);
                    }
                }
            );
    }

    connect(
        &m_process,
        &LoggedProcess::log,
        this,
        &LauncherPartLaunch::logLines
    );

    connect(
        &m_process,
        &LoggedProcess::stateChanged,
        this,
        &LauncherPartLaunch::on_state
    );
}

void LauncherPartLaunch::executeTask()
{
    QString jarPath = APPLICATION->getJarPath("NewLaunch.jar");

    if (jarPath.isEmpty()) {
        const char* reason =
            QT_TR_NOOP(
                "Launcher library could not be found. Please check your installation."
            );

        emit logLine(tr(reason), MessageLevel::Fatal);
        emitFailed(tr(reason));
        return;
    }

    auto instance = m_parent->instance();

    QString legacyJarPath;

    if (
        instance->getLauncher() == "legacy"
        || instance->shouldApplyOnlineFixes()
    ) {
        legacyJarPath =
            APPLICATION->getJarPath("NewLaunchLegacy.jar");

        if (legacyJarPath.isEmpty()) {
            const char* reason =
                QT_TR_NOOP(
                    "Legacy launcher library could not be found. Please check your installation."
                );

            emit logLine(tr(reason), MessageLevel::Fatal);
            emitFailed(tr(reason));
            return;
        }
    }

    m_launchScript =
        instance->createLaunchScript(
            m_session,
            m_targetToJoin
        );

    QStringList args = instance->javaArguments();

    QString allArgs = args.join(" ");

    emit logLine(
        "Java arguments:\n  "
        + m_parent->censorPrivateInfo(allArgs)
        + "\n",
        MessageLevel::Launcher
    );

    auto javaPath =
        FS::ResolveExecutable(
            instance->settings()
                ->get("JavaPath")
                .toString()
        );

    m_process.setProcessEnvironment(
        instance->createLaunchEnvironment()
    );

    m_process.setDetachable(true);

    auto classPath = instance->getClassPath();

    classPath.prepend(jarPath);

    if (!legacyJarPath.isEmpty()) {
        classPath.prepend(legacyJarPath);
    }

    auto natPath = instance->getNativePath();

#ifdef Q_OS_WIN
    natPath = FS::getPathNameInLocal8bit(natPath);
#endif

    args << "-Djava.library.path=" + natPath;

    args << "-cp";

#ifdef Q_OS_WIN

    QStringList processed;

    for (auto& item : classPath) {
        processed << FS::getPathNameInLocal8bit(item);
    }

    args << processed.join(';');

#else

    args << classPath.join(':');

#endif

    args << "org.prismlauncher.EntryPoint";

    qDebug() << args.join(' ');

    QString wrapperCommandStr =
        instance->getWrapperCommand().trimmed();

    if (!wrapperCommandStr.isEmpty()) {
        wrapperCommandStr =
            m_parent->substituteVariables(
                wrapperCommandStr
            );

        auto wrapperArgs =
            Commandline::splitArgs(
                wrapperCommandStr
            );

        auto wrapperCommand =
            wrapperArgs.takeFirst();

        auto realWrapperCommand =
            QStandardPaths::findExecutable(
                wrapperCommand
            );

        if (realWrapperCommand.isEmpty()) {
            const char* reason =
                QT_TR_NOOP(
                    "The wrapper command \"%1\" couldn't be found."
                );

            emit logLine(
                QString(reason).arg(wrapperCommand),
                MessageLevel::Fatal
            );

            emitFailed(
                tr(reason).arg(wrapperCommand)
            );

            return;
        }

        emit logLine(
            "Wrapper command is:\n"
            + wrapperCommandStr
            + "\n\n",
            MessageLevel::Launcher
        );

        args.prepend(javaPath);

        m_process.start(
            wrapperCommand,
            wrapperArgs + args
        );

    } else {

        m_process.start(
            javaPath,
            args
        );
    }

#ifdef Q_OS_LINUX

    if (
        instance->settings()
            ->get("EnableFeralGamemode")
            .toBool()
        && APPLICATION->capabilities()
            & Application::SupportsGameMode
    ) {
        auto pid = m_process.processId();

        if (pid) {
            gamemode_request_start_for(pid);
        }
    }

#endif
}

void LauncherPartLaunch::on_state(
    LoggedProcess::State state
)
{
    switch (state) {

        case LoggedProcess::FailedToStart: {
            const char* reason =
                QT_TR_NOOP(
                    "Could not launch Minecraft: %1"
                );

            emit logLine(
                QString(reason).arg(
                    m_process.errorString()
                ),
                MessageLevel::Fatal
            );

            emitFailed(
                tr(reason).arg(
                    m_process.errorString()
                )
            );

            return;
        }

        case LoggedProcess::Aborted:
        case LoggedProcess::Crashed: {

#ifdef Q_OS_WIN
            m_clientBranding.stop();
#endif

            m_parent->setPid(-1);

            m_parent->instance()
                ->setMinecraftRunning(false);

            APPLICATION->discordPresence()
                .setLauncherActivity();

            emitFailed(
                tr("Game crashed.")
            );

            return;
        }

        case LoggedProcess::Finished: {

#ifdef Q_OS_WIN
            m_clientBranding.stop();
#endif

            auto instance =
                m_parent->instance();

            if (
                instance->settings()
                    ->get("CloseAfterLaunch")
                    .toBool()
            ) {
                APPLICATION->showMainWindow();
            }

            m_parent->setPid(-1);

            m_parent->instance()
                ->setMinecraftRunning(false);

            APPLICATION->discordPresence()
                .setLauncherActivity();

            auto exitCode =
                m_process.exitCode();

            if (exitCode != 0) {
                emitFailed(
                    tr("Game crashed.")
                );

                return;
            }

            emitSucceeded();

            break;
        }

        case LoggedProcess::Running: {

            const auto processId =
                m_process.processId();

            emit logLine(
                QString(
                    "Minecraft process ID: %1\n\n"
                ).arg(processId),
                MessageLevel::Launcher
            );

            m_parent->setPid(processId);

#ifdef Q_OS_WIN

            m_clientBranding.start(
                processId
            );

#endif

            m_process.write(
                m_launchScript.toUtf8()
            );

            mayProceed = true;

            emit readyForLaunch();

            break;
        }

        default:
            break;
    }
}

void LauncherPartLaunch::setWorkingDirectory(
    const QString& wd
)
{
    m_process.setWorkingDirectory(wd);
}

void LauncherPartLaunch::proceed()
{
    if (mayProceed) {

        auto instance =
            m_parent->instance();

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

        APPLICATION->discordPresence().setActivity(
            version,
            loader,
            assetKey
        );

        instance->setMinecraftRunning(
            true
        );

        QString launchString(
            "launch\n"
        );

        m_process.write(
            launchString.toUtf8()
        );

        mayProceed = false;
    }
}

bool LauncherPartLaunch::abort()
{
    if (mayProceed) {

        mayProceed = false;

        QString launchString(
            "abort\n"
        );

        m_process.write(
            launchString.toUtf8()
        );

    } else {

        auto state =
            m_process.state();

        if (
            state == LoggedProcess::Running
            || state == LoggedProcess::Starting
        ) {
            m_process.kill();
        }
    }

    return true;
}