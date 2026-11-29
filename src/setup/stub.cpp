// stub.cpp - PlasmaForWindows.exe: the one file users download.
//
// Layout of the file: [this stub][zip with the Qt app and its Qt DLLs]
// [32-byte version id][8-byte zip size][8-byte magic "PWAPPZIP"]. On start
// it unpacks the zip once into %LOCALAPPDATA%\plasma-windows\app\<id>
// (Windows' own tar.exe reads zip), then starts plasma-windows-app.exe with
// the same arguments. Later starts reuse the unpacked copy. No dependencies:
// static CRT, Win32 only.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>

#include <string>

namespace {

const char kMagic[8] = {'P', 'W', 'A', 'P', 'P', 'Z', 'I', 'P'};
const int kIdSize = 32;

struct Payload {
    unsigned long long offset = 0, size = 0;
    std::wstring id;
};

std::wstring ExePath()
{
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return buf;
}

bool ReadPayload(const std::wstring &exe, Payload &p)
{
    HANDLE f = CreateFileW(exe.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER total{};
    GetFileSizeEx(f, &total);
    char trailer[kIdSize + 16];
    LARGE_INTEGER pos;
    pos.QuadPart = total.QuadPart - LONGLONG(sizeof(trailer));
    DWORD n = 0;
    bool ok = pos.QuadPart > 0 && SetFilePointerEx(f, pos, nullptr, FILE_BEGIN) && ReadFile(f, trailer, sizeof(trailer), &n, nullptr) && n == sizeof(trailer)
        && memcmp(trailer + kIdSize + 8, kMagic, 8) == 0;
    if (ok) {
        memcpy(&p.size, trailer + kIdSize, 8);
        p.offset = pos.QuadPart - p.size;
        for (int i = 0; i < kIdSize && trailer[i]; ++i)
            p.id += wchar_t(trailer[i]);
        ok = p.size > 0 && p.size < unsigned long long(pos.QuadPart) && !p.id.empty();
    }
    CloseHandle(f);
    return ok;
}

bool CopyRange(const std::wstring &src, unsigned long long offset, unsigned long long size, const std::wstring &dst)
{
    HANDLE in = CreateFileW(src.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    HANDLE out = CreateFileW(dst.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    bool ok = in != INVALID_HANDLE_VALUE && out != INVALID_HANDLE_VALUE;
    LARGE_INTEGER pos;
    pos.QuadPart = LONGLONG(offset);
    ok = ok && SetFilePointerEx(in, pos, nullptr, FILE_BEGIN);
    static char buf[1 << 20];
    while (ok && size) {
        DWORD want = DWORD(size < sizeof(buf) ? size : sizeof(buf)), got = 0, put = 0;
        ok = ReadFile(in, buf, want, &got, nullptr) && got == want && WriteFile(out, buf, got, &put, nullptr) && put == got;
        size -= got;
    }
    if (in != INVALID_HANDLE_VALUE)
        CloseHandle(in);
    if (out != INVALID_HANDLE_VALUE)
        CloseHandle(out);
    return ok;
}

bool Run(std::wstring cmd, bool wait)
{
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return false;
    DWORD code = 0;
    if (wait) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

// Small "preparing" window shown only during the first unpack.
HWND Splash()
{
    WNDCLASSW wc{};
    wc.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
        if (m == WM_PAINT) {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT r;
            GetClientRect(h, &r);
            HBRUSH bg = CreateSolidBrush(RGB(16, 19, 33));
            FillRect(dc, &r, bg);
            DeleteObject(bg);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(244, 246, 251));
            HFONT font = CreateFontW(-20, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Variable Display");
            HGDIOBJ old = SelectObject(dc, font);
            const wchar_t *text = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH ? L"Preparando Plasma para Windows..." : L"Preparing Plasma for Windows...";
            DrawTextW(dc, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dc, old);
            DeleteObject(font);
            EndPaint(h, &ps);
            return 0;
        }
        return DefWindowProcW(h, m, w, l);
    };
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"PlasmaForWindowsSetupSplash";
    wc.hCursor = LoadCursorW(nullptr, IDC_WAIT);
    RegisterClassW(&wc);
    const int w = 440, h = 120;
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, L"Plasma for Windows", WS_POPUP | WS_VISIBLE,
                                (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr,
                                wc.hInstance, nullptr);
    UpdateWindow(hwnd);
    return hwnd;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    const std::wstring exe = ExePath();
    Payload payload;
    if (!ReadPayload(exe, payload)) {
        MessageBoxW(nullptr, L"This download is damaged. Please download PlasmaForWindows.exe again.", L"Plasma for Windows", MB_ICONERROR);
        return 1;
    }

    wchar_t *local = nullptr;
    SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local);
    const std::wstring base = std::wstring(local) + L"\\plasma-windows\\app";
    CoTaskMemFree(local);
    const std::wstring dir = base + L"\\" + payload.id;
    const std::wstring app = dir + L"\\plasma-windows-app.exe";
    const std::wstring marker = dir + L"\\.unpacked";

    if (GetFileAttributesW(marker.c_str()) == INVALID_FILE_ATTRIBUTES) {
        HWND splash = Splash();
        SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
        wchar_t tmp[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp);
        const std::wstring zip = std::wstring(tmp) + L"plasma-windows-app-" + payload.id + L".zip";
        wchar_t sys[MAX_PATH];
        GetSystemDirectoryW(sys, MAX_PATH);
        const bool ok = CopyRange(exe, payload.offset, payload.size, zip)
            && Run(L"\"" + std::wstring(sys) + L"\\tar.exe\" -xf \"" + zip + L"\" -C \"" + dir + L"\"", true);
        DeleteFileW(zip.c_str());
        DestroyWindow(splash);
        if (!ok || GetFileAttributesW(app.c_str()) == INVALID_FILE_ATTRIBUTES) {
            MessageBoxW(nullptr, L"Plasma for Windows could not be unpacked (disk full or no access to %LOCALAPPDATA%).", L"Plasma for Windows",
                        MB_ICONERROR);
            return 1;
        }
        CloseHandle(CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr));
    }

    // forward our arguments (everything after the program name)
    std::wstring args = GetCommandLineW();
    if (!args.empty() && args[0] == L'"') {
        args = args.substr(args.find(L'"', 1) + 1);
    } else {
        const size_t space = args.find(L' ');
        args = space == std::wstring::npos ? L"" : args.substr(space);
    }
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"\"" + app + L"\"" + args;
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi))
        return 1;
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
