#include "installer.h"
#include "i18n.h"

#include "core.h"

#include <bcrypt.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <winhttp.h>

#include <cwctype>
#include <string>
#include <vector>

namespace pw {

const wchar_t kReleaseZipUrl[] = L"https://github.com/xXKuroiKenshiXx/plasma-windows-win11/releases/latest/download/plasma-windows-runtime-x64.zip";

namespace {

std::wstring LocalAppData()
{
    PWSTR p = nullptr;
    std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p)))
        r = p;
    CoTaskMemFree(p);
    return r;
}

std::wstring TempDir()
{
    wchar_t buf[MAX_PATH];
    GetTempPathW(MAX_PATH, buf);
    std::wstring d = std::wstring(buf) + L"plasma-windows-install";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}

bool MakeDirs(const std::wstring &path)
{
    return SHCreateDirectoryExW(nullptr, path.c_str(), nullptr) == ERROR_SUCCESS || GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// Download url -> file, following redirects (GitHub release assets redirect).
bool Download(const std::wstring &url, const std::wstring &file, Progress progress, void *ctx, int from, int to, std::wstring &error)
{
    URL_COMPONENTS uc{sizeof(uc)};
    wchar_t host[256], path[2048];
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) {
        error = L"bad URL";
        return false;
    }
    HINTERNET s = WinHttpOpen(L"plasma-windows-installer/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, uc.nPort, 0) : nullptr;
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr;
    bool ok = false;
    if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
        DWORD status = 0, size = sizeof(status);
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
        if (status != 200) {
            error = L"server answered HTTP " + std::to_wstring(status) + (status == 404 ? L" (no release published yet?)" : L"");
        } else {
            wchar_t lenBuf[32] = L"0";
            DWORD lenSize = sizeof(lenBuf);
            WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH, nullptr, lenBuf, &lenSize, nullptr);
            const unsigned long long total = _wcstoui64(lenBuf, nullptr, 10);
            HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f == INVALID_HANDLE_VALUE) {
                error = L"cannot write " + file;
            } else {
                std::vector<char> buf(1 << 20);
                unsigned long long got = 0;
                DWORD n = 0;
                ok = true;
                int last = -1;
                while (WinHttpReadData(r, buf.data(), DWORD(buf.size()), &n) && n > 0) {
                    DWORD w;
                    if (!WriteFile(f, buf.data(), n, &w, nullptr) || w != n) {
                        ok = false;
                        error = pw::T(L"disk write failed");
                        break;
                    }
                    got += n;
                    if (total && progress) {
                        int pct = from + int((to - from) * got / total);
                        if (pct != last) {
                            last = pct;
                            progress(ctx, pct, pw::TrLog(L"Downloading... " + std::to_wstring(got >> 20) + L" / " + std::to_wstring(total >> 20) + L" MB"));
                        }
                    }
                }
                CloseHandle(f);
                if (ok && total && got != total) {
                    ok = false;
                    error = pw::T(L"download incomplete");
                }
            }
        }
    } else if (error.empty()) {
        error = L"connection failed (error " + std::to_wstring(GetLastError()) + L")";
    }
    if (r)
        WinHttpCloseHandle(r);
    if (c)
        WinHttpCloseHandle(c);
    if (s)
        WinHttpCloseHandle(s);
    return ok;
}

std::wstring Sha256(const std::wstring &file)
{
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    std::wstring hex;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
        return hex;
    if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
        HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            std::vector<unsigned char> buf(1 << 20);
            DWORD n;
            while (ReadFile(f, buf.data(), DWORD(buf.size()), &n, nullptr) && n)
                BCryptHashData(h, buf.data(), n, 0);
            CloseHandle(f);
            unsigned char digest[32];
            if (BCryptFinishHash(h, digest, 32, 0) == 0) {
                const wchar_t *x = L"0123456789abcdef";
                for (unsigned char b : digest) {
                    hex += x[b >> 4];
                    hex += x[b & 15];
                }
            }
        }
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return hex;
}

std::wstring ReadSmallFile(const std::wstring &file)
{
    HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return {};
    char buf[512];
    DWORD n = 0;
    ReadFile(f, buf, sizeof(buf) - 1, &n, nullptr);
    CloseHandle(f);
    std::wstring w;
    for (DWORD i = 0; i < n; ++i)
        w += wchar_t(buf[i]);
    return w;
}

// Windows 10+ ships bsdtar as tar.exe; it extracts zip archives.
bool Extract(const std::wstring &zip, const std::wstring &target, std::wstring &error)
{
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring cmd = L"\"" + std::wstring(sys) + L"\\tar.exe\" -xf \"" + zip + L"\" --strip-components=1 -C \"" + target + L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        error = pw::T(L"cannot run tar.exe");
        return false;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (code != 0) {
        error = L"extraction failed (tar exit " + std::to_wstring(code) + L")";
        return false;
    }
    return true;
}

