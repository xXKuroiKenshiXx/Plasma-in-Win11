/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

// shellintegration.cpp - what the tray host changes while Plasma stands in
// for Explorer, and how each change is undone. Every setting is per-user
// (HKCU or session-only) and reverted when Explorer comes back.

#include "shellintegration.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include <shlobj.h>
#include <tlhelp32.h>
#include <string>

// Without Explorer, Windows 11 has no Alt+Tab (Explorer draws it). The
// classic switcher (HKCU ...\Explorer AltTabSettings=1) is drawn by the
// system itself, so it is switched on while the tray host stands in for
// Explorer and the previous value is restored afterwards. The backup lives
// in HKCU\Software\plasma-windows so the launcher can restore it too.
static const wchar_t kExplorerKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer";
static const wchar_t kBackupKey[] = L"Software\\plasma-windows";

void classicAltTab(bool on)
{
    HKEY ex = nullptr, bk = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kExplorerKey, 0, nullptr, 0, KEY_READ | KEY_WRITE, nullptr, &ex, nullptr) != ERROR_SUCCESS
        || RegCreateKeyExW(HKEY_CURRENT_USER, kBackupKey, 0, nullptr, 0, KEY_READ | KEY_WRITE, nullptr, &bk, nullptr) != ERROR_SUCCESS) {
        if (ex) RegCloseKey(ex);
        return;
    }
    DWORD value = 0, size = sizeof(value);
    if (on) {
        // backup: the old value, or 0xFFFFFFFF for "not set"
        DWORD backup = 0xFFFFFFFF;
        if (RegQueryValueExW(bk, L"AltTabBackup", nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
            if (RegQueryValueExW(ex, L"AltTabSettings", nullptr, nullptr, reinterpret_cast<BYTE *>(&value), &size) == ERROR_SUCCESS)
                backup = value;
            RegSetValueExW(bk, L"AltTabBackup", 0, REG_DWORD, reinterpret_cast<BYTE *>(&backup), sizeof(backup));
        }
        value = 1;
        RegSetValueExW(ex, L"AltTabSettings", 0, REG_DWORD, reinterpret_cast<BYTE *>(&value), sizeof(value));
    } else if (RegQueryValueExW(bk, L"AltTabBackup", nullptr, nullptr, reinterpret_cast<BYTE *>(&value), &size) == ERROR_SUCCESS) {
        if (value == 0xFFFFFFFF)
            RegDeleteValueW(ex, L"AltTabSettings");
        else
            RegSetValueExW(ex, L"AltTabSettings", 0, REG_DWORD, reinterpret_cast<BYTE *>(&value), sizeof(value));
        RegDeleteValueW(bk, L"AltTabBackup");
    }
    RegCloseKey(ex);
    RegCloseKey(bk);
}

// A Shell_TrayWnd owned by another process: Explorer's notification area.
bool otherTrayExists()
{
    HWND w = nullptr;
    while ((w = FindWindowExW(nullptr, w, L"Shell_TrayWnd", nullptr)) != nullptr) {
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (pid != GetCurrentProcessId()) {
            return true;
        }
    }
    return false;
}

// While Plasma stands in for Explorer it also owns the Windows "shell
// window" (SetShellWindow). explorer.exe started by an app to show a folder
// sees that a shell is already running and opens only the folder window
// instead of turning itself into the desktop shell. Destroying the window
// clears the registration, so Explorer can take over again later.
static HWND s_shellWindow = nullptr;

void ownShellWindow(bool own)
{
    if (!own) {
        if (s_shellWindow) {
            DestroyWindow(s_shellWindow);
            s_shellWindow = nullptr;
        }
        return;
    }
    if (s_shellWindow || GetShellWindow()) {
        return;
    }
    using SetShellWindowFn = BOOL(WINAPI *)(HWND);
    const auto setShellWindow = reinterpret_cast<SetShellWindowFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetShellWindow"));
    if (!setShellWindow) {
        return;
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"PlasmaWindowsShell";
    RegisterClassW(&wc);
    s_shellWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, L"Plasma", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                                    wc.hInstance, nullptr);
    if (s_shellWindow && !setShellWindow(s_shellWindow)) {
        DestroyWindow(s_shellWindow);
        s_shellWindow = nullptr;
    }
}

// While Plasma stands in for Explorer, folders and drives opened by Windows
// programs ("Open folder", shortcuts, Win+E style launches) go to Dolphin
// instead of an Explorer window. Per-user only (HKCU\Software\Classes),
// the previous default verb is backed up and restored when Explorer
// returns. Virtual folders (Control Panel, This PC) stay with Explorer.
static const wchar_t *const kFolderClasses[] = {L"Directory", L"Drive"};

