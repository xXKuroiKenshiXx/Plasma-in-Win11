// trayhost.cpp - start the tray host and undo its settings
#include "core.h"
#include "internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

namespace pw {

// The tray host takes over the Windows notification area (Shell_TrayWnd):
// tray icons become StatusNotifierItems and balloons Plasma notifications.
// It waits while Explorer owns the area and exits when Explorer returns.
void StartTrayHost(const std::wstring &root, const Log &log)
{
    const std::wstring exe = root + L"\\bin\\trayhost.exe";
    if (!FileExists(exe) || IsRunning(root, L"trayhost.exe"))
        return;
    // the tray host points the "open folder" verb at "<this exe> --open"
    RegWrite(HKEY_CURRENT_USER, kSettingsKey, L"Launcher", EnginePath(root));
    Spawn(exe, L"", SessionDir() + L"\\trayhost.log", log);
}

// The tray host changes a few per-user settings while it stands in for
// Explorer (classic Alt+Tab, folders -> Dolphin) and undoes them when it
// steps back; this undoes them for a tray host that was killed.
void RestoreTrayHostSettings()
{
    // folders -> Dolphin is undone by the tray host itself
    const std::wstring trayhost = FindRoot() + L"\\bin\\trayhost.exe";
    if (FileExists(trayhost))
        Spawn(trayhost, L"--restore", SessionDir() + L"\\trayhost-restore.log", [](const std::wstring &) {}, true);
    HKEY bk = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\plasma-windows", 0, KEY_READ | KEY_WRITE, &bk) != ERROR_SUCCESS)
        return;
    DWORD value = 0, size = sizeof(value);
    if (RegQueryValueExW(bk, L"AltTabBackup", nullptr, nullptr, reinterpret_cast<BYTE *>(&value), &size) == ERROR_SUCCESS) {
        HKEY ex = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer", 0, KEY_WRITE, &ex) == ERROR_SUCCESS) {
            if (value == 0xFFFFFFFF)
                RegDeleteValueW(ex, L"AltTabSettings");
            else
                RegSetValueExW(ex, L"AltTabSettings", 0, REG_DWORD, reinterpret_cast<BYTE *>(&value), sizeof(value));
            RegCloseKey(ex);
        }
        RegDeleteValueW(bk, L"AltTabBackup");
    }
    RegCloseKey(bk);
}

} // namespace pw
