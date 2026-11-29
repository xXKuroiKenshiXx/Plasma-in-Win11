// startmenu.cpp - Windows programs as Plasma launcher entries, natively.
#include "startmenu.h"
#include "internal.h"

#include <shlobj.h>
#include <shobjidl.h>
#include <propkey.h>
#include <propvarutil.h>
#include <shellapi.h>
#include <wincodec.h>

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <set>
#include <sstream>

namespace pw {

namespace {

const wchar_t kEntryPrefix[] = L"pw-app-";
const wchar_t kOldEntryPrefix[] = L"windows-startmenu-"; // the PowerShell bridge's files

struct App {
    std::wstring name;   // as the Start menu shows it
    std::wstring id;     // AppUserModelID or parsing path (shell:AppsFolder\<id>)
    std::wstring target; // resolved program path, or the AUMID for Store apps
};

// COM for the calling thread, released on scope exit.
struct ComScope {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComScope()
    {
        if (SUCCEEDED(hr))
            CoUninitialize();
    }
};

std::wstring ApplicationsDir()
{
    const std::wstring dir = LocalAppData() + L"\\applications";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    return dir;
}

std::wstring IconDir()
{
    const std::wstring dir = LocalAppData() + L"\\plasma-windows\\app-icons";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    return dir;
}

// Stable short name for files: FNV-1a of the id.
std::wstring Hash(const std::wstring &s)
{
    unsigned long long h = 1469598103934665603ull;
    for (wchar_t c : s) {
        h ^= static_cast<unsigned long long>(std::towlower(c));
        h *= 1099511628211ull;
    }
    wchar_t buf[17];
    swprintf_s(buf, L"%016llx", h);
    return buf;
}

// "{known-folder-guid}\rest" (how AppsFolder names classic programs) -> real path
std::wstring ResolveKnownFolder(const std::wstring &id)
{
    if (id.size() < 39 || id[0] != L'{' || id[37] != L'}')
        return id;
    GUID guid;
    if (FAILED(CLSIDFromString(id.substr(0, 38).c_str(), &guid)))
        return id;
    PWSTR base = nullptr;
    if (FAILED(SHGetKnownFolderPath(guid, 0, nullptr, &base)))
        return id;
    std::wstring path = std::wstring(base) + id.substr(38);
    CoTaskMemFree(base);
    return path;
}

bool Skip(const std::wstring &name)
{
    const std::wstring n = Lower(name);
    for (const wchar_t *word : {L"uninstall", L"desinstal", L"readme", L"léame", L"release notes", L"help", L"ayuda", L"website", L"on the web"})
        if (n.find(word) != std::wstring::npos)
            return true;
    return false;
}

// freedesktop main category from the name or program path
std::wstring Category(const App &app)
{
    const std::wstring s = Lower(app.name + L" " + app.target);
    struct Rule {
        const wchar_t *category;
        std::initializer_list<const wchar_t *> words;
    };
    static const Rule rules[] = {
        {L"Game", {L"steam", L"epic games", L"riot", L"battle.net", L"gog", L"game", L"juego", L"xbox", L"minecraft"}},
        {L"Development", {L"visual studio", L"code", L"python", L"node.js", L"git ", L"powershell", L"terminal", L"cursor", L"developer", L"sdk"}},
        {L"Network", {L"brave", L"chrome", L"firefox", L"edge", L"opera", L"discord", L"telegram", L"whatsapp", L"vesktop", L"mail", L"correo", L"vpn"}},
        {L"AudioVideo", {L"music", L"música", L"video", L"vídeo", L"spotify", L"vlc", L"audacity", L"obs", L"resolve", L"player", L"media"}},
        {L"Graphics", {L"paint", L"photo", L"foto", L"gimp", L"krita", L"blender", L"inkscape", L"figma", L"recortes", L"snipping"}},
        {L"Office", {L"word", L"excel", L"powerpoint", L"onenote", L"outlook", L"onlyoffice", L"libreoffice", L"pdf", L"obsidian", L"notion"}},
        {L"System", {L"settings", L"configuración", L"control", L"task manager", L"administrador", L"registro", L"services", L"servicios",
                     L"event viewer", L"visor de eventos", L"disk", L"disco", L"windows tools", L"herramientas de windows", L"command prompt", L"símbolo del sistema"}},
    };
    for (const Rule &r : rules)
        for (const wchar_t *w : r.words)
            if (s.find(w) != std::wstring::npos)
                return r.category;
    return L"Utility";
}

// The icon Windows shows for the item, as a 128 px PNG with alpha.
std::wstring SaveIcon(IShellItem *item, const std::wstring &id)
{
    const std::wstring png = IconDir() + L"\\" + Hash(id) + L".png";
    if (FileExists(png))
        return png;
    IShellItemImageFactory *factory = nullptr;
    if (FAILED(item->QueryInterface(IID_PPV_ARGS(&factory))))
        return L"";
    HBITMAP bmp = nullptr;
    const HRESULT got = factory->GetImage(SIZE{128, 128}, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &bmp);
    factory->Release();
    if (FAILED(got) || !bmp)
        return L"";

    bool ok = false;
    IWICImagingFactory *wic = nullptr;
    IWICBitmap *bitmap = nullptr;
    IWICStream *stream = nullptr;
    IWICBitmapEncoder *encoder = nullptr;
    IWICBitmapFrameEncode *frame = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))
        && SUCCEEDED(wic->CreateBitmapFromHBITMAP(bmp, nullptr, WICBitmapUsePremultipliedAlpha, &bitmap))
        && SUCCEEDED(wic->CreateStream(&stream)) && SUCCEEDED(stream->InitializeFromFilename(png.c_str(), GENERIC_WRITE))
        && SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) && SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache))
        && SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr))) {
        UINT w = 0, h = 0;
        bitmap->GetSize(&w, &h);
        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
        ok = SUCCEEDED(frame->SetSize(w, h)) && SUCCEEDED(frame->SetPixelFormat(&format)) && SUCCEEDED(frame->WriteSource(bitmap, nullptr))
            && SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
    }
    for (IUnknown *u : std::initializer_list<IUnknown *>{frame, encoder, stream, bitmap, wic})
        if (u)
            u->Release();
    DeleteObject(bmp);
    if (!ok)
        DeleteFileW(png.c_str());
    return ok ? png : L"";
}