void StartMenuShortcut(const std::wstring &exe)
{
    PWSTR programs = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &programs)))
        return;
    std::wstring lnk = std::wstring(programs) + L"\\Plasma for Windows.lnk";
    CoTaskMemFree(programs);
    IShellLinkW *link = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)))) {
        link->SetPath(exe.c_str());
        link->SetDescription(pw::T(L"Plasma for Windows control panel"));
        IPersistFile *pf = nullptr;
        if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&pf)))) {
            pf->Save(lnk.c_str(), TRUE);
            pf->Release();
        }
        link->Release();
    }
}

} // namespace

std::wstring DefaultInstallDir()
{
    return LocalAppData() + L"\\Programs\\PlasmaWindows";
}

bool InstallRuntime(const std::wstring &target, const std::wstring &localZip, Progress progress, void *ctx, std::wstring &error)
{
    auto report = [&](int p, const std::wstring &t) {
        if (progress)
            progress(ctx, p, t);
    };
    std::wstring zip = localZip;
    if (zip.empty()) {
        const std::wstring tmp = TempDir();
        zip = tmp + L"\\plasma-windows-runtime-x64.zip";
        const std::wstring sum = zip + L".sha256";
        report(0, pw::T(L"Contacting GitHub..."));
        if (!Download(std::wstring(kReleaseZipUrl) + L".sha256", sum, nullptr, nullptr, 0, 0, error))
            return false;
        if (!Download(kReleaseZipUrl, zip, progress, ctx, 0, 80, error))
            return false;
        report(80, pw::T(L"Verifying the download..."));
        std::wstring expected = ReadSmallFile(sum).substr(0, 64);
        for (auto &ch : expected)
            ch = wchar_t(towlower(ch));
        if (expected.size() != 64 || Sha256(zip) != expected) {
            error = pw::T(L"checksum mismatch - the download is damaged, try again");
            return false;
        }
    }
    report(85, pw::T(L"Extracting (this takes a few minutes)..."));
    if (!MakeDirs(target)) {
        error = L"cannot create " + target;
        return false;
    }
    if (!Extract(zip, target, error))
        return false;
    if (!IsValidRoot(target)) {
        error = pw::T(L"the package does not contain bin\\plasmashell.exe");
        return false;
    }
    // Qt takes bin\ as its prefix unless told otherwise (packages built by
    // tools\make-release-package.ps1 already contain this file)
    const std::wstring qtconf = target + L"\\bin\\qt.conf";
    if (GetFileAttributesW(qtconf.c_str()) == INVALID_FILE_ATTRIBUTES) {
        HANDLE f = CreateFileW(qtconf.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            const char conf[] = "[Paths]\r\nPrefix=..\r\n";
            DWORD w;
            WriteFile(f, conf, sizeof(conf) - 1, &w, nullptr);
            CloseHandle(f);
        }
    }
    report(97, pw::T(L"Creating the Start menu shortcut..."));
    SaveRoot(target);
    // the Qt control panel when the runtime has it, the native panel otherwise
    const std::wstring app = target + L"\\bin\\plasma-windows-app.exe";
    StartMenuShortcut(GetFileAttributesW(app.c_str()) != INVALID_FILE_ATTRIBUTES ? app : target + L"\\plasma-windows.exe");
    if (localZip.empty())
        DeleteFileW(zip.c_str());
    report(100, pw::T(L"Plasma is installed."));
    return true;
}

// ---- wizard UI -------------------------------------------------------------------------

