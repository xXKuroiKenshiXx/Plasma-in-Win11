// shell.cpp - per-user shell setting (HKCU Winlogon\Shell) and Windows version text
#include "core.h"
#include "internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "../windows/WindowsVersion.h"

namespace pw {

std::wstring ShellValue()
{
    return RegRead(HKEY_CURRENT_USER, kWinlogonKey, L"Shell");
}

std::wstring ShellBackup()
{
    return RegRead(HKEY_CURRENT_USER, kSettingsKey, L"ShellBackup");
}

std::wstring PlasmaShellCommand(const std::wstring &root)
{
    return L"\"" + EnginePath(root) + L"\" --session";
}

bool ShellBackupNow(const Log &log)
{
    std::wstring v = ShellValue();
    if (v.empty())
        v = L"explorer.exe";
    if (!RegWrite(HKEY_CURRENT_USER, kSettingsKey, L"ShellBackup", v)) {
        log(L"ERROR: could not write the backup");
        return false;
    }
    log(L"Shell setting backed up: " + v);
    return true;
}

bool ShellUsePlasma(const std::wstring &root, const Log &log)
{
    if (!IsValidRoot(root)) {
        log(L"ERROR: no Plasma install found");
        return false;
    }
    // keep the first backup (normally Explorer) across repeated switches
    if (ShellBackup().empty() && !ShellBackupNow(log))
        return false;
    SaveRoot(root);
    std::wstring cmd = PlasmaShellCommand(root);
    if (!RegWrite(HKEY_CURRENT_USER, kWinlogonKey, L"Shell", cmd)) {
        log(L"ERROR: could not write the Shell value");
        return false;
    }
    log(L"Plasma set as your shell: " + cmd);
    log(L"Sign out and back in to use it. Recovery: Ctrl+Shift+Esc > Run new task > explorer.exe");
    return true;
}

bool ShellUseExplorer(const Log &log)
{
    LSTATUS s = RegDeleteKeyValueW(HKEY_CURRENT_USER, kWinlogonKey, L"Shell");
    if (s != ERROR_SUCCESS && s != ERROR_FILE_NOT_FOUND) {
        log(L"ERROR: could not remove the Shell value");
        return false;
    }
    log(L"Explorer restored as your shell (per-user value removed). Sign out and back in to finish.");
    return true;
}

bool ShellRestore(const Log &log)
{
    std::wstring b = ShellBackup();
    if (b.empty() || _wcsicmp(b.c_str(), L"explorer.exe") == 0)
        return ShellUseExplorer(log);
    if (!RegWrite(HKEY_CURRENT_USER, kWinlogonKey, L"Shell", b))
        return false;
    log(L"Shell restored from backup: " + b);
    return true;
}

std::wstring WindowsVersionText()
{
    using namespace WindowsCompat;
    const Version v = WindowsVersion::current();
    return std::wstring(L"") + [](const char *s) {
        std::wstring w;
        while (*s)
            w += wchar_t(*s++);
        return w;
    }(WindowsVersion::releaseName(WindowsVersion::release()))
           + L" (build " + std::to_wstring(v.build) + L"." + std::to_wstring(v.ubr) + L")";
}

} // namespace pw
