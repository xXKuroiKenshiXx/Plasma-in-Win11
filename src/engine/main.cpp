// plasma-windows.exe - the engine: Winlogon shell entry, recovery guard, folder verb, command line and a fallback panel. The control panel users see is the Qt app (src/app).
//
// Pure Win32 (no Qt): it has to keep working while Explorer is closed or
// Plasma has crashed. All logic lives in core.cpp; this file is UI and CLI.
//
// Command line (each replaces a tools\*.cmd script):
//   --session            shell entry point for Winlogon: start Plasma, watch
//                        it, fall back to Explorer if it keeps crashing
//   --start / --stop     start-plasma-session.cmd / stop the session
//   --test [minutes]     plasma-test-start.cmd (Explorer OFF, Plasma ON)
//   --stop-test          plasma-test-stop.cmd
//   --restart <part>     restart one part of the session (plasmashell, trayhost, ...)
//   --explorer start|exit|restart
//   --shell plasma|explorer|backup|restore|status   switch-shell.cmd
//   --guard <minutes>    internal: test-mode safety timer
//   --install [zip|-] [dir]  guided installer without UI ("-" = download)
//   --status             print the status
#include "core.h"
#include "check.h"
#include "components.h"
#include "startmenu.h"
#include "i18n.h"
#include "installer.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

enum Id {
    IdStatus = 100,
    IdRoot,
    IdBrowse,
    IdInstall,
    IdStart,
    IdStop,
    IdTest,
    IdTestMinutes,
    IdStopTest,
    IdImportTaskbar,
    IdExplorerExit,
    IdExplorerStart,
    IdExplorerRestart,
    IdShellPlasma,
    IdShellExplorer,
    IdShellBackup,
    IdShellRestore,
    IdLogs,
    IdLog,
};

const UINT WM_APP_LOG = WM_APP + 1;
const UINT WM_APP_DONE = WM_APP + 2;
const UINT_PTR kRefreshTimer = 1;

HWND g_wnd, g_status, g_root, g_log, g_minutes;
HFONT g_font, g_bold;
std::wstring g_rootPath;
std::vector<HWND> g_actionButtons;
volatile LONG g_busy = 0;

void LogToFile(const std::wstring &line)
{
    std::wstring path = pw::SessionDir() + L"\\launcher.log";
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stamp[32];
    swprintf_s(stamp, L"%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    std::wstring w = stamp + line + L"\r\n";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string u(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), u.data(), n, nullptr, nullptr);
    DWORD written;
    WriteFile(h, u.data(), DWORD(u.size()), &written, nullptr);
    CloseHandle(h);
}

// Thread-safe: worker threads post lines to the UI thread.
void UiLog(const std::wstring &line)
{
    LogToFile(line);
    if (g_wnd)
        PostMessageW(g_wnd, WM_APP_LOG, 0, reinterpret_cast<LPARAM>(new std::wstring(line)));
}

void AppendLog(const std::wstring &line)
{
    int len = GetWindowTextLengthW(g_log);
    SendMessageW(g_log, EM_SETSEL, len, len);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>((line + L"\r\n").c_str()));
}

std::wstring YesNo(bool b)
{
    return pw::T(b ? L"yes" : L"no");
}

void RefreshStatus()
{
    const bool valid = pw::IsValidRoot(g_rootPath);
    std::wstring shell = pw::ShellValue();
    std::wstring s;
    s += std::wstring(pw::T(L"Windows:            ")) + pw::WindowsVersionText() + L"\r\n";
    s += std::wstring(pw::T(L"Plasma installed:   ")) + std::wstring(pw::T(valid ? L"yes" : L"no - use Browse or Install")) + L"\r\n";
    s += std::wstring(pw::T(L"Plasma running:     ")) + YesNo(valid && pw::IsRunning(g_rootPath, L"plasmashell.exe")) + L"\r\n";
    s += std::wstring(pw::T(L"Explorer running:   ")) + YesNo(pw::ExplorerRunning()) + L"\r\n";
    s += std::wstring(pw::T(L"Test mode:          ")) + std::wstring(pw::T(pw::TestActive() ? L"active" : L"off")) + L"\r\n";
    s += std::wstring(pw::T(L"Your shell:         ")) + (shell.empty() ? std::wstring(pw::T(L"Windows default (Explorer)")) : shell) + L"\r\n";
    std::wstring backup = pw::ShellBackup();
    s += std::wstring(pw::T(L"Shell backup:       ")) + (backup.empty() ? std::wstring(pw::T(L"none")) : backup);
    SetWindowTextW(g_status, s.c_str());
    SetWindowTextW(g_root, valid ? g_rootPath.c_str() : pw::T(L"(not found)"));
    const bool idle = g_busy == 0;
    for (HWND b : g_actionButtons)
        EnableWindow(b, idle && valid);
    EnableWindow(GetDlgItem(g_wnd, IdExplorerExit), idle);
    EnableWindow(GetDlgItem(g_wnd, IdExplorerStart), idle);
    EnableWindow(GetDlgItem(g_wnd, IdExplorerRestart), idle);
    EnableWindow(GetDlgItem(g_wnd, IdShellExplorer), idle);
    EnableWindow(GetDlgItem(g_wnd, IdShellBackup), idle);
    EnableWindow(GetDlgItem(g_wnd, IdShellRestore), idle);
}

