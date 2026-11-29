// check.cpp - compatibility check and runtime integrity check.
#include "check.h"
#include "installer.h"
#include "internal.h"

#include <winhttp.h>

#include "../windows/WindowsVersion.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>

namespace pw {

namespace {

// ---- system ----------------------------------------------------------------------

CheckResult CheckWindows()
{
    using namespace WindowsCompat;
    const Version v = WindowsVersion::current();
    const std::wstring text = WindowsVersionText();
    if (v.build >= 26100)
        return {L"Windows 11 24H2 or newer", text, CheckState::Ok};
    if (v.build >= 22000)
        return {L"Windows 11 24H2 or newer", text + L" - works, tested on 24H2/25H2", CheckState::Warning};
    return {L"Windows 11 24H2 or newer", text + L" - Windows 10 is not supported by this build", CheckState::Failed};
}

CheckResult CheckArchitecture()
{
    SYSTEM_INFO si{};
    GetNativeSystemInfo(&si);
    const bool x64 = si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64;
    return {L"64-bit (x64) processor", x64 ? L"x64" : L"not x64", x64 ? CheckState::Ok : CheckState::Failed};
}

CheckResult CheckDiskSpace(const std::wstring &targetDir)
{
    // the drive of the target, even if the folder does not exist yet
    std::wstring probe = targetDir;
    while (!probe.empty() && !DirExists(probe))
        probe = Parent(probe);
    ULARGE_INTEGER free{};
    if (probe.empty() || !GetDiskFreeSpaceExW(probe.c_str(), &free, nullptr, nullptr))
        return {L"Free disk space", L"cannot read the target drive", CheckState::Failed};
    const unsigned long long mb = free.QuadPart / (1024ull * 1024ull);
    const std::wstring text = std::to_wstring(mb / 1024) + L"." + std::to_wstring((mb % 1024) / 103) + L" GB";
    // download (~0.45 GB) and the extracted runtime (~1.2 GB)
    return {L"Free disk space", text, mb >= 2048 ? CheckState::Ok : CheckState::Failed};
}

CheckResult CheckDownload()
{
    URL_COMPONENTS uc{sizeof(uc)};
    wchar_t host[256], path[1024];
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1024;
    std::wstring url = std::wstring(kReleaseZipUrl) + L".sha256";
    bool ok = false;
    DWORD status = 0;
    if (WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) {
        HINTERNET s = WinHttpOpen(L"plasma-windows-check/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
        HINTERNET c = s ? WinHttpConnect(s, host, uc.nPort, 0) : nullptr;
        HINTERNET r = c ? WinHttpOpenRequest(c, L"HEAD", path, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr;
        if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
            DWORD size = sizeof(status);
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
            ok = status == 200;
        }
        for (HINTERNET h : {r, c, s})
            if (h)
                WinHttpCloseHandle(h);
    }
    if (ok)
        return {L"Download available (GitHub)", L"github.com", CheckState::Ok};
    return {L"Download available (GitHub)", status ? L"HTTP " + std::to_wstring(status) : std::wstring(L"no connection - you can install from a zip"),
            CheckState::Warning};
}

// ---- runtime ----------------------------------------------------------------------

// Names of the DLLs in a PE file's import table (PE32 and PE32+).
std::vector<std::string> PeImports(const std::wstring &path)
{
    std::vector<std::string> out;
    std::ifstream f(path, std::ios::binary);
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)), {});
    auto u16 = [&](size_t o) { return o + 2 <= b.size() ? unsigned(b[o] | b[o + 1] << 8) : 0u; };
    auto u32 = [&](size_t o) { return o + 4 <= b.size() ? unsigned(b[o] | b[o + 1] << 8 | b[o + 2] << 16 | unsigned(b[o + 3]) << 24) : 0u; };
    if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z')
        return out;
    const size_t pe = u32(0x3C);
    if (u32(pe) != 0x4550)
        return out;
    const unsigned sections = u16(pe + 6), optSize = u16(pe + 20);
    const size_t opt = pe + 24;
    const bool plus = u16(opt) == 0x20B;
    const unsigned importRva = u32(opt + (plus ? 112 : 96) + 8);
    if (!importRva)
        return out;
    const size_t secTable = opt + optSize;
    auto toOffset = [&](unsigned rva) -> size_t {
        for (unsigned i = 0; i < sections; ++i) {
            const size_t s = secTable + i * 40;
            const unsigned va = u32(s + 12), size = (std::max)(u32(s + 8), u32(s + 16)), raw = u32(s + 20);
            if (rva >= va && rva < va + size)
                return rva - va + raw;
        }
        return 0;
    };
    for (size_t d = toOffset(importRva); d && d + 20 <= b.size(); d += 20) {
        const unsigned nameRva = u32(d + 12);
        if (!nameRva)
            break;
        size_t n = toOffset(nameRva), e = n;
        if (!n)
            break;
        while (e < b.size() && b[e])
            ++e;
        out.emplace_back(b.begin() + n, b.begin() + e);
    }
    return out;
}

