// installer.h - guided installer (Next / Next / Finish) for the runtime zip.
#pragma once

#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace pw {

// Release asset the installer downloads (tools\make-release-package.ps1).
extern const wchar_t kReleaseZipUrl[];

// Modal wizard. Returns the installed root, or empty if cancelled/failed.
std::wstring RunInstallWizard(HWND owner, HFONT font, HFONT bold);

// Non-UI install, also used by "--install [zip]". progress(0..100, text).
using Progress = void (*)(void *ctx, int percent, const std::wstring &text);
bool InstallRuntime(const std::wstring &target, const std::wstring &localZip, Progress progress, void *ctx, std::wstring &error);

std::wstring DefaultInstallDir();

} // namespace pw