struct Job {
    int id;
    std::wstring root;
    int minutes;
};

DWORD WINAPI Worker(LPVOID param)
{
    Job *job = static_cast<Job *>(param);
    switch (job->id) {
    case IdStart: pw::StartSession(job->root, UiLog); break;
    case IdStop: pw::StopSession(job->root, UiLog); break;
    case IdTest: pw::StartTest(job->root, job->minutes, UiLog); break;
    case IdStopTest: pw::StopTest(job->root, UiLog); break;
    case IdImportTaskbar: pw::ImportTaskbar(job->root, UiLog); break;
    case IdExplorerExit: pw::ExplorerExit(UiLog); break;
    case IdExplorerStart: pw::ExplorerStart(UiLog); break;
    case IdExplorerRestart: pw::ExplorerRestart(UiLog); break;
    case IdShellPlasma: pw::ShellUsePlasma(job->root, UiLog); break;
    case IdShellExplorer: pw::ShellUseExplorer(UiLog); break;
    case IdShellBackup: pw::ShellBackupNow(UiLog); break;
    case IdShellRestore: pw::ShellRestore(UiLog); break;
    }
    delete job;
    PostMessageW(g_wnd, WM_APP_DONE, 0, 0);
    return 0;
}

bool Confirm(const wchar_t *text)
{
    return MessageBoxW(g_wnd, text, pw::T(L"Plasma for Windows"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
}

void RunJob(int id)
{
    switch (id) {
    case IdExplorerExit:
        if (!Confirm(pw::T(L"Close Explorer (taskbar and Start menu)?\n\nBring it back with \"Start Explorer\" here, "
                     L"or Ctrl+Shift+Esc > Run new task > explorer.exe.")))
            return;
        break;
    case IdTest:
        if (!Confirm(pw::T(L"Start the test: Plasma ON, Explorer OFF.\n\nThis does not change your shell setting; signing out "
                     L"also brings Explorer back. Continue?")))
            return;
        break;
    case IdShellPlasma:
        if (!Confirm(pw::T(L"Make Plasma your shell for this Windows user?\n\nIt takes effect at your next sign-in. If Plasma "
                     L"keeps crashing, Explorer is started automatically. To undo: run this program and choose "
                     L"\"Back to Explorer\" (Ctrl+Shift+Esc > Run new task opens it).")))
            return;
        break;
    default: break;
    }
    if (InterlockedCompareExchange(&g_busy, 1, 0) != 0)
        return;
    wchar_t buf[16] = L"10";
    GetWindowTextW(g_minutes, buf, 16);
    Job *job = new Job{id, g_rootPath, _wtoi(buf)};
    RefreshStatus();
    if (HANDLE t = CreateThread(nullptr, 0, Worker, job, 0, nullptr))
        CloseHandle(t);
}

void Browse()
{
    BROWSEINFOW bi{};
    bi.hwndOwner = g_wnd;
    bi.lpszTitle = pw::T(L"Select the Plasma folder (the one that contains bin\\plasmashell.exe)");
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl)
        return;
    wchar_t path[MAX_PATH];
    if (SHGetPathFromIDListW(pidl, path)) {
        if (pw::IsValidRoot(path)) {
            g_rootPath = path;
            pw::SaveRoot(path);
            UiLog(std::wstring(L"Plasma folder set to ") + path);
        } else {
            MessageBoxW(g_wnd, pw::T(L"That folder does not contain bin\\plasmashell.exe."), pw::T(L"Plasma for Windows"), MB_ICONERROR);
        }
    }
    CoTaskMemFree(pidl);
    RefreshStatus();
}

HWND Make(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h, int id, HFONT font = nullptr)
{
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, g_wnd, reinterpret_cast<HMENU>(INT_PTR(id)), nullptr, nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font ? font : g_font), TRUE);
    return c;
}

