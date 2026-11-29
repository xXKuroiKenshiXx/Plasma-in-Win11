// integration.cpp - Windows integration helpers: folders in Dolphin, taskbar pin import
#include "core.h"
#include "internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <string>

namespace pw {

// One-shot copy of the Windows taskbar pins into the Plasma task manager
// (tools\import-windows-taskbar.ps1). Never repeated automatically.
bool ImportTaskbar(const std::wstring &root, const Log &log)
{
    std::wstring script;
    for (const std::wstring &dir : {root, Parent(ExePath()), Parent(Parent(Parent(ExePath()))) + L"\\src\\engine\\scripts"}) {
        if (FileExists(dir + L"\\import-windows-taskbar.ps1")) {
            script = dir + L"\\import-windows-taskbar.ps1";
            break;
        }
    }
    if (script.empty() || !IsRunning(root, L"plasmashell.exe")) {
        log(script.empty() ? L"ERROR: import-windows-taskbar.ps1 not found" : L"ERROR: start Plasma first");
        return false;
    }
    SetupEnvironment(root);
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    const std::wstring out = SessionDir() + L"\\import-taskbar.log";
    DeleteFileW(out.c_str());
    Spawn(std::wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe",
          L"-NoProfile -ExecutionPolicy Bypass -File \"" + script + L"\"", out, log, true);
    // report the script's last line
    HANDLE h = CreateFileW(out.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        char buf[4096];
        DWORD n = 0;
        ReadFile(h, buf, sizeof(buf) - 1, &n, nullptr);
        CloseHandle(h);
        std::string text(buf, n);
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
            text.pop_back();
        const size_t nl = text.find_last_of('\n');
        const std::string last = nl == std::string::npos ? text : text.substr(nl + 1);
        if (!last.empty())
            log(std::wstring(last.begin(), last.end()));
    }
    return true;
}

// Target of the "open folder" verb the tray host registers while Plasma
// replaces Explorer: Windows starts us, we add the Plasma environment and
// hand the folder to Dolphin in a new window.
bool OpenFolder(const std::wstring &root, const std::wstring &path)
{
    const std::wstring dolphin = root + L"\\bin\\dolphin.exe";
    if (!IsValidRoot(root) || !FileExists(dolphin)) {
        // no Dolphin: fall back to an Explorer window for that folder
        ShellExecuteW(nullptr, L"explore", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return false;
    }
    SetupEnvironment(root);
    // --new-window: skip handing the folder to a running Dolphin over D-Bus,
    // which blocks for the D-Bus timeout when that instance is busy or stuck
    std::wstring cmd = L"\"" + dolphin + L"\" --new-window \"" + path + L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        return false;
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

} // namespace pw
