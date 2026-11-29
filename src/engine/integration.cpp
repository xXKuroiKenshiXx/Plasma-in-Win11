// integration.cpp - Windows integration helpers: folders in Dolphin, taskbar pin import
#include "core.h"
#include "internal.h"
#include "startmenu.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <string>

namespace pw {

// One-shot copy of the Windows taskbar pins into the Plasma task manager.
bool ImportTaskbar(const std::wstring &root, const Log &log)
{
    return ImportTaskbarPins(root, log);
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
