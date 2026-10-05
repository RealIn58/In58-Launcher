#include "ClientBranding.h"

#ifdef Q_OS_WIN

#include <windows.h>

#include <QCoreApplication>
#include <QDir>
#include <QString>
#include <QDebug>

ClientBranding* ClientBranding::s_instance = nullptr;

ClientBranding::ClientBranding()
{
    m_timer.setInterval(100);

    loadIcon();

    QObject::connect(
        &m_timer,
        &QTimer::timeout,
        [this]()
        {
            tryApply();
        }
    );
}

ClientBranding::~ClientBranding()
{
    stop();
    uninstallEventHook();
    destroyIcon();

    if (s_instance == this)
        s_instance = nullptr;
}

void ClientBranding::start(qint64 processId)
{
    if (processId <= 0)
        return;

    m_processIds.insert(processId);

    if (!m_icon)
        loadIcon();

    if (!m_eventHook)
        installEventHook();

    if (!m_timer.isActive())
        m_timer.start();

    tryApply();
}

void ClientBranding::stop(qint64 processId)
{
    m_processIds.remove(processId);

    if (m_processIds.isEmpty())
    {
        m_timer.stop();
        uninstallEventHook();
    }
}

void ClientBranding::stop()
{
    m_timer.stop();
    m_processIds.clear();
    uninstallEventHook();
}

void ClientBranding::installEventHook()
{
    if (m_eventHook)
        return;

    s_instance = this;

    m_eventHook = SetWinEventHook(
        EVENT_OBJECT_NAMECHANGE,
        EVENT_OBJECT_NAMECHANGE,
        nullptr,
        &ClientBranding::winEventProc,
        0,
        0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
    );

    if (!m_eventHook)
    {
        qDebug()
            << "ClientBranding: Failed to install WinEventHook:"
            << GetLastError();
    }
}

void ClientBranding::uninstallEventHook()
{
    if (!m_eventHook)
        return;

    UnhookWinEvent(m_eventHook);
    m_eventHook = nullptr;
}

void CALLBACK ClientBranding::winEventProc(
    HWINEVENTHOOK,
    DWORD,
    HWND hwnd,
    LONG objectId,
    LONG childId,
    DWORD,
    DWORD
)
{
    if (!s_instance)
        return;

    if (!hwnd)
        return;

    if (objectId != OBJID_WINDOW)
        return;

    if (childId != CHILDID_SELF)
        return;

    if (!s_instance->isTrackedProcess(hwnd))
        return;

    s_instance->applyTitle(hwnd);
}

bool ClientBranding::isTrackedProcess(HWND hwnd) const
{
    DWORD processId = 0;

    GetWindowThreadProcessId(
        hwnd,
        &processId
    );

    if (processId == 0)
        return false;

    return m_processIds.contains(
        static_cast<qint64>(processId)
    );
}

bool ClientBranding::loadIcon()
{
    if (m_icon)
        return true;

    const QString iconPath =
        QDir(
            QCoreApplication::applicationDirPath()
        ).filePath(
            QStringLiteral("../launcher/resources/In58Client.ico")
        );

    m_icon = static_cast<HICON>(
        LoadImageW(
            nullptr,
            reinterpret_cast<LPCWSTR>(iconPath.utf16()),
            IMAGE_ICON,
            32,
            32,
            LR_LOADFROMFILE
        )
    );

    if (!m_icon)
    {
        qDebug()
            << "ClientBranding: Failed to load icon:"
            << iconPath
            << "Error:"
            << GetLastError();

        return false;
    }

    qDebug()
        << "ClientBranding: Icon loaded:"
        << iconPath;

    return true;
}

void ClientBranding::destroyIcon()
{
    if (!m_icon)
        return;

    DestroyIcon(m_icon);
    m_icon = nullptr;
}

void ClientBranding::tryApply()
{
    if (m_processIds.isEmpty())
    {
        m_timer.stop();
        return;
    }

    if (!m_icon)
        loadIcon();

    const auto processIds = m_processIds;

    for (const qint64 processId : processIds)
    {
        applyToProcess(processId);
    }
}