std::vector<App> EnumerateStartMenu(std::vector<std::wstring> *icons)
{
    std::vector<App> apps;
    IShellItem *folder = nullptr;
    IEnumShellItems *items = nullptr;
    if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&folder))))
        return apps;
    if (SUCCEEDED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&items)))) {
        IShellItem *item = nullptr;
        while (items->Next(1, &item, nullptr) == S_OK) {
            PWSTR name = nullptr, id = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &name)) && SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &id))
                && !Skip(name)) {
                App app{name, id, ResolveKnownFolder(id)};
                if (icons)
                    icons->push_back(SaveIcon(item, app.id));
                apps.push_back(app);
            }
            CoTaskMemFree(name);
            CoTaskMemFree(id);
            item->Release();
        }
        items->Release();
    }
    folder->Release();
    return apps;
}

std::wstring EntryText(const App &app, const std::wstring &engine, const std::wstring &icon)
{
    std::wstringstream s;
    s << L"[Desktop Entry]\n"
      << L"Type=Application\n"
      << L"Name=" << app.name << L"\n"
      << L"Exec=\"" << engine << L"\" --run \"" << app.id << L"\"\n"
      << L"Icon=" << (icon.empty() ? L"application-x-executable" : icon) << L"\n"
      << L"Categories=" << Category(app) << L";\n"
      << L"Terminal=false\n"
      << L"StartupNotify=false\n"
      << L"X-PlasmaWindows-Target=" << app.target << L"\n";
    return s.str();
}

// Every .desktop file of ours (and of the old bridge) in the folder.
std::vector<std::wstring> OwnEntries(const std::wstring &dir)
{
    std::vector<std::wstring> out;
    for (const wchar_t *prefix : {kEntryPrefix, kOldEntryPrefix}) {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((dir + L"\\" + prefix + L"*.desktop").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do
            out.push_back(dir + L"\\" + fd.cFileName);
        while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return out;
}

std::string ReadFile8(const std::wstring &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), {});
}