void dolphinForFolders(bool on)
{
    const QString dolphin = QCoreApplication::applicationDirPath() + QStringLiteral("/dolphin.exe");
    if (on && !QFileInfo::exists(dolphin)) {
        return;
    }
    HKEY bk = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\plasma-windows\\FolderBackup", 0, nullptr, 0, KEY_READ | KEY_WRITE, nullptr, &bk, nullptr)
        != ERROR_SUCCESS) {
        return;
    }
    for (const wchar_t *cls : kFolderClasses) {
        const std::wstring shellKey = std::wstring(L"Software\\Classes\\") + cls + L"\\shell";
        HKEY shell = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, shellKey.c_str(), 0, nullptr, 0, KEY_READ | KEY_WRITE, nullptr, &shell, nullptr) != ERROR_SUCCESS) {
            continue;
        }
        wchar_t value[256] = L"";
        DWORD size = sizeof(value);
        if (on) {
            if (RegQueryValueExW(bk, cls, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
                // "-" = no per-user default verb before
                const bool had = RegQueryValueExW(shell, nullptr, nullptr, nullptr, reinterpret_cast<BYTE *>(value), &size) == ERROR_SUCCESS;
                const std::wstring backup = had ? std::wstring(value) : std::wstring(L"-");
                RegSetValueExW(bk, cls, 0, REG_SZ, reinterpret_cast<const BYTE *>(backup.c_str()), DWORD((backup.size() + 1) * sizeof(wchar_t)));
            }
            HKEY verb = nullptr;
            if (RegCreateKeyExW(shell, L"plasma-dolphin\\command", 0, nullptr, 0, KEY_WRITE, nullptr, &verb, nullptr) == ERROR_SUCCESS) {
                // through the launcher, which adds the Plasma environment
                // (session bus, KDE theme) Dolphin needs; Dolphin directly
                // when the launcher is unknown
                const QString launcher = QSettings(QStringLiteral("HKEY_CURRENT_USER\\Software\\plasma-windows"), QSettings::NativeFormat)
                                             .value(QStringLiteral("Launcher"))
                                             .toString();
                const std::wstring cmd = QFileInfo::exists(launcher)
                    ? L"\"" + QDir::toNativeSeparators(launcher).toStdWString() + L"\" --open \"%V\""
                    : L"\"" + QDir::toNativeSeparators(dolphin).toStdWString() + L"\" \"%V\"";
                RegSetValueExW(verb, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE *>(cmd.c_str()), DWORD((cmd.size() + 1) * sizeof(wchar_t)));
                RegCloseKey(verb);
            }
            const wchar_t name[] = L"plasma-dolphin";
            RegSetValueExW(shell, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE *>(name), sizeof(name));
        } else if (RegQueryValueExW(bk, cls, nullptr, nullptr, reinterpret_cast<BYTE *>(value), &size) == ERROR_SUCCESS) {
            if (wcscmp(value, L"-") == 0) {
                RegDeleteValueW(shell, nullptr);
            } else {
                RegSetValueExW(shell, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE *>(value), DWORD((wcslen(value) + 1) * sizeof(wchar_t)));
            }
            RegDeleteTreeW(shell, L"plasma-dolphin");
            RegDeleteValueW(bk, cls);
        }
        RegCloseKey(shell);
    }
    RegCloseKey(bk);
    // tell the shell the associations changed
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

// Without a taskbar, Windows draws minimized windows as small title bars
// stacked above the bottom edge of the desktop (behind the Plasma panel).
// MINIMIZEDMETRICS.iArrange = ARW_HIDE is not enough on its own: Windows
// only honours it for a registered taskbar. So the tray host also follows
// the system "minimize" event (out of context, nothing is injected) and
// parks each minimized window off screen, which is where Explorer keeps
// them. The Plasma task manager lists and restores them.
namespace {

HWINEVENTHOOK s_minimizeHook = nullptr;

void parkOffScreen(HWND hwnd)
{
    if (IsIconic(hwnd) && IsWindowVisible(hwnd)) {
        SetWindowPos(hwnd, nullptr, -32000, -32000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void CALLBACK onMinimize(HWINEVENTHOOK, DWORD, HWND hwnd, LONG idObject, LONG, DWORD, DWORD)
{
    if (idObject == OBJID_WINDOW && hwnd) {
        parkOffScreen(hwnd);
    }
}

} // namespace

void hideMinimizedWindows(bool hide)
{
    // ARW_HIDE is also what Explorer uses, so it is only ever switched on
    MINIMIZEDMETRICS mm{sizeof(mm)};
    if (hide && SystemParametersInfoW(SPI_GETMINIMIZEDMETRICS, sizeof(mm), &mm, 0) && !(mm.iArrange & ARW_HIDE)) {
        mm.iArrange |= ARW_HIDE; // not persisted: a sign-out resets it
        SystemParametersInfoW(SPI_SETMINIMIZEDMETRICS, sizeof(mm), &mm, SPIF_SENDCHANGE);
    }
    if (hide && !s_minimizeHook) {
        s_minimizeHook = SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZESTART, nullptr, onMinimize, 0, 0,
                                         WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        // the title bars already on screen
        EnumWindows(
            [](HWND hwnd, LPARAM) -> BOOL {
                parkOffScreen(hwnd);
                return TRUE;
            },
            0);
    } else if (!hide && s_minimizeHook) {
        UnhookWinEvent(s_minimizeHook);
        s_minimizeHook = nullptr;
    }
}

void closeIdleShellHosts()
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, L"SearchHost.exe") != 0) {
            continue;
        }
        if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID)) {
            TerminateProcess(h, 0);
            CloseHandle(h);
        }
    }
    CloseHandle(snap);
}
