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
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include <iostream>
#include <exception>
#include <QMessageBox>
#include <QDebug>

#include "Application.h"

#if defined Q_OS_WIN32
#include "console/WindowsConsole.h"
#include <windows.h>
#endif

void customMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
    QString logMessage;
    switch (type) {
        case QtDebugMsg:
            logMessage = QString("Debug: %1").arg(msg);
            break;
        case QtInfoMsg:
            logMessage = QString("Info: %1").arg(msg);
            break;
        case QtWarningMsg:
            logMessage = QString("Warning: %1").arg(msg);
            break;
        case QtCriticalMsg:
            logMessage = QString("Critical: %1").arg(msg);
            break;
        case QtFatalMsg:
            logMessage = QString("Fatal: %1").arg(msg);
            break;
    }
    
    if (context.file) {
        logMessage += QString(" (File: %1, Line: %2)").arg(context.file).arg(context.line);
    }
    if (context.function) {
        logMessage += QString(" (Function: %1)").arg(context.function);
    }
    
    std::cerr << qPrintable(logMessage) << std::endl;
    
    if (type == QtFatalMsg) {
        QMessageBox::critical(nullptr, "Fatal Error", logMessage);
        std::abort();
    }
}

#if defined Q_OS_WIN32
LONG WINAPI ExceptionHandler(EXCEPTION_POINTERS* exceptionInfo)
{
    std::cerr << "Windows Exception occurred:" << std::endl;
    std::cerr << "Exception Code: 0x" << std::hex << exceptionInfo->ExceptionRecord->ExceptionCode << std::endl;
    std::cerr << "Exception Address: 0x" << exceptionInfo->ExceptionRecord->ExceptionAddress << std::endl;
    
    QString errorMsg = QString("Windows Exception occurred:\nCode: 0x%1\nAddress: 0x%2")
                          .arg(exceptionInfo->ExceptionRecord->ExceptionCode, 0, 16)
                          .arg(reinterpret_cast<quintptr>(exceptionInfo->ExceptionRecord->ExceptionAddress), 0, 16);
    
    QMessageBox::critical(nullptr, "Windows Exception", errorMsg);
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

int main(int argc, char* argv[])
{
#if defined Q_OS_WIN32
    // used on Windows to attach the standard IO streams
    console::WindowsConsoleGuard _consoleGuard;
    // Install Windows exception handler
    SetUnhandledExceptionFilter(ExceptionHandler);
#endif

    // Install Qt message handler
    qInstallMessageHandler(customMessageHandler);

    try {
        // initialize Qt
        Application app(argc, argv);
        switch (app.status()) {
            case Application::StartingUp:
            case Application::Initialized: {
                Q_INIT_RESOURCE(multimc);
                Q_INIT_RESOURCE(backgrounds);
                Q_INIT_RESOURCE(documents);
                Q_INIT_RESOURCE(In58Launcher);

                Q_INIT_RESOURCE(flat_white);

                Q_INIT_RESOURCE(shaders);
                return app.exec();
            }
            case Application::Failed:
                return 1;
            case Application::Succeeded:
                return 0;
            default:
                return -1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Unhandled C++ exception: " << e.what() << std::endl;
        QMessageBox::critical(nullptr, "Unhandled Exception", 
                            QString("Unhandled C++ exception occurred:\n%1").arg(e.what()));
        return 1;
    } catch (...) {
        std::cerr << "Unknown unhandled exception occurred" << std::endl;
        QMessageBox::critical(nullptr, "Unknown Exception", 
                            "Unknown unhandled exception occurred");
        return 1;
    }
}