std::wstring FromUtf8(const std::string &s)
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

// Plasma's default panels pin KDE apps that do not exist on Windows
// (Discover, Kontact, KInfoCenter); remove them from the task managers of
// a running Plasma, so no dead icons sit on the taskbar.
void RemoveLinuxOnlyLaunchers(const std::wstring &root, const Log &log)
{
    // at session start this runs before plasmashell is up: give it time
    for (int i = 0; i < 90 && !IsRunning(root, L"plasmashell.exe"); ++i)
        Sleep(1000);
    if (!IsRunning(root, L"plasmashell.exe"))
        return;
    Sleep(8000); // panels loaded, scripting interface registered
    const std::wstring js =
        L"var gone = ['org.kde.discover', 'org.kde.kontact', 'org.kde.kinfocenter'];"
        L"panels().forEach(function(p){ p.widgets().forEach(function(w){"
        L"  if (w.type != 'org.kde.plasma.icontasks' && w.type != 'org.kde.plasma.taskmanager') return;"
        L"  w.currentConfigGroup = ['General'];"
        L"  var all = String(w.readConfig('launchers', '')).split(',');"
        L"  var kept = all.filter(function(l){ return !gone.some(function(g){ return l.indexOf(g) >= 0; }); });"
        L"  if (kept.length != all.length) { w.writeConfig('launchers', kept); w.reloadConfig(); }"
        L"}); });";
    Spawn(root + L"\\bin\\dbus-send.exe", L"--session --print-reply --dest=org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.evaluateScript \"string:" + js + L"\"",
          SessionDir() + L"\\launchers.log", log, true, 15000);
}

} // namespace

int RefreshStartMenuEntries(const std::wstring &root, const Log &log)
{
    ComScope com;
    std::vector<std::wstring> icons;
    const std::vector<App> apps = EnumerateStartMenu(&icons);
    if (apps.empty()) {
        log(L"WARNING: the Windows Start menu list is empty - nothing to add to the launcher");
        return 0;
    }
    const std::wstring dir = ApplicationsDir(), engine = EnginePath(root);
    std::set<std::wstring> written;
    for (size_t i = 0; i < apps.size(); ++i) {
        const std::wstring file = dir + L"\\" + kEntryPrefix + Hash(apps[i].id) + L".desktop";
        const std::string text = ToUtf8(EntryText(apps[i], engine, icons[i]));
        if (ReadFile8(file) != text)
            WriteFileUtf8(file, text);
        written.insert(Lower(file));
    }
    // programs that are gone, and the old PowerShell bridge's files
    for (const std::wstring &file : OwnEntries(dir))
        if (!written.count(Lower(file)))
            DeleteFileW(file.c_str());

    SetupEnvironment(root);
    Spawn(root + L"\\bin\\kbuildsycoca6.exe", L"", SessionDir() + L"\\kbuildsycoca6.log", log, true);
    log(L"Windows programs in the launcher: " + std::to_wstring(apps.size()));
    RemoveLinuxOnlyLaunchers(root, log);
    return int(apps.size());
}

bool RunStartMenuApp(const std::wstring &id)
{
    ComScope com;
    // Store apps (and anything else with an AppUserModelID): the system
    // activation manager, the same call the Start menu makes
    IApplicationActivationManager *activator = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ApplicationActivationManager, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&activator)))) {
        DWORD pid = 0;
        const HRESULT hr = activator->ActivateApplication(id.c_str(), nullptr, AO_NONE, &pid);
        activator->Release();
        if (SUCCEEDED(hr))
            return true;
        wchar_t msg[64];
        swprintf_s(msg, L"activation 0x%08lx", static_cast<unsigned long>(hr));
        WriteFileUtf8(SessionDir() + L"\\run.log", ToUtf8(msg));
    }
    // classic programs: the Start menu item itself, by its shell ID list
    PIDLIST_ABSOLUTE pidl = nullptr;
    if (SUCCEEDED(SHParseDisplayName((L"shell:AppsFolder\\" + id).c_str(), nullptr, &pidl, 0, nullptr))) {
        SHELLEXECUTEINFOW info{sizeof(info)};
        info.fMask = SEE_MASK_IDLIST | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
        info.lpIDList = pidl;
        info.nShow = SW_SHOWNORMAL;
        const bool ok = ShellExecuteExW(&info) != FALSE;
        CoTaskMemFree(pidl);
        if (ok)
            return true;
    }
    // last resort: the resolved program path
    const std::wstring path = ResolveKnownFolder(id);
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, nullptr, path.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