HWND Button(const wchar_t *text, int x, int y, int w, int id)
{
    return Make(L"BUTTON", text, WS_TABSTOP | BS_PUSHBUTTON, x, y, w, 30, id);
}

void Group(const wchar_t *text, int x, int y, int w, int h)
{
    Make(L"BUTTON", text, BS_GROUPBOX, x, y, w, h, -1, g_bold);
}

void Build()
{
    const int m = 14, W = 760;
    Group(pw::T(L"Status"), m, 8, W - 2 * m, 168);
    g_status = Make(L"STATIC", L"", SS_LEFT, m + 12, 30, W - 2 * m - 24, 134, IdStatus);
    HFONT mono = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
    SendMessageW(g_status, WM_SETFONT, reinterpret_cast<WPARAM>(mono), TRUE);

    int y = 186;
    Group(pw::T(L"Plasma install"), m, y, W - 2 * m, 66);
    g_root = Make(L"STATIC", L"", SS_LEFT | SS_PATHELLIPSIS, m + 12, y + 30, 450, 22, IdRoot);
    Button(pw::T(L"Browse..."), 490, y + 24, 110, IdBrowse);
    Button(pw::T(L"Install..."), 610, y + 24, 122, IdInstall);

    y += 76;
    Group(pw::T(L"Plasma session"), m, y, W - 2 * m, 104);
    g_actionButtons.push_back(Button(pw::T(L"Start Plasma"), m + 12, y + 26, 170, IdStart));
    g_actionButtons.push_back(Button(pw::T(L"Stop Plasma"), m + 192, y + 26, 170, IdStop));
    g_actionButtons.push_back(Button(pw::T(L"Import Windows taskbar pins"), m + 372, y + 26, 260, IdImportTaskbar));
    g_actionButtons.push_back(Button(pw::T(L"Test without Explorer"), m + 12, y + 62, 200, IdTest));
    Make(L"STATIC", pw::T(L"Explorer returns after (min):"), SS_LEFT, m + 222, y + 68, 200, 22, -1);
    g_minutes = Make(L"EDIT", L"10", WS_BORDER | ES_NUMBER | ES_CENTER, m + 424, y + 66, 46, 24, IdTestMinutes);
    g_actionButtons.push_back(Button(pw::T(L"End test"), m + 482, y + 62, 120, IdStopTest));

    y += 114;
    Group(pw::T(L"Windows Explorer"), m, y, W - 2 * m, 68);
    Button(pw::T(L"Close Explorer"), m + 12, y + 26, 170, IdExplorerExit);
    Button(pw::T(L"Start Explorer"), m + 192, y + 26, 170, IdExplorerStart);
    Button(pw::T(L"Restart Explorer"), m + 372, y + 26, 170, IdExplorerRestart);

    y += 78;
    Group(pw::T(L"Shell at sign-in (this user only)"), m, y, W - 2 * m, 68);
    g_actionButtons.push_back(Button(pw::T(L"Use Plasma as shell"), m + 12, y + 26, 170, IdShellPlasma));
    Button(pw::T(L"Back to Explorer"), m + 192, y + 26, 170, IdShellExplorer);
    Button(pw::T(L"Back up setting"), m + 372, y + 26, 150, IdShellBackup);
    Button(pw::T(L"Restore backup"), m + 532, y + 26, 150, IdShellRestore);

    y += 78;
    Make(L"STATIC", pw::T(L"Log"), SS_LEFT, m, y + 6, 100, 22, -1, g_bold);
    Button(pw::T(L"Open logs folder"), W - m - 210, y, 210, IdLogs);
    g_log = Make(L"EDIT", L"", WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, m, y + 36, W - 2 * m, 150, IdLog);
    SendMessageW(g_log, WM_SETFONT, reinterpret_cast<WPARAM>(mono), TRUE);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g_wnd = hwnd;
        Build();
        RefreshStatus();
        SetTimer(hwnd, kRefreshTimer, 2000, nullptr);
        return 0;
    case WM_TIMER:
        RefreshStatus();
        return 0;
    case WM_APP_LOG: {
        std::wstring *line = reinterpret_cast<std::wstring *>(lp);
        AppendLog(pw::TrLog(*line));
        delete line;
        return 0;
    }
    case WM_APP_DONE:
        InterlockedExchange(&g_busy, 0);
        RefreshStatus();
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IdBrowse)
            Browse();
        else if (id == IdInstall) {
            std::wstring root = pw::RunInstallWizard(hwnd, g_font, g_bold);
            if (!root.empty()) {
                g_rootPath = root;
                UiLog(L"Plasma installed in " + root);
            }
            RefreshStatus();
        }
        else if (id == IdLogs)
            ShellExecuteW(hwnd, L"open", pw::SessionDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        else if (id >= IdStart && id <= IdShellRestore && id != IdTestMinutes)
            RunJob(id);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---- command line -------------------------------------------------------------------

void ConsoleLog(const std::wstring &line)
{
    LogToFile(line);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (out && out != INVALID_HANDLE_VALUE) {
        std::wstring w = pw::TrLog(line) + L"\n";
        DWORD n;
        if (!WriteConsoleW(out, w.c_str(), DWORD(w.size()), &n, nullptr)) {
            int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
            std::string u(len, '\0');
            WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), u.data(), len, nullptr, nullptr);
            WriteFile(out, u.data(), DWORD(u.size()), &n, nullptr);
        }
    }
}

