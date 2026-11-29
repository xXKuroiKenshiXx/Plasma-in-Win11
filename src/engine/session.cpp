// session.cpp - Plasma session: start, stop, Explorer-free test mode
#include "core.h"
#include "internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

namespace pw {

namespace {

// session bus config, written next to the logs at session start
const char kDbusConf[] =
    "<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\"\n"
    " \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">\n"
    "<busconfig>\n"
    "  <type>session</type>\n"
    "  <keep_umask/>\n"
    "  <listen>tcp:host=127.0.0.1,port=12443</listen>\n"
    "  <auth>DBUS_COOKIE_SHA1</auth>\n"
    "  <standard_session_servicedirs />\n"
    "  <policy context=\"default\">\n"
    "    <allow send_destination=\"*\" eavesdrop=\"true\"/>\n"
    "    <allow eavesdrop=\"true\"/>\n"
    "    <allow own=\"*\"/>\n"
    "  </policy>\n"
    "  <limit name=\"max_incoming_bytes\">1000000000</limit>\n"
    "  <limit name=\"max_outgoing_bytes\">1000000000</limit>\n"
    "  <limit name=\"max_message_size\">1000000000</limit>\n"
    "</busconfig>\n";

std::wstring TestStateFile()
{
    return SessionDir() + L"\\test-mode.state";
}

} // namespace

bool StartSession(const std::wstring &root, const Log &log)
{
    if (!IsValidRoot(root)) {
        log(L"ERROR: no Plasma install found (bin\\plasmashell.exe missing)");
        return false;
    }
    if (IsRunning(root, L"plasmashell.exe")) {
        log(L"Plasma is already running");
        return true;
    }
    const std::wstring bin = root + L"\\bin", logs = SessionDir();
    log(L"Using Plasma at " + root);
    SetupEnvironment(root);
    MirrorData(root, log);
    WriteMenu(root, log);

    // The bus comes first: KDE tools started before it (kbuildsycoca6, the
    // bridge's sycoca rebuild) autolaunch a private "dbus-daemon --session"
    // that stays behind.
    if (!BusListening()) {
        std::wstring conf = logs + L"\\dbus-session.conf";
        WriteFileUtf8(conf, kDbusConf);
        Spawn(bin + L"\\dbus-daemon.exe", L"--config-file=\"" + conf + L"\" --nofork", logs + L"\\dbus-daemon.log", log);
        for (int i = 0; i < 50 && !BusListening(); ++i)
            Sleep(200);
        if (!BusListening()) {
            log(L"ERROR: the session bus did not start (see dbus-daemon.log)");
            return false;
        }
        log(L"Session bus started on 127.0.0.1:12443");
    } else {
        log(L"Session bus already running");
    }

    // Start menu bridge: .desktop entries for Windows programs so Kickoff and
    // KRunner find them. Release package: next to the exe; repo checkout:
    // build\bin\..\..\src\engine\scripts.
    std::wstring bridge;
    for (const std::wstring &dir : {root, Parent(ExePath()), Parent(Parent(Parent(ExePath()))) + L"\\src\\engine\\scripts"}) {
        if (FileExists(dir + L"\\build-startmenu-desktops.ps1")) {
            bridge = dir + L"\\build-startmenu-desktops.ps1";
            break;
        }
    }
    if (bridge.empty())
        log(L"WARNING: build-startmenu-desktops.ps1 not found - Windows programs will not appear in the launcher");
    // Incremental cache update first (fast), then the bridge in the
    // background: it refreshes Windows programs and their icons and updates
    // the cache again; Plasma picks the change up while it runs.
    log(L"Updating the application cache (kbuildsycoca6)...");
    Spawn(bin + L"\\kbuildsycoca6.exe", L"", logs + L"\\kbuildsycoca6.log", log, true);
    if (!bridge.empty()) {
        log(L"Refreshing Windows programs for the launcher in the background...");
        wchar_t sys[MAX_PATH];
        GetSystemDirectoryW(sys, MAX_PATH);
        Spawn(std::wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe",
              L"-NoProfile -ExecutionPolicy Bypass -File \"" + bridge + L"\" -Quiet -RebuildSycoca", logs + L"\\startmenu.log", log);
    }

    Spawn(bin + L"\\kactivitymanagerd.exe", L"", logs + L"\\kactivitymanagerd.log", log);
    Spawn(bin + L"\\kded6.exe", L"", logs + L"\\kded6.log", log);
    // global shortcuts (Windows backend: RegisterHotKey), then KRunner so
    // Alt+Space has a window to show
    if (FileExists(bin + L"\\kglobalacceld.exe"))
        Spawn(bin + L"\\kglobalacceld.exe", L"", logs + L"\\kglobalacceld.log", log);
    if (FileExists(bin + L"\\krunner.exe"))
        Spawn(bin + L"\\krunner.exe", L"--daemon", logs + L"\\krunner.log", log);
    StartTrayHost(root, log);
    // Plasma-style Alt+Tab; it only acts while Explorer is not running
    if (FileExists(bin + L"\\pw-taskswitcher.exe") && !IsRunning(root, L"pw-taskswitcher.exe"))
        Spawn(bin + L"\\pw-taskswitcher.exe", L"", logs + L"\\taskswitcher.log", log);
    Sleep(2000);
    if (!Spawn(bin + L"\\plasmashell.exe", L"", logs + L"\\plasmashell.log", log))
        return false;
    for (int i = 0; i < 25; ++i) {
        Sleep(200);
        if (!IsRunning(root, L"plasmashell.exe")) {
            log(L"ERROR: plasmashell exited right away (see plasmashell.log)");
            return false;
        }
    }
    log(L"Plasma started");
    return true;
}

void StopSession(const std::wstring &root, const Log &log)
{
    int n = 0;
    // kioworker/kiod6 outlive plasmashell and keep the install folder locked
    for (const wchar_t *p : {L"plasmashell.exe", L"krunner.exe", L"kglobalacceld.exe", L"trayhost.exe", L"pw-taskswitcher.exe", L"kioworker.exe", L"kiod6.exe",
                             L"kded6.exe", L"kactivitymanagerd.exe", L"dbus-daemon.exe"})
        n += KillUnderRoot(root, p);
    RestoreTrayHostSettings();
    log(n ? L"Plasma session stopped (" + std::to_wstring(n) + L" processes)" : L"Plasma was not running");
}

bool StartTest(const std::wstring &root, int guardMinutes, const Log &log)
{
    if (!IsValidRoot(root)) {
        log(L"ERROR: no Plasma install found");
        return false;
    }
    WriteFileUtf8(TestStateFile(), "active\n");
    if (guardMinutes > 0) {
        std::wstring args = L"--guard " + std::to_wstring(guardMinutes);
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        std::wstring cmd = L"\"" + EnginePath(root) + L"\" " + args;
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            log(L"Safety guard armed: Explorer comes back in " + std::to_wstring(guardMinutes) + L" min unless you stop the test");
        } else {
            log(L"WARNING: could not start the safety guard");
        }
    }
    // start Plasma while Explorer still runs: a failure leaves the desktop usable
    if (!StartSession(root, log)) {
        DeleteFileW(TestStateFile().c_str());
        log(L"Test aborted, Explorer left running");
        return false;
    }
    if (!ExplorerExit(log)) {
        StopTest(root, log);
        return false;
    }
    StartTrayHost(root, log);
    log(L"Test mode active: Explorer OFF, Plasma ON");
    return true;
}

void StopTest(const std::wstring &root, const Log &log)
{
    DeleteFileW(TestStateFile().c_str());
    StopSession(root, log);
    ExplorerStart(log);
}

bool TestActive()
{
    return FileExists(TestStateFile());
}

int RunGuard(int minutes)
{
    Sleep(DWORD(minutes) * 60u * 1000u);
    if (TestActive() && !ExplorerRunning()) {
        DeleteFileW(TestStateFile().c_str());
        KillUnderRoot(FindRoot(), L"trayhost.exe");
    RestoreTrayHostSettings();
        ExplorerStart([](const std::wstring &) {});
    }
    return 0;
}

} // namespace pw