void ListFiles(const std::wstring &dir, std::vector<std::wstring> &out)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        const std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..")
            continue;
        const std::wstring full = dir + L"\\" + name;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            ListFiles(full, out);
        else
            out.push_back(full);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

bool EndsWith(const std::wstring &s, const wchar_t *suffix)
{
    const std::wstring l = Lower(s), x = suffix;
    return l.size() >= x.size() && l.compare(l.size() - x.size(), x.size(), x) == 0;
}

} // namespace

std::vector<CheckResult> CheckSystem(const std::wstring &targetDir)
{
    return {CheckWindows(), CheckArchitecture(), CheckDiskSpace(targetDir), CheckDownload()};
}

int CheckRuntime(const std::wstring &root, const std::wstring &buildRoot, const Log &log)
{
    std::vector<std::wstring> files;
    ListFiles(root, files);
    std::set<std::wstring> runtimeDlls;
    for (const auto &f : files)
        if (EndsWith(f, L".dll"))
            runtimeDlls.insert(Lower(f.substr(f.find_last_of(L'\\') + 1)));

    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    const std::wstring bin = root + L"\\bin";
    int problems = 0, binaries = 0;

    for (const auto &f : files) {
        const std::wstring rel = f.substr(root.size() + 1);
        const std::wstring top = Lower(rel.substr(0, rel.find(L'\\')));
        if ((top == L"bin" || top == L"plugins" || top == L"qml") && (EndsWith(f, L".dll") || EndsWith(f, L".exe"))) {
            ++binaries;
            for (const std::string &dll8 : PeImports(f)) {
                const std::wstring dll(dll8.begin(), dll8.end());
                const std::wstring lower = Lower(dll);
                if (lower.rfind(L"api-ms-win-", 0) == 0 || lower.rfind(L"ext-ms-", 0) == 0)
                    continue;
                if (FileExists(bin + L"\\" + dll) || FileExists(Parent(f) + L"\\" + dll) || FileExists(std::wstring(sys) + L"\\" + dll))
                    continue;
                log(L"missing import: " + rel + L" needs " + dll + (runtimeDlls.count(lower) ? L" (wrong install folder)" : L""));
                ++problems;
            }
        }
        if (!buildRoot.empty()) {
            static const wchar_t *const textTypes[] = {L".desktop", L".knsrc", L".json", L".conf", L".ini", L".service", L".menu"};
            if (std::any_of(std::begin(textTypes), std::end(textTypes), [&](const wchar_t *x) { return EndsWith(f, x); })) {
                std::ifstream in(f, std::ios::binary);
                std::string text((std::istreambuf_iterator<char>(in)), {});
                std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
                // the build root as written with back- or forward slashes
                std::string back = ToUtf8(Lower(buildRoot)), forward = back;
                std::replace(forward.begin(), forward.end(), '\\', '/');
                if (text.find(back) != std::string::npos || text.find(forward) != std::string::npos) {
                    log(L"build path in: " + rel);
                    ++problems;
                }
            }
        }
    }
    log(problems ? std::to_wstring(problems) + L" problem(s) found" : L"runtime check passed (" + std::to_wstring(binaries) + L" binaries)");
    return problems;
}

} // namespace pw
