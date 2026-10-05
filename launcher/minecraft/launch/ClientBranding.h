#pragma once

#include <QtGlobal>

#ifdef Q_OS_WIN
#include <QTimer>
#include <QSet>

#include <windows.h>
#endif

class ClientBranding
{
public:
    ClientBranding();
    ~ClientBranding();

    void start(qint64 processId);
    void stop(qint64 processId);
    void stop();

private:
#ifdef Q_OS_WIN
    QSet<qint64> m_processIds;
    QTimer m_timer;
    HICON m_icon = nullptr;
    HWINEVENTHOOK m_eventHook = nullptr;

    static ClientBranding* s_instance;

    void tryApply();
    void applyToProcess(qint64 processId);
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