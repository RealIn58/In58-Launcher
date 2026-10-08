#include "ClientBranding.h"

#ifdef Q_OS_WIN

#include <QCoreApplication>
#include <QDir>
#include <QDebug>

ClientBranding& ClientBranding::instance()
{
    static ClientBranding instance;
    return instance;
}

ClientBranding::ClientBranding()
{
    m_timer.setInterval(100);

    QObject::connect(
        &m_timer,
        &QTimer::timeout,
        [this]()
        {
            update();
        }
    );
}

ClientBranding::~ClientBranding()
{
    stopInternal();
    destroyIcon();
}

void ClientBranding::start(qint64 processId)
{
    instance().startInternal(processId);
}

void ClientBranding::stop(qint64 processId)
{
    instance().stopInternal(processId);
}

void ClientBranding::stop()
{
    instance().stopInternal();
}

void ClientBranding::startInternal(qint64 processId)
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

    update();
}

void ClientBranding::stopInternal(qint64 processId)
{
    if (processId > 0)
        m_processIds.remove(processId);

    if (m_processIds.isEmpty())
    {
        m_timer.stop();
        uninstallEventHook();
    }
}

void ClientBranding::stopInternal()
{
    m_timer.stop();
    m_processIds.clear();
    uninstallEventHook();
}

void ClientBranding::update()
{
    if (m_processIds.isEmpty())
    {
        m_timer.stop();
        uninstallEventHook();
        return;
    }

    if (!m_icon)
        loadIcon();

    const auto processIds = m_processIds;

    for (const qint64 processId : processIds)
    {
        HANDLE process = OpenProcess(
            PROCESS_QUERY_LIMITED_INFORMATION,
            FALSE,
            static_cast<DWORD>(processId)
        );

        if (!process)
        {
            m_processIds.remove(processId);
            continue;
        }

        CloseHandle(process);

        applyToProcess(processId);
    }

    if (m_processIds.isEmpty())
    {
        m_timer.stop();
        uninstallEventHook();
    }
}

void ClientBranding::applyToProcess(qint64 processId)
{
    struct SearchData
    {
        DWORD processId;
        HWND window;
    };

    SearchData data{
        static_cast<DWORD>(processId),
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
        return;

    applyToWindow(data.window);
}

void ClientBranding::applyToWindow(HWND hwnd)
{
    if (!hwnd)
        return;

    applyTitle(hwnd);

    if (!m_icon)
        return;

    SendMessageW(
        hwnd,
        WM_SETICON,
        ICON_BIG,
        reinterpret_cast<LPARAM>(m_icon)
    );

    SendMessageW(
        hwnd,
        WM_SETICON,
        ICON_SMALL,
        reinterpret_cast<LPARAM>(m_icon)
    );

    SendMessageW(
        hwnd,
        WM_SETICON,
        ICON_SMALL2,
        reinterpret_cast<LPARAM>(m_icon)
    );
}

void ClientBranding::applyTitle(HWND hwnd)
{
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
        currentTitle = QStringLiteral("In58 Client");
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

void ClientBranding::installEventHook()
{
    if (m_eventHook)
        return;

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
    auto& branding = instance();

    if (!hwnd)
        return;

    if (objectId != OBJID_WINDOW)
        return;

    if (childId != CHILDID_SELF)
        return;

    if (!branding.isTrackedProcess(hwnd))
        return;

    branding.applyTitle(hwnd);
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

#else

ClientBranding& ClientBranding::instance()
{
    static ClientBranding instance;
    return instance;
}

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