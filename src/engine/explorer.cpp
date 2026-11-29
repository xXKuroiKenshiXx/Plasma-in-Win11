// explorer.cpp - detect, close and start Windows Explorer
#include "core.h"
#include "internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

namespace pw {

// The Plasma tray host also registers a Shell_TrayWnd window, so only a
// window owned by explorer.exe counts as Explorer.
static HWND ExplorerTrayWindow()
{
    HWND w = nullptr;
    while ((w = FindWindowExW(nullptr, w, L"Shell_TrayWnd", nullptr)) != nullptr) {
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!h)
            continue;
        wchar_t path[MAX_PATH];
        DWORD n = MAX_PATH;
        const bool ok = QueryFullProcessImageNameW(h, 0, path, &n);
        CloseHandle(h);
        if (!ok)
            continue;
        const wchar_t *base = wcsrchr(path, L'\\');
        if (_wcsicmp(base ? base + 1 : path, L"explorer.exe") == 0)
            return w;
    }
    return nullptr;
}

bool ExplorerRunning()
{
    return ExplorerTrayWindow() != nullptr;
}

bool ExplorerExit(const Log &log)
{
    HWND tray = ExplorerTrayWindow();
    if (!tray) {
        log(L"Explorer is not running");
        return true;
    }
    // When the shell instance exits, any other explorer.exe (folder windows,
    // or one an app started) takes the taskbar over within a second or two.
    // End those first: they are not the shell, so Windows does not restart
    // them, and nothing is left to take over.
    DWORD shellPid = 0;
    GetWindowThreadProcessId(tray, &shellPid);
    int others = 0;
    for (const ProcInfo &p : FindProcesses(L"explorer.exe")) {
        if (p.pid == shellPid)
            continue;
        if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, p.pid)) {
            others += TerminateProcess(h, 0) ? 1 : 0;
            CloseHandle(h);
        }
    }
    if (others)
        log(L"Closed " + std::to_wstring(others) + L" other Explorer process(es) (folder windows)");
    // the shell instance exits cleanly; a few rounds in case one appeared meanwhile
    for (int round = 0; round < 5 && tray; ++round) {
        PostMessageW(tray, kExplorerExitMsg, 0, 0);
        for (int i = 0; i < 50 && IsWindow(tray); ++i)
            Sleep(200);
        Sleep(2500); // give a remaining explorer.exe time to take over
        tray = ExplorerTrayWindow();
    }
    if (ExplorerRunning()) {
        log(L"ERROR: Explorer did not exit");
        return false;
    }
    log(L"Explorer exited (it will not be restarted by Windows)");
    // Plasma already running: it takes over the notification area now
    if (IsRunning(FindRoot(), L"plasmashell.exe"))
        StartTrayHost(FindRoot(), log);
    return true;
}

bool ExplorerStart(const Log &log)
{
    if (ExplorerRunning()) {
        log(L"Explorer is already running");
        return true;
    }
    // hand the notification area back to Explorer
    KillUnderRoot(FindRoot(), L"trayhost.exe");
    RestoreTrayHostSettings();
    wchar_t win[MAX_PATH];
    GetWindowsDirectoryW(win, MAX_PATH);
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    std::wstring cmd = std::wstring(L"\"") + win + L"\\explorer.exe\"";
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, win, &si, &pi)) {
        log(L"ERROR: could not start explorer.exe");
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    for (int i = 0; i < 75 && !ExplorerRunning(); ++i)
        Sleep(200);
    log(ExplorerRunning() ? L"Explorer started" : L"WARNING: explorer.exe started but no taskbar yet");
    // Plasma still running: the tray host waits and takes over again if
    // Explorer is closed later
    if (ExplorerRunning() && IsRunning(FindRoot(), L"plasmashell.exe"))
        StartTrayHost(FindRoot(), log);
    return ExplorerRunning();
}

bool ExplorerRestart(const Log &log)
{
    return ExplorerExit(log) && ExplorerStart(log);
}

} // namespace pw