namespace {

enum { IdBack = 200, IdNext, IdCancel, IdDir, IdDirBrowse, IdLocalZip, IdZipPath, IdZipBrowse, IdBar, IdStatusText, IdText };
const UINT WM_W_PROGRESS = WM_APP + 10;
const UINT WM_W_DONE = WM_APP + 11;

struct Wizard {
    HWND wnd = nullptr, text, dir, dirBrowse, localZip, zipPath, zipBrowse, bar, status, back, next, cancel;
    HFONT font, bold;
    int page = 0; // 0 welcome, 1 location, 2 progress, 3 finish
    bool working = false, success = false;
    std::wstring result, error;
};

Wizard *g_wiz;

struct Msg {
    int pct;
    std::wstring text;
};

void PostProgress(void *ctx, int pct, const std::wstring &text)
{
    PostMessageW(static_cast<Wizard *>(ctx)->wnd, WM_W_PROGRESS, 0, reinterpret_cast<LPARAM>(new Msg{pct, text}));
}

struct InstallJob {
    Wizard *w;
    std::wstring target, zip;
};

DWORD WINAPI InstallThread(LPVOID p)
{
    InstallJob *job = static_cast<InstallJob *>(p);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::wstring err;
    bool ok = InstallRuntime(job->target, job->zip, PostProgress, job->w, err);
    job->w->error = err;
    job->w->result = ok ? job->target : L"";
    PostMessageW(job->w->wnd, WM_W_DONE, ok, 0);
    CoUninitialize();
    delete job;
    return 0;
}

void ShowPage(Wizard &w)
{
    auto vis = [](HWND h, bool v) { ShowWindow(h, v ? SW_SHOW : SW_HIDE); };
    const bool loc = w.page == 1, prog = w.page == 2;
    vis(w.dir, loc);
    vis(w.dirBrowse, loc);
    vis(w.localZip, loc);
    vis(w.zipPath, loc);
    vis(w.zipBrowse, loc);
    vis(w.bar, prog);
    vis(w.status, prog);
    const wchar_t *texts[] = {
        pw::T(L"Welcome to Plasma for Windows.\n\nThis installs KDE Plasma as a native Windows program, for your user only "
        L"(no administrator rights, nothing outside your profile).\n\nYour current desktop is not changed: after "
        L"installing you can try Plasma next to Explorer, and only make it your shell if you want to.\n\nClick Next to continue."),
        pw::T(L"Where should Plasma be installed?\n\nAbout 1.2 GB of free space is needed. The package is downloaded from the "
        L"project's GitHub releases; you can also install from a zip you already have."),
        pw::T(L"Installing Plasma..."),
        L"",
    };
    std::wstring t = texts[w.page];
    if (w.page == 3)
        t = w.success ? pw::T(L"Plasma is installed in:\n") + w.result + pw::T(L"\n\nA \"Plasma for Windows\" shortcut was added to the Start menu. "
                                                                  L"Click Finish to open the control panel, then try \"Start Plasma\".")
                      : pw::T(L"The installation did not finish:\n\n") + pw::TrLog(w.error) + pw::T(L"\n\nNothing on your system was changed. Click Back to try again.");
    SetWindowTextW(w.text, t.c_str());
    EnableWindow(w.back, (w.page == 1 || (w.page == 3 && !w.success)) && !w.working);
    EnableWindow(w.next, !w.working);
    EnableWindow(w.cancel, !w.working && !(w.page == 3 && w.success));
    SetWindowTextW(w.next, w.page == 1 ? pw::T(L"Install") : (w.page == 3 ? pw::T(L"Finish") : pw::T(L"Next >")));
    vis(w.next, w.page != 2);
    BOOL checked = SendMessageW(w.localZip, BM_GETCHECK, 0, 0) == BST_CHECKED;
    EnableWindow(w.zipPath, checked);
    EnableWindow(w.zipBrowse, checked);
}

void PickFolder(Wizard &w)
{
    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
        return;
    DWORD opts;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS);
    if (SUCCEEDED(dlg->Show(w.wnd))) {
        IShellItem *item;
        if (SUCCEEDED(dlg->GetResult(&item))) {
            PWSTR p;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
                SetWindowTextW(w.dir, (std::wstring(p) + L"\\PlasmaWindows").c_str());
                CoTaskMemFree(p);
            }
            item->Release();
        }
    }
    dlg->Release();
}

void PickZip(Wizard &w)
{
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn{sizeof(ofn)};
    ofn.hwndOwner = w.wnd;
    ofn.lpstrFilter = L"Plasma runtime (*.zip)\0*.zip\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST;
    if (GetOpenFileNameW(&ofn))
        SetWindowTextW(w.zipPath, file);
}

std::wstring Text(HWND h)
{
    wchar_t buf[MAX_PATH * 2];
    GetWindowTextW(h, buf, MAX_PATH * 2);
    return buf;
}

void Next(Wizard &w)
{
    if (w.page == 0) {
        w.page = 1;
    } else if (w.page == 1) {
        std::wstring target = Text(w.dir), zip;
        if (SendMessageW(w.localZip, BM_GETCHECK, 0, 0) == BST_CHECKED) {
            zip = Text(w.zipPath);
            if (GetFileAttributesW(zip.c_str()) == INVALID_FILE_ATTRIBUTES) {
                MessageBoxW(w.wnd, pw::T(L"Choose the runtime zip first."), pw::T(L"Plasma for Windows"), MB_ICONWARNING);
                return;
            }
        }
        if (target.empty())
            return;
        w.page = 2;
        w.working = true;
        SendMessageW(w.bar, PBM_SETPOS, 0, 0);
        if (HANDLE t = CreateThread(nullptr, 0, InstallThread, new InstallJob{&w, target, zip}, 0, nullptr))
            CloseHandle(t);
    } else if (w.page == 3) {
        DestroyWindow(w.wnd);
        return;
    }
    ShowPage(w);
}