// Shell mode: Winlogon starts us instead of explorer.exe.
int RunSession()
{
    const std::wstring root = pw::FindRoot();
    auto log = [](const std::wstring &l) { LogToFile(L"[session] " + l); };
    if (!pw::StartSession(root, log)) {
        log(L"Plasma failed to start - starting Explorer instead");
        pw::ExplorerStart(log);
        return 1;
    }
    std::vector<ULONGLONG> crashes;
    for (;;) {
        Sleep(2000);
        if (pw::IsRunning(root, L"plasmashell.exe"))
            continue;
        // plasmashell may restart itself (KCrash); give it a moment
        Sleep(5000);
        if (pw::IsRunning(root, L"plasmashell.exe"))
            continue;
        ULONGLONG now = GetTickCount64();
        crashes.push_back(now);
        while (!crashes.empty() && now - crashes.front() > 120000)
            crashes.erase(crashes.begin());
        if (crashes.size() >= 3) {
            log(L"plasmashell exited 3 times within 2 minutes - starting Explorer");
            pw::ExplorerStart(log);
            return 1;
        }
        log(L"plasmashell is gone - restarting it");
        if (!pw::StartSession(root, log)) {
            pw::ExplorerStart(log);
            return 1;
        }
    }
}

int RunCli(int argc, wchar_t **argv)
{
    AttachConsole(ATTACH_PARENT_PROCESS);
    // Children (dbus-daemon, plasmashell, ...) outlive this command; if they
    // inherited our stdout pipe, "plasma-windows --start | tail" never ends.
    for (DWORD std : {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE})
        SetHandleInformation(GetStdHandle(std), HANDLE_FLAG_INHERIT, 0);
    const std::wstring cmd = argv[1], arg = argc > 2 ? argv[2] : L"";
    const std::wstring root = pw::FindRoot();
    auto &log = ConsoleLog;
    if (cmd == L"--session")
        return RunSession();
    if (cmd == L"--run")
        return pw::RunStartMenuApp(arg) ? 0 : 1;
    if (cmd == L"--restart") // --restart <component>: plasmashell, trayhost, krunner, ... (components.cpp)
        return pw::RestartComponent(root, arg, log) ? 0 : 1;
    if (cmd == L"--refresh-apps")
        return pw::RefreshStartMenuEntries(root, log) > 0 ? 0 : 1;
    if (cmd == L"--open")
        return pw::OpenFolder(root, arg) ? 0 : 1;
    if (cmd == L"--check-runtime")
        // --check-runtime <dir> [build root]: used by make-release-package
        return pw::CheckRuntime(arg.empty() ? root : arg, argc > 3 ? argv[3] : L"", log) ? 1 : 0;
    if (cmd == L"--check-system") {
        int failed = 0;
        for (const auto &r : pw::CheckSystem(arg.empty() ? pw::DefaultInstallDir() : arg)) {
            const wchar_t *mark = r.state == pw::CheckState::Ok ? L"ok   " : r.state == pw::CheckState::Warning ? L"warn " : L"FAIL ";
            log(mark + std::wstring(pw::T(r.title.c_str())) + L": " + r.detail);
            failed += r.state == pw::CheckState::Failed;
        }
        return failed ? 1 : 0;
    }
    if (cmd == L"--import-taskbar")
        return pw::ImportTaskbar(root, log) ? 0 : 1;
    if (cmd == L"--guard")
        return pw::RunGuard(_wtoi(arg.c_str()));
    if (cmd == L"--start")
        return pw::StartSession(root, log) ? 0 : 1;
    if (cmd == L"--stop") {
        pw::StopSession(root, log);
        return 0;
    }
    if (cmd == L"--test")
        return pw::StartTest(root, arg.empty() ? 10 : _wtoi(arg.c_str()), log) ? 0 : 1;
    if (cmd == L"--stop-test") {
        pw::StopTest(root, log);
        return 0;
    }
    if (cmd == L"--explorer") {
        if (arg == L"start")
            return pw::ExplorerStart(log) ? 0 : 1;
        if (arg == L"exit")
            return pw::ExplorerExit(log) ? 0 : 1;
        if (arg == L"restart")
            return pw::ExplorerRestart(log) ? 0 : 1;
    }
    if (cmd == L"--shell") {
        if (arg == L"plasma")
            return pw::ShellUsePlasma(root, log) ? 0 : 1;
        if (arg == L"explorer")
            return pw::ShellUseExplorer(log) ? 0 : 1;
        if (arg == L"backup")
            return pw::ShellBackupNow(log) ? 0 : 1;
        if (arg == L"restore")
            return pw::ShellRestore(log) ? 0 : 1;
        if (arg == L"status") {
            std::wstring v = pw::ShellValue();
            log(L"shell: " + (v.empty() ? std::wstring(L"(Windows default)") : v));
            log(L"backup: " + pw::ShellBackup());
            return 0;
        }
    }
    if (cmd == L"--install") {
        // --install [zip|-] [target]: no zip or "-" downloads the latest release
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        std::wstring zip = (arg == L"-") ? L"" : arg, target = argc > 3 ? argv[3] : pw::DefaultInstallDir(), err;
        auto progress = [](void *, int pct, const std::wstring &text) { ConsoleLog(std::to_wstring(pct) + L"% " + text); };
        bool ok = pw::InstallRuntime(target, zip, progress, nullptr, err);
        if (!ok)
            log(L"ERROR: " + err);
        return ok ? 0 : 1;
    }
    if (cmd == L"--status") {
        log(L"windows: " + pw::WindowsVersionText());
        log(L"root: " + (root.empty() ? std::wstring(L"(not found)") : root));
        log(L"plasma running: " + YesNo(!root.empty() && pw::IsRunning(root, L"plasmashell.exe")));
        log(L"explorer running: " + YesNo(pw::ExplorerRunning()));
        log(L"test mode: " + std::wstring(pw::TestActive() ? L"active" : L"off"));
        std::wstring v = pw::ShellValue();
        log(L"shell: " + (v.empty() ? std::wstring(L"(Windows default)") : v));
        return 0;
    }
    log(L"usage: plasma-windows.exe [--start | --stop | --test [min] | --stop-test | --explorer start|exit|restart |"
        L" --shell plasma|explorer|backup|restore|status | --restart <part> | --status]");
    return 2;
}

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show)
{
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc > 1)
        return RunCli(argc, argv);

    // No arguments: the Qt control panel when it is installed; this Win32
    // panel stays as the fallback that works even if Qt cannot start.
    {
        const std::wstring app = pw::FindRoot() + L"\\bin\\plasma-windows-app.exe";
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        std::wstring cmd = L"\"" + app + L"\"";
        if (GetFileAttributesW(app.c_str()) != INVALID_FILE_ATTRIBUTES
            && CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return 0;
        }
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    NONCLIENTMETRICSW ncm{sizeof(ncm)};
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    ncm.lfMessageFont.lfHeight = -15;
    g_font = CreateFontIndirectW(&ncm.lfMessageFont);
    ncm.lfMessageFont.lfWeight = FW_SEMIBOLD;
    g_bold = CreateFontIndirectW(&ncm.lfMessageFont);
    g_rootPath = pw::FindRoot();

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.lpszClassName = L"PlasmaWindowsLauncher";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);

    RECT r{0, 0, 760, 760};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), FALSE);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Plasma for Windows", WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), CW_USEDEFAULT,
                                CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    ShowWindow(hwnd, show);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return 0;
}
