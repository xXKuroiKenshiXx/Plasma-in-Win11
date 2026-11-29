// startmenu.h - Windows programs in Plasma's launcher (Kickoff, KRunner).
//
// Native replacement of the old PowerShell bridge: the Windows Start menu
// list (shell:AppsFolder: classic programs and Store apps alike) becomes
// .desktop entries in %LOCALAPPDATA%\applications with the icons Windows
// shows, then ksycoca is rebuilt so Plasma sees them.
#pragma once

#include "core.h"

#include <string>

namespace pw {

// Writes the entries (removing ones for uninstalled programs) and rebuilds
// ksycoca. Returns the number of programs. Run by "--refresh-apps" in its
// own process at session start.
int RefreshStartMenuEntries(const std::wstring &root, const Log &log);

// Starts a program by its Start menu id (AppUserModelID or parsing path),
// through the shell, without explorer.exe: the Exec line of every entry.
bool RunStartMenuApp(const std::wstring &id);

// One-shot copy of the Windows taskbar pins into the Plasma task manager.
bool ImportTaskbarPins(const std::wstring &root, const Log &log);

} // namespace pw
