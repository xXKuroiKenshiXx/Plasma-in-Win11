// internal.h - helpers and constants shared by the launcher modules.
// Not part of the launcher API (that is core.h).
#pragma once

#include "core.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>
#include <vector>

namespace pw {

// ---- constants ----------------------------------------------------------------
inline constexpr wchar_t kSettingsKey[] = L"Software\\plasma-windows";
inline constexpr wchar_t kWinlogonKey[] = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon";
inline constexpr wchar_t kBusAddress[] = L"tcp:host=127.0.0.1,port=12443";
inline constexpr unsigned short kBusPort = 12443;
inline constexpr UINT kExplorerExitMsg = WM_USER + 436; // 0x5B4, "Exit Explorer"

// ---- util.cpp: strings, files, registry, processes ------------------------------
std::wstring Env(const wchar_t *name);
bool FileExists(const std::wstring &p);
bool DirExists(const std::wstring &p);
std::wstring Trim(std::wstring s);
std::wstring Lower(std::wstring s);
std::wstring ExePath();
// The native plasma-windows.exe (Winlogon shell entry, guard, folder verb).
// The Qt app shares this code but must never register itself for those.
std::wstring EnginePath(const std::wstring &root);
std::wstring Parent(const std::wstring &p);
std::wstring LocalAppData();
std::wstring RegRead(HKEY root, const wchar_t *key, const wchar_t *value);
bool RegWrite(HKEY root, const wchar_t *key, const wchar_t *value, const std::wstring &data);
bool WriteFileUtf8(const std::wstring &path, const std::string &content);
std::string ToUtf8(const std::wstring &s);
int CopyTree(const std::wstring &src, const std::wstring &dst);

struct ProcInfo {
    DWORD pid;
    std::wstring image;
};
std::vector<ProcInfo> FindProcesses(const wchar_t *exeName);
bool UnderRoot(const std::wstring &image, const std::wstring &root);
int KillUnderRoot(const std::wstring &root, const wchar_t *exeName);
bool Spawn(const std::wstring &exe, const std::wstring &args, const std::wstring &logFile, const Log &log, bool wait = false,
           DWORD waitMs = 120000);
bool BusListening(); // the session bus answers on 127.0.0.1:kBusPort

// ---- environment.cpp ----------------------------------------------------------------
void SetupEnvironment(const std::wstring &root); // PATH, Qt/KDE variables, bus address
void MirrorData(const std::wstring &root, const Log &log);
void WriteMenu(const std::wstring &root, const Log &log);

// ---- trayhost.cpp ----------------------------------------------------------------------
void StartTrayHost(const std::wstring &root, const Log &log);
void RestoreTrayHostSettings();

} // namespace pw
