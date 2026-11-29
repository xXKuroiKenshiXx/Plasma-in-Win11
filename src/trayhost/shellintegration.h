/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#pragma once

#include <windows.h>

// Changes the tray host makes while Plasma replaces Explorer (each takes
// true to apply and false to undo; all per-user and reversible).

// System-drawn Alt+Tab (AltTabSettings=1); pw-taskswitcher draws the Plasma one on top.
void classicAltTab(bool on);
// Folders and drives opened by Windows programs go to Dolphin.
void dolphinForFolders(bool on);
// Register the Windows shell window so explorer.exe only opens folders.
void ownShellWindow(bool own);
// Hide minimized windows' title bars (the Plasma task manager lists them).
void hideMinimizedWindows(bool hide);

// End the Windows shell UI hosts that only serve Explorer's taskbar
// (Search box UI); Windows starts them again with Explorer.
void closeIdleShellHosts();

// A Shell_TrayWnd owned by another process: Explorer's notification area.
bool otherTrayExists();