bool ImportTaskbarPins(const std::wstring &root, const Log &log)
{
    if (!IsRunning(root, L"plasmashell.exe")) {
        log(L"ERROR: start Plasma first");
        return false;
    }
    ComScope com;
    PWSTR roaming = nullptr;
    SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming);
    const std::wstring pinned = std::wstring(roaming) + L"\\Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar";
    CoTaskMemFree(roaming);

    // target -> entry name, from the entries written by RefreshStartMenuEntries
    std::vector<std::pair<std::wstring, std::wstring>> targets;
    const std::wstring dir = ApplicationsDir();
    for (const std::wstring &file : OwnEntries(dir)) {
        const std::wstring text = FromUtf8(ReadFile8(file));
        const size_t k = text.find(L"X-PlasmaWindows-Target=");
        if (k != std::wstring::npos)
            targets.push_back({Lower(text.substr(k + 23, text.find(L'\n', k) - k - 23)), file.substr(dir.size() + 1)});
    }

    std::vector<std::wstring> launchers;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((pinned + L"\\*.lnk").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) {
        log(L"No apps are pinned to the Windows taskbar.");
        return true;
    }
    do {
        IShellLinkW *link = nullptr;
        IPersistFile *persist = nullptr;
        if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))))
            continue;
        std::wstring target;
        if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&persist))) && SUCCEEDED(persist->Load((pinned + L"\\" + fd.cFileName).c_str(), STGM_READ))) {
            wchar_t path[MAX_PATH] = L"";
            if (SUCCEEDED(link->GetPath(path, MAX_PATH, nullptr, 0)) && path[0]) {
                target = path;
            } else {
                // Store apps are pinned by AppUserModelID
                IPropertyStore *props = nullptr;
                PROPVARIANT pv;
                PropVariantInit(&pv);
                if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&props))) && SUCCEEDED(props->GetValue(PKEY_AppUserModel_ID, &pv)) && pv.vt == VT_LPWSTR)
                    target = pv.pwszVal;
                PropVariantClear(&pv);
                if (props)
                    props->Release();
            }
        }
        if (persist)
            persist->Release();
        link->Release();
        const std::wstring t = Lower(target);
        if (t.size() > 13 && t.compare(t.size() - 13, 13, L"\\explorer.exe") == 0) {
            launchers.push_back(L"applications:org.kde.dolphin.desktop");
            continue;
        }
        for (const auto &entry : targets)
            if (!t.empty() && entry.first == t) {
                launchers.push_back(L"applications:" + entry.second);
                break;
            }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    if (launchers.empty()) {
        log(L"No pinned app could be matched.");
        return true;
    }

    std::wstring list;
    for (const std::wstring &l : launchers)
        list += (list.empty() ? L"'" : L",'") + l + L"'";
    const std::wstring js = L"panels().forEach(function(p){p.widgets('org.kde.plasma.icontasks').concat(p.widgets('org.kde.plasma.taskmanager'))"
                            L".forEach(function(w){w.currentConfigGroup=['General'];w.writeConfig('launchers',[" + list + L"]);w.reloadConfig();});});";
    SetupEnvironment(root);
    Spawn(root + L"\\bin\\dbus-send.exe", L"--session --print-reply --dest=org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.evaluateScript \"string:" + js + L"\"",
          SessionDir() + L"\\import-taskbar.log", log, true);
    log(L"Imported " + std::to_wstring(launchers.size()) + L" pinned apps into the Plasma taskbar");
    return true;
}

} // namespace pw
