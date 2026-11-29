// components.cpp - open, restart and stop the parts of a Plasma session.
#include "components.h"
#include "internal.h"

#include <shellapi.h>

namespace pw {

const std::vector<Component> &Components()
{
    static const std::vector<Component> list = {
        {L"plasmashell", L"plasmashell.exe", L"", L"Desktop and panel", true},
        {L"trayhost", L"trayhost.exe", L"", L"Tray, notifications and screenshots", true},
        {L"taskswitcher", L"pw-taskswitcher.exe", L"", L"Alt+Tab switcher", true},
        {L"shortcuts", L"kglobalacceld.exe", L"", L"Global shortcuts", true},
        {L"krunner", L"krunner.exe", L"", L"Search (KRunner)", false},
        {L"dolphin", L"dolphin.exe", L"--new-window", L"Dolphin file manager", false},
        {L"systemsettings", L"systemsettings.exe", L"", L"System Settings", false},
    };
    return list;
}

namespace {

const Component *Find(const std::wstring &id)
{
    for (const Component &c : Components())
        if (c.id == id)
            return &c;
    return nullptr;
}

} // namespace

bool ComponentRunning(const std::wstring &root, const std::wstring &id)
{
    const Component *c = Find(id);
    return c && IsRunning(root, c->exe.c_str());
}

bool StartComponent(const std::wstring &root, const std::wstring &id, const Log &log)
{
    const Component *c = Find(id);
    if (!c || !IsValidRoot(root))
        return false;
    if (id == L"trayhost") {
        StartTrayHost(root, log);
        return true;
    }
    // the desktop needs the whole session (D-Bus, kded, ...): without it
    // plasmashell exits at once
    if (id == L"plasmashell" && !IsRunning(root, L"dbus-daemon.exe"))
        return StartSession(root, log);
    SetupEnvironment(root);
    return Spawn(root + L"\\bin\\" + c->exe, c->args, SessionDir() + L"\\" + c->id + L".log", log);
}

void StopComponent(const std::wstring &root, const std::wstring &id, const Log &log)
{
    const Component *c = Find(id);
    if (!c)
        return;
    const int n = KillUnderRoot(root, c->exe.c_str());
    if (id == L"trayhost")
        RestoreTrayHostSettings();
    log((n ? L"Stopped: " : L"Not running: ") + c->title);
}

bool RestartComponent(const std::wstring &root, const std::wstring &id, const Log &log)
{
    StopComponent(root, id, log);
    Sleep(800);
    const bool ok = StartComponent(root, id, log);
    if (const Component *c = Find(id))
        log((ok ? L"Started: " : L"ERROR: could not start ") + c->title);
    return ok;
}

bool FolderProtectionOn()
{
    // Defender keeps the effective setting here (readable without admin rights)
    HKEY key;
    DWORD value = 0, size = sizeof(value);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows Defender\\Windows Defender Exploit Guard\\Controlled Folder Access", 0,
                      KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS) {
        RegQueryValueExW(key, L"EnableControlledFolderAccess", nullptr, nullptr, reinterpret_cast<BYTE *>(&value), &size);
        RegCloseKey(key);
    }
    return value == 1;
}

bool AllowInWindowsSecurity(const std::wstring &root, const Log &log)
{
    // the programs that write user files: screenshots, file operations,
    // the desktop folder, settings and the app itself
    std::wstring list;
    for (const wchar_t *exe : {L"trayhost.exe", L"dolphin.exe", L"kioworker.exe", L"kiod6.exe", L"plasmashell.exe", L"systemsettings.exe",
                               L"plasma-windows-app.exe", L"krunner.exe"}) {
        const std::wstring path = root + L"\\bin\\" + exe;
        if (FileExists(path))
            list += (list.empty() ? L"'" : L",'") + path + L"'";
    }
    const std::wstring args = L"-NoProfile -WindowStyle Hidden -Command \"Add-MpPreference -ControlledFolderAccessAllowedApplications " + list + L"\"";
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    const std::wstring ps = std::wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = L"runas"; // the user confirms in the Windows elevation prompt
    info.lpFile = ps.c_str();
    info.lpParameters = args.c_str();
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info) || !info.hProcess) {
        log(L"Windows Security was not changed (cancelled)");
        return false;
    }
    WaitForSingleObject(info.hProcess, 60000);
    DWORD code = 1;
    GetExitCodeProcess(info.hProcess, &code);
    CloseHandle(info.hProcess);
    log(code == 0 ? L"Plasma programs allowed in Controlled folder access" : L"ERROR: Windows Security did not accept the change");
    return code == 0;
}

} // namespace pw
