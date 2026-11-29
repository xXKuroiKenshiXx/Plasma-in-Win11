// core.h - the plasma-windows engine (no UI): session, Explorer, shell, install.
//
// Native port of tools\plasma-common.cmd, plasma-test-*.cmd, switch-shell.cmd
// and shell-registry.ps1. Pure Win32: it must work while no shell runs.
#pragma once

#include <functional>
#include <string>

namespace pw {

using Log = std::function<void(const std::wstring &)>;

// ---- install location ------------------------------------------------------
// Resolution order: CRAFT_ROOT, PLASMA_WINDOWS_ROOT, saved setting
// (HKCU\Software\plasma-windows\Root), the exe's folder and its parent
// (portable package layout). No machine-specific fallback.
std::wstring FindRoot();
bool IsValidRoot(const std::wstring &root); // <root>\bin\plasmashell.exe exists
void SaveRoot(const std::wstring &root);
// Opens a folder in Dolphin with the Plasma environment (bus, KDE theme).
bool OpenFolder(const std::wstring &root, const std::wstring &path);
// One-shot copy of the Windows taskbar pins into the Plasma task manager.
bool ImportTaskbar(const std::wstring &root, const Log &log);
std::wstring SessionDir(); // %LOCALAPPDATA%\plasma-win-session (created)

// ---- processes ---------------------------------------------------------------
// Only processes whose image lives under <root>\bin are touched.
bool IsRunning(const std::wstring &root, const wchar_t *exeName);

// ---- Explorer ------------------------------------------------------------------
bool ExplorerRunning(); // a Shell_TrayWnd exists
// Clean exit (same as "Exit Explorer"); a clean exit is not restarted by
// Winlogon, unlike a forced kill.
bool ExplorerExit(const Log &log);
bool ExplorerStart(const Log &log);
bool ExplorerRestart(const Log &log);

// ---- Plasma session ------------------------------------------------------------
bool StartSession(const std::wstring &root, const Log &log);
void StopSession(const std::wstring &root, const Log &log);
// Explorer OFF / Plasma ON; Explorer returns after guardMinutes (0 = never)
// unless StopTest runs first. The guard is a detached copy of this exe.
bool StartTest(const std::wstring &root, int guardMinutes, const Log &log);
void StopTest(const std::wstring &root, const Log &log);
bool TestActive();
int RunGuard(int minutes); // entry point of the detached guard process

// ---- per-user shell (HKCU Winlogon\Shell only) ---------------------------------
std::wstring ShellValue();   // empty = not set (Windows default applies)
std::wstring ShellBackup();  // empty = no backup
bool ShellBackupNow(const Log &log);
bool ShellUsePlasma(const std::wstring &root, const Log &log); // backs up first
bool ShellUseExplorer(const Log &log); // removes the per-user value
bool ShellRestore(const Log &log);
std::wstring PlasmaShellCommand(const std::wstring &root);

std::wstring WindowsVersionText();

} // namespace pw
