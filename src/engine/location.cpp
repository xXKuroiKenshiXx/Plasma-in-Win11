// location.cpp - where the Plasma runtime is installed and which processes belong to it
#include "core.h"
#include "internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

namespace pw {

bool IsValidRoot(const std::wstring &root)
{
    return !root.empty() && FileExists(Trim(root) + L"\\bin\\plasmashell.exe");
}

std::wstring FindRoot()
{
    std::vector<std::wstring> candidates = {Env(L"CRAFT_ROOT"), Env(L"PLASMA_WINDOWS_ROOT"), RegRead(HKEY_CURRENT_USER, kSettingsKey, L"Root")};
    std::wstring exeDir = Parent(ExePath());
    candidates.push_back(exeDir);
    candidates.push_back(Parent(exeDir));
    for (auto &c : candidates)
        if (IsValidRoot(c))
            return Trim(c);
    return {};
}

void SaveRoot(const std::wstring &root)
{
    RegWrite(HKEY_CURRENT_USER, kSettingsKey, L"Root", Trim(root));
}

std::wstring SessionDir()
{
    std::wstring d = LocalAppData() + L"\\plasma-win-session";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

bool IsRunning(const std::wstring &root, const wchar_t *exeName)
{
    for (auto &p : FindProcesses(exeName))
        if (root.empty() || UnderRoot(p.image, root))
            return true;
    return false;
}

} // namespace pw
