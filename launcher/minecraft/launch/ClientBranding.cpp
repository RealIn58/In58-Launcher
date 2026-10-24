#include "ClientBranding.h"

#ifdef Q_OS_WIN
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>

#include <objbase.h>
#include <propkey.h>
#include <propvarutil.h>
#include <propsys.h>
#include <shobjidl.h>

namespace {
constexpr wchar_t kAppUserModelId[] = L"EnrichedStudio.In58Launcher.Minecraft";
constexpr UINT kMessageTimeoutMs = 80;

bool setWindowIconIfNeeded(HWND hwnd, UINT type, HICON icon)
{
    DWORD_PTR current = 0;
    if (SendMessageTimeoutW(hwnd, WM_GETICON, type, 0,
            SMTO_ABORTIFHUNG | SMTO_BLOCK, kMessageTimeoutMs, &current)
        && reinterpret_cast<HICON>(current) == icon)
        return true;

    DWORD_PTR previous = 0;
    return SendMessageTimeoutW(hwnd, WM_SETICON, type,
        reinterpret_cast<LPARAM>(icon),
        SMTO_ABORTIFHUNG | SMTO_BLOCK, kMessageTimeoutMs, &previous) != 0;
}

void setClassIconIfNeeded(HWND hwnd, int index, HICON icon)
{
    SetLastError(ERROR_SUCCESS);
    const ULONG_PTR current = GetClassLongPtrW(hwnd, index);
    if (current != 0 && reinterpret_cast<HICON>(current) == icon)
        return;

    if (current == 0 && GetLastError() != ERROR_SUCCESS)
        return;

    SetLastError(ERROR_SUCCESS);
    SetClassLongPtrW(hwnd, index, reinterpret_cast<LONG_PTR>(icon));
}

HRESULT setStringProperty(IPropertyStore* store, REFPROPERTYKEY key, const QString& value)
{
    PROPVARIANT variant;
    PropVariantInit(&variant);
    HRESULT hr = InitPropVariantFromString(
        reinterpret_cast<PCWSTR>(value.utf16()), &variant);
    if (SUCCEEDED(hr))
        hr = store->SetValue(key, variant);
    PropVariantClear(&variant);
    return hr;
}
} // namespace

ClientBranding& ClientBranding::instance()
{
    static ClientBranding instance;
    return instance;
}

ClientBranding::ClientBranding()
{
    m_timer.setInterval(250);
    QObject::connect(&m_timer, &QTimer::timeout, [this] { update(); });
}

ClientBranding::~ClientBranding()
{
    stopInternal();
    destroyIcon();
}

void ClientBranding::start(qint64 processId) { instance().startInternal(processId); }
void ClientBranding::stop(qint64 processId) { instance().stopInternal(processId); }
void ClientBranding::stop() { instance().stopInternal(); }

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
    if (m_processIds.isEmpty()) {
        m_timer.stop();
        uninstallEventHook();
        m_shellPropertyWindows.clear();
    }
}

void ClientBranding::stopInternal()
{
    m_timer.stop();
    m_processIds.clear();
    m_shellPropertyWindows.clear();
    uninstallEventHook();
}

void ClientBranding::update()
{
    if (m_processIds.isEmpty()) {
        m_timer.stop();
        uninstallEventHook();
        m_shellPropertyWindows.clear();
        return;
    }
    if (!m_icon && !loadIcon())
        return;

    const auto processIds = m_processIds;
    for (const qint64 processId : processIds) {
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
                                     static_cast<DWORD>(processId));
        if (!process) {
            m_processIds.remove(processId);
            continue;
        }
        CloseHandle(process);
        applyToProcess(processId);
    }

    for (auto it = m_shellPropertyWindows.begin(); it != m_shellPropertyWindows.end();) {
        if (!IsWindow(reinterpret_cast<HWND>(*it)))
            it = m_shellPropertyWindows.erase(it);
        else
            ++it;
    }

    if (m_processIds.isEmpty()) {
        m_timer.stop();
        uninstallEventHook();
        m_shellPropertyWindows.clear();
    }
}

void ClientBranding::applyToProcess(qint64 processId)
{
    struct SearchData { DWORD processId; ClientBranding* branding; };
    SearchData data{static_cast<DWORD>(processId), this};

    EnumWindows([](HWND hwnd, LPARAM parameter) -> BOOL {
        auto* data = reinterpret_cast<SearchData*>(parameter);
        DWORD windowProcessId = 0;
        GetWindowThreadProcessId(hwnd, &windowProcessId);
        if (windowProcessId != data->processId || !IsWindowVisible(hwnd)
            || GetWindow(hwnd, GW_OWNER) != nullptr)
            return TRUE;
        data->branding->applyToWindow(hwnd);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&data));
}

void ClientBranding::applyToWindow(HWND hwnd)
{
    if (!hwnd || !IsWindow(hwnd))
        return;
    applyTitle(hwnd);
    if (!m_icon)
        return;

    setWindowIconIfNeeded(hwnd, ICON_BIG, m_icon);
    setWindowIconIfNeeded(hwnd, ICON_SMALL, m_icon);
    setWindowIconIfNeeded(hwnd, ICON_SMALL2, m_icon);
    setClassIconIfNeeded(hwnd, GCLP_HICON, m_icon);
    setClassIconIfNeeded(hwnd, GCLP_HICONSM, m_icon);

    const quintptr key = reinterpret_cast<quintptr>(hwnd);
    if (!m_shellPropertyWindows.contains(key))
        applyShellProperties(hwnd);
}

void ClientBranding::applyShellProperties(HWND hwnd)
{
    if (!hwnd || !IsWindow(hwnd) || !m_icon)
        return;

    const HRESULT initHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool uninitialize = SUCCEEDED(initHr);
    if (FAILED(initHr) && initHr != RPC_E_CHANGED_MODE) {
        qDebug() << "ClientBranding: CoInitializeEx failed:" << Qt::hex
                 << static_cast<quint32>(initHr);
        return;
    }

    IPropertyStore* store = nullptr;
    HRESULT hr = SHGetPropertyStoreForWindow(hwnd, IID_PPV_ARGS(&store));
    if (FAILED(hr) || !store) {
        qDebug() << "ClientBranding: SHGetPropertyStoreForWindow failed:"
                 << Qt::hex << static_cast<quint32>(hr) << "HWND:" << hwnd;
        if (uninitialize)
            CoUninitialize();
        return;
    }

    const QString iconResource =
        QDir::toNativeSeparators(m_iconPath) + QStringLiteral(",0");
    const HRESULT iconHr = setStringProperty(
        store, PKEY_AppUserModel_RelaunchIconResource, iconResource);
    const HRESULT idHr = setStringProperty(
        store, PKEY_AppUserModel_ID, QString::fromWCharArray(kAppUserModelId));
    const HRESULT commitHr = store->Commit();
    store->Release();

    if (SUCCEEDED(iconHr) && SUCCEEDED(idHr) && SUCCEEDED(commitHr)) {
        m_shellPropertyWindows.insert(reinterpret_cast<quintptr>(hwnd));
        qDebug() << "ClientBranding: Shell icon properties applied. HWND:" << hwnd
                 << "AppUserModelID:" << QString::fromWCharArray(kAppUserModelId)
                 << "Icon:" << iconResource;
    } else {
        qDebug() << "ClientBranding: Shell property setup failed. HWND:" << hwnd
                 << "RelaunchIconResource:" << Qt::hex << static_cast<quint32>(iconHr)
                 << "AppUserModelID:" << static_cast<quint32>(idHr)
                 << "Commit:" << static_cast<quint32>(commitHr);
    }

    if (uninitialize)
        CoUninitialize();
}

void ClientBranding::applyTitle(HWND hwnd)
{
    wchar_t title[1024]{};
    const int length = GetWindowTextW(hwnd, title, static_cast<int>(sizeof(title) / sizeof(title[0])));
    if (length <= 0)
        return;

    const QString original = QString::fromWCharArray(title, length);
    QString current = original;
    if (current == QStringLiteral("Minecraft")) {
        current = QStringLiteral("In58 Client");
    } else if (current.startsWith(QStringLiteral("Minecraft*"))) {
        current.replace(0, QStringLiteral("Minecraft*").size(), QStringLiteral("In58 Client"));
    } else if (current.startsWith(QStringLiteral("Minecraft "))) {
        current.replace(0, QStringLiteral("Minecraft").size(), QStringLiteral("In58 Client"));
    }

    if (current != original)
        SetWindowTextW(hwnd, reinterpret_cast<LPCWSTR>(current.utf16()));
}

bool ClientBranding::loadIcon()
{
    if (m_icon)
        return true;

    m_iconPath = QDir(QCoreApplication::applicationDirPath()).filePath(
        QStringLiteral("../launcher/resources/In58Client.ico"));
    m_iconPath = QFileInfo(m_iconPath).absoluteFilePath();

    m_icon = static_cast<HICON>(LoadImageW(nullptr,
        reinterpret_cast<LPCWSTR>(m_iconPath.utf16()), IMAGE_ICON, 32, 32,
        LR_LOADFROMFILE));

    if (!m_icon) {
        qDebug() << "ClientBranding: Failed to load icon:" << m_iconPath
                 << "Error:" << GetLastError();
        return false;
    }
    qDebug() << "ClientBranding: Icon loaded:" << m_iconPath;
    return true;
}

void ClientBranding::destroyIcon()
{
    if (m_icon) {
        DestroyIcon(m_icon);
        m_icon = nullptr;
    }
}

void ClientBranding::installEventHook()
{
    if (m_eventHook)
        return;
    m_eventHook = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE,
        nullptr, &ClientBranding::winEventProc, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    if (!m_eventHook)
        qDebug() << "ClientBranding: Failed to install WinEventHook:" << GetLastError();
}

void ClientBranding::uninstallEventHook()
{
    if (m_eventHook) {
        UnhookWinEvent(m_eventHook);
        m_eventHook = nullptr;
    }
}

void CALLBACK ClientBranding::winEventProc(
    HWINEVENTHOOK, DWORD, HWND hwnd, LONG objectId, LONG childId, DWORD, DWORD)
{
    auto& branding = instance();
    if (!hwnd || objectId != OBJID_WINDOW || childId != CHILDID_SELF)
        return;
    if (branding.isTrackedProcess(hwnd))
        branding.applyTitle(hwnd);
}

bool ClientBranding::isTrackedProcess(HWND hwnd) const
{
    DWORD processId = 0;
    GetWindowThreadProcessId(hwnd, &processId);
    return processId != 0 && m_processIds.contains(static_cast<qint64>(processId));
}

#else

ClientBranding& ClientBranding::instance()
{
    static ClientBranding instance;
    return instance;
}
ClientBranding::ClientBranding() = default;
ClientBranding::~ClientBranding() = default;
void ClientBranding::start(qint64) {}
void ClientBranding::stop(qint64) {}
void ClientBranding::stop() {}

#endif
