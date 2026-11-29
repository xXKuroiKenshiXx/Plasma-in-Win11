// util.cpp - small Win32 helpers shared by the launcher modules
#include "core.h"
#include "internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>

#include <cwctype>
#include <vector>

namespace pw {

std::wstring Env(const wchar_t *name)
{
    wchar_t buf[32768];
    DWORD n = GetEnvironmentVariableW(name, buf, 32768);
    return (n > 0 && n < 32768) ? std::wstring(buf, n) : std::wstring();
}

bool FileExists(const std::wstring &p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirExists(const std::wstring &p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring Trim(std::wstring s)
{
    while (!s.empty() && (s.back() == L'\\' || s.back() == L'/' || iswspace(s.back())))
        s.pop_back();
    return s;
}

std::wstring Lower(std::wstring s)
{
    for (auto &c : s)
        c = (wchar_t)towlower(c);
    return s;
}

std::wstring ExePath()
{
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 4);
    return std::wstring(buf, n);
}

std::wstring Parent(const std::wstring &p)
{
    size_t i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? std::wstring() : p.substr(0, i);
}

std::wstring EnginePath(const std::wstring &root)
{
    for (const std::wstring &dir : {root, Parent(ExePath())}) {
        const std::wstring exe = dir + L"\\plasma-windows.exe";
        if (FileExists(exe))
            return exe;
    }
    return ExePath();
}

std::wstring LocalAppData()
{
    PWSTR path = nullptr;
    std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path)))
        r = path;
    CoTaskMemFree(path);
    return r;
}

std::wstring RegRead(HKEY root, const wchar_t *key, const wchar_t *value)
{
    wchar_t buf[2048];
    DWORD size = sizeof(buf);
    if (RegGetValueW(root, key, value, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, nullptr, buf, &size) != ERROR_SUCCESS)
        return {};
    return buf;
}

bool RegWrite(HKEY root, const wchar_t *key, const wchar_t *value, const std::wstring &data)
{
    return RegSetKeyValueW(root, key, value, REG_SZ, data.c_str(), DWORD((data.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool WriteFileUtf8(const std::wstring &path, const std::string &content)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD w = 0;
    BOOL ok = WriteFile(h, content.data(), DWORD(content.size()), &w, nullptr);
    CloseHandle(h);
    return ok && w == content.size();
}

std::string ToUtf8(const std::wstring &s)
{
    if (s.empty())
        return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0, nullptr, nullptr);
    std::string r(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), int(s.size()), r.data(), n, nullptr, nullptr);
    return r;
}

// Recursive copy, overwriting; mirrors "xcopy /e /i /y".
int CopyTree(const std::wstring &src, const std::wstring &dst)
{
    int copied = 0;
    CreateDirectoryW(dst.c_str(), nullptr);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((src + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..")
            continue;
        std::wstring s = src + L"\\" + name, d = dst + L"\\" + name;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            copied += CopyTree(s, d);
            continue;
        }
        // unchanged files (same size and time) are skipped: the mirror runs
        // at every session start
        WIN32_FILE_ATTRIBUTE_DATA existing;
        if (GetFileAttributesExW(d.c_str(), GetFileExInfoStandard, &existing) && existing.nFileSizeLow == fd.nFileSizeLow
            && existing.nFileSizeHigh == fd.nFileSizeHigh && CompareFileTime(&existing.ftLastWriteTime, &fd.ftLastWriteTime) == 0)
            continue;
        if (CopyFileW(s.c_str(), d.c_str(), FALSE))
            ++copied;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return copied;
}

std::vector<ProcInfo> FindProcesses(const wchar_t *exeName)
{
    std::vector<ProcInfo> out;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return out;
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, exeName) != 0)
            continue;
        ProcInfo info{pe.th32ProcessID, {}};
        if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID)) {
            wchar_t buf[MAX_PATH * 4];
            DWORD n = MAX_PATH * 4;
            if (QueryFullProcessImageNameW(p, 0, buf, &n))
                info.image.assign(buf, n);
            CloseHandle(p);
        }
        out.push_back(info);
    }
    CloseHandle(snap);
    return out;
}

bool UnderRoot(const std::wstring &image, const std::wstring &root)
{
    std::wstring bin = Lower(Trim(root) + L"\\bin\\");
    return Lower(image).rfind(bin, 0) == 0;
}

int KillUnderRoot(const std::wstring &root, const wchar_t *exeName)
{
    int n = 0;
    for (auto &p : FindProcesses(exeName)) {
        if (!UnderRoot(p.image, root))
            continue;
        if (HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, p.pid)) {
            if (TerminateProcess(h, 0)) {
                WaitForSingleObject(h, 3000);
                ++n;
            }
            CloseHandle(h);
        }
    }
    return n;
}

// Starts a process; cwd = its folder. stdout/stderr go to logFile if given.
bool Spawn(const std::wstring &exe, const std::wstring &args, const std::wstring &logFile, const Log &log, bool wait, DWORD waitMs)
{
    std::wstring cmd = L"\"" + exe + L"\"" + (args.empty() ? L"" : L" " + args);
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    HANDLE out = INVALID_HANDLE_VALUE;
    if (!logFile.empty()) {
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        out = CreateFileW(logFile.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out != INVALID_HANDLE_VALUE) {
            si.dwFlags |= STARTF_USESTDHANDLES;
            si.hStdOutput = out;
            si.hStdError = out;
            si.hStdInput = nullptr;
        }
    }
    std::wstring cwd = Parent(exe);
    BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, out != INVALID_HANDLE_VALUE, CREATE_NO_WINDOW, nullptr, cwd.c_str(), &si, &pi);
    if (out != INVALID_HANDLE_VALUE)
        CloseHandle(out);
    if (!ok) {
        log(L"ERROR: could not start " + exe + L" (error " + std::to_wstring(GetLastError()) + L")");
        return false;
    }
    if (wait)
        WaitForSingleObject(pi.hProcess, waitMs);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

bool BusListening()
{
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return false;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    bool ok = false;
    if (s != INVALID_SOCKET) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(kBusPort);
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        ok = connect(s, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0;
        closesocket(s);
    }
    WSACleanup();
    return ok;
}

} // namespace pw