HWND Ctl(Wizard &w, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int cx, int cy, int id, HFONT f = nullptr)
{
    HWND h = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, cx, cy, w.wnd, reinterpret_cast<HMENU>(INT_PTR(id)), nullptr, nullptr);
    SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(f ? f : w.font), TRUE);
    return h;
}

LRESULT CALLBACK WizProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    Wizard &w = *g_wiz;
    switch (msg) {
    case WM_CREATE:
        w.wnd = hwnd;
        Ctl(w, L"STATIC", pw::T(L"Plasma for Windows setup"), SS_LEFT, 24, 18, 560, 30, -1, w.bold);
        w.text = Ctl(w, L"STATIC", L"", SS_LEFT, 24, 60, 572, 170, IdText);
        w.dir = Ctl(w, L"EDIT", DefaultInstallDir().c_str(), WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 24, 200, 450, 26, IdDir);
        w.dirBrowse = Ctl(w, L"BUTTON", pw::T(L"Browse..."), BS_PUSHBUTTON | WS_TABSTOP, 484, 198, 110, 30, IdDirBrowse);
        w.localZip = Ctl(w, L"BUTTON", pw::T(L"Install from a zip file I already downloaded"), BS_AUTOCHECKBOX | WS_TABSTOP, 24, 244, 450, 24, IdLocalZip);
        w.zipPath = Ctl(w, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 24, 274, 450, 26, IdZipPath);
        w.zipBrowse = Ctl(w, L"BUTTON", pw::T(L"Choose..."), BS_PUSHBUTTON | WS_TABSTOP, 484, 272, 110, 30, IdZipBrowse);
        w.bar = Ctl(w, PROGRESS_CLASSW, L"", 0, 24, 140, 572, 22, IdBar);
        SendMessageW(w.bar, PBM_SETRANGE32, 0, 100);
        w.status = Ctl(w, L"STATIC", L"", SS_LEFT, 24, 172, 572, 24, IdStatusText);
        w.back = Ctl(w, L"BUTTON", pw::T(L"< Back"), BS_PUSHBUTTON | WS_TABSTOP, 266, 336, 100, 32, IdBack);
        w.next = Ctl(w, L"BUTTON", pw::T(L"Next >"), BS_DEFPUSHBUTTON | WS_TABSTOP, 376, 336, 100, 32, IdNext);
        w.cancel = Ctl(w, L"BUTTON", pw::T(L"Cancel"), BS_PUSHBUTTON | WS_TABSTOP, 494, 336, 100, 32, IdCancel);
        ShowPage(w);
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    case WM_W_PROGRESS: {
        Msg *m = reinterpret_cast<Msg *>(lp);
        SendMessageW(w.bar, PBM_SETPOS, m->pct, 0);
        SetWindowTextW(w.status, m->text.c_str());
        delete m;
        return 0;
    }
    case WM_W_DONE:
        w.working = false;
        w.success = wp != 0;
        w.page = 3;
        ShowPage(w);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IdNext: Next(w); break;
        case IdBack:
            w.page = 1;
            ShowPage(w);
            break;
        case IdCancel: DestroyWindow(hwnd); break;
        case IdDirBrowse: PickFolder(w); break;
        case IdZipBrowse: PickZip(w); break;
        case IdLocalZip: ShowPage(w); break;
        }
        return 0;
    case WM_CLOSE:
        if (!w.working)
            DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

std::wstring RunInstallWizard(HWND owner, HFONT font, HFONT bold)
{
    Wizard w;
    w.font = font;
    w.bold = bold;
    g_wiz = &w;
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = WizProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.lpszClassName = L"PlasmaWindowsSetup";
    RegisterClassExW(&wc);
    RECT r{0, 0, 620, 390};
    const DWORD style = WS_CAPTION | WS_SYSMENU | WS_POPUP;
    AdjustWindowRect(&r, style, FALSE);
    RECT o;
    GetWindowRect(owner ? owner : GetDesktopWindow(), &o);
    int cx = r.right - r.left, cy = r.bottom - r.top;
    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, wc.lpszClassName, pw::T(L"Plasma for Windows setup"), style, o.left + (o.right - o.left - cx) / 2,
                                o.top + (o.bottom - o.top - cy) / 2, cx, cy, owner, nullptr, wc.hInstance, nullptr);
    if (owner)
        EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    MSG msg;
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (owner) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    g_wiz = nullptr;
    return w.success ? w.result : std::wstring();
}

} // namespace pw