void ClientBranding::applyToProcess(qint64 processId)
{
    const DWORD targetProcessId =
        static_cast<DWORD>(processId);

    struct SearchData
    {
        DWORD processId;
        HWND window;
    };

    SearchData data{
        targetProcessId,
        nullptr
    };

    EnumWindows(
        [](HWND hwnd, LPARAM parameter) -> BOOL
        {
            auto* data =
                reinterpret_cast<SearchData*>(parameter);

            DWORD processId = 0;

            GetWindowThreadProcessId(
                hwnd,
                &processId
            );

            if (processId != data->processId)
                return TRUE;

            if (!IsWindowVisible(hwnd))
                return TRUE;

            if (GetWindow(hwnd, GW_OWNER) != nullptr)
                return TRUE;

            data->window = hwnd;

            return FALSE;
        },
        reinterpret_cast<LPARAM>(&data)
    );

    if (!data.window)
    {
        HANDLE process = OpenProcess(
            PROCESS_QUERY_LIMITED_INFORMATION,
            FALSE,
            targetProcessId
        );

        if (!process)
        {
            m_processIds.remove(processId);
        }
        else
        {
            CloseHandle(process);
        }

        return;
    }

    applyTitle(data.window);

    if (m_icon)
    {
        HICON currentBig =
            reinterpret_cast<HICON>(
                SendMessageW(
                    data.window,
                    WM_GETICON,
                    ICON_BIG,
                    0
                )
            );

        HICON currentSmall =
            reinterpret_cast<HICON>(
                SendMessageW(
                    data.window,
                    WM_GETICON,
                    ICON_SMALL,
                    0
                )
            );

        HICON currentSmall2 =
            reinterpret_cast<HICON>(
                SendMessageW(
                    data.window,
                    WM_GETICON,
                    ICON_SMALL2,
                    0
                )
            );

        if (currentBig != m_icon)
        {
            SendMessageW(
                data.window,
                WM_SETICON,
                ICON_BIG,
                reinterpret_cast<LPARAM>(m_icon)
            );
        }

        if (currentSmall != m_icon)
        {
            SendMessageW(
                data.window,
                WM_SETICON,
                ICON_SMALL,
                reinterpret_cast<LPARAM>(m_icon)
            );
        }

        if (currentSmall2 != m_icon)
        {
            SendMessageW(
                data.window,
                WM_SETICON,
                ICON_SMALL2,
                reinterpret_cast<LPARAM>(m_icon)
            );
        }
    }
}

void ClientBranding::applyTitle(HWND hwnd)
{
    if (!hwnd)
        return;

    wchar_t title[1024]{};

    const int length =
        GetWindowTextW(
            hwnd,
            title,
            static_cast<int>(
                sizeof(title) / sizeof(title[0])
            )
        );

    if (length <= 0)
        return;

    const QString originalTitle =
        QString::fromWCharArray(
            title,
            length
        );

    QString currentTitle = originalTitle;

    if (currentTitle == QStringLiteral("Minecraft"))
    {
        currentTitle =
            QStringLiteral("In58 Client");
    }
    else if (
        currentTitle.startsWith(
            QStringLiteral("Minecraft*")
        )
    )
    {
        currentTitle.replace(
            0,
            QStringLiteral("Minecraft*").size(),
            QStringLiteral("In58 Client")
        );
    }
    else if (
        currentTitle.startsWith(
            QStringLiteral("Minecraft ")
        )
    )
    {
        currentTitle.replace(
            0,
            QStringLiteral("Minecraft").size(),
            QStringLiteral("In58 Client")
        );
    }

    if (currentTitle == originalTitle)
        return;

    SetWindowTextW(
        hwnd,
        reinterpret_cast<LPCWSTR>(
            currentTitle.utf16()
        )
    );
}

#else

ClientBranding::ClientBranding() = default;

ClientBranding::~ClientBranding() = default;

void ClientBranding::start(qint64)
{
}

void ClientBranding::stop(qint64)
{
}

void ClientBranding::stop()
{
}

#endif