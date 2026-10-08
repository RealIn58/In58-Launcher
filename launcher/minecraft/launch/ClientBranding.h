#pragma once

#include <QtGlobal>

#ifdef Q_OS_WIN
#include <QSet>
#include <QTimer>

#include <windows.h>
#endif

class ClientBranding
{
public:
    static void start(qint64 processId);
    static void stop(qint64 processId);
    static void stop();

private:
    ClientBranding();
    ~ClientBranding();

    ClientBranding(const ClientBranding&) = delete;
    ClientBranding& operator=(const ClientBranding&) = delete;

    static ClientBranding& instance();

#ifdef Q_OS_WIN
    QSet<qint64> m_processIds;
    QTimer m_timer;
    HICON m_icon = nullptr;
    HWINEVENTHOOK m_eventHook = nullptr;

    void startInternal(qint64 processId);
    void stopInternal(qint64 processId);
    void stopInternal();

    void update();
    void applyToProcess(qint64 processId);
    void applyToWindow(HWND hwnd);
    void applyTitle(HWND hwnd);

    bool loadIcon();
    void destroyIcon();

    void installEventHook();
    void uninstallEventHook();

    static void CALLBACK winEventProc(
        HWINEVENTHOOK hook,
        DWORD event,
        HWND hwnd,
        LONG objectId,
        LONG childId,
        DWORD eventThreadId,
        DWORD eventTime
    );

    bool isTrackedProcess(HWND hwnd) const;
#endif
};