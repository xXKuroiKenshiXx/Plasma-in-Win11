// environment.cpp - Plasma process environment, KDE data mirror and application menu
#include "core.h"
#include "internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

namespace pw {

void SetupEnvironment(const std::wstring &root)
{
    std::wstring bin = root + L"\\bin";
    std::wstring path = Env(L"PATH");
    if (Lower(path).find(Lower(bin) + L";") != 0)
        SetEnvironmentVariableW(L"PATH", (bin + L";" + path).c_str());
    SetEnvironmentVariableW(L"QT_PLUGIN_PATH", (root + L"\\plugins").c_str());
    SetEnvironmentVariableW(L"DBUS_SESSION_BUS_ADDRESS", kBusAddress);
    // Windows has no system bus; without an address libdbus autolaunches a
    // private "dbus-daemon --session" for system-bus clients (Solid, ...)
    SetEnvironmentVariableW(L"DBUS_SYSTEM_BUS_ADDRESS", kBusAddress);
    // Software Qt Quick rendering. Measured on Windows 11 26200: with the
    // GPU (Direct3D 11) plasmashell used more memory (566 vs 387 MB) and
    // more idle CPU, and stopped responding after ~90 s. The software
    // renderer cannot run shader effects (edit mode draws the scaled desktop
    // white). PLASMA_WINDOWS_GPU_RENDER=1 opts into the GPU for testing.
    if (Env(L"PLASMA_WINDOWS_GPU_RENDER") == L"1")
        SetEnvironmentVariableW(L"QT_QUICK_BACKEND", nullptr);
    else
        SetEnvironmentVariableW(L"QT_QUICK_BACKEND", L"software");
    // Qt follows Windows dark mode for the widget palette while Kirigami/KDE
    // components use the KDE color scheme; mixed, System Settings showed white
    // text on light backgrounds. Let the KDE color scheme decide.
    SetEnvironmentVariableW(L"QT_QPA_PLATFORM", L"windows:darkmode=0");
    // KDE platform theme (plasma-integration, patched for Windows): Qt apps
    // follow the KDE color scheme, icon theme, fonts and menus. Without it,
    // applied icon themes and dark/light schemes did not reach Qt widgets.
    SetEnvironmentVariableW(L"QT_QPA_PLATFORMTHEME", L"kde");
    // Qt Quick controls in KDE apps (System Settings sidebar, toolbars,
    // Discover-style pages) drawn by qqc2-desktop-style, which follows the
    // KDE color scheme. Without it Qt's generic style mixed light controls
    // into Breeze Dark (white text on white). startplasma sets the same.
    SetEnvironmentVariableW(L"QT_QUICK_CONTROLS_STYLE", L"org.kde.desktop");
    // `plasmashell --version`, `kf6-config --help`... run by widgets (executable
    // data engine) print to the pipe as on Linux; a Windows GUI app would show
    // a message box instead, invisible and waiting forever
    SetEnvironmentVariableW(L"QT_COMMAND_LINE_PARSER_NO_GUI_MESSAGE_BOXES", L"1");
    // GUI apps send Qt messages to OutputDebugString otherwise
    SetEnvironmentVariableW(L"QT_FORCE_STDERR_LOGGING", L"1");
}

void MirrorData(const std::wstring &root, const Log &log)
{
    const std::wstring data = root + L"\\bin\\data", la = LocalAppData();
    int files = 0;

    // Dolphin as the Plasma file manager (folder view, Kickoff places),
    // unless the user picked another one in System Settings
    if (FileExists(root + L"\\bin\\dolphin.exe")) {
        const std::wstring mimeapps = la + L"\\mimeapps.list";
        wchar_t current[256] = L"";
        GetPrivateProfileStringW(L"Default Applications", L"inode/directory", L"", current, 256, mimeapps.c_str());
        if (!current[0])
            WritePrivateProfileStringW(L"Default Applications", L"inode/directory", L"org.kde.dolphin.desktop", mimeapps.c_str());
    }
    for (const wchar_t *s : {L"plasmoids", L"shells", L"wallpapers", L"layout-templates", L"desktoptheme", L"look-and-feel"}) {
        std::wstring src = data + L"\\plasma\\" + s;
        if (DirExists(src)) {
            CreateDirectoryW((la + L"\\plasma").c_str(), nullptr);
            files += CopyTree(src, la + L"\\plasma\\" + s);
        }
    }
    // KNewStuff configs: helpers outside bin\ (bin\kpackagehandlers\knshandler.exe
    // installs global-theme dependencies) only see <their dir>\data and
    // %LOCALAPPDATA%, so "Get New..." installs failed without this copy
    if (DirExists(data + L"\\knsrcfiles"))
        files += CopyTree(data + L"\\knsrcfiles", la + L"\\knsrcfiles");
    // image wallpaper packages (Breeze "Next") live in <data>\wallpapers
    if (DirExists(data + L"\\wallpapers"))
        files += CopyTree(data + L"\\wallpapers", la + L"\\wallpapers");
    CreateDirectoryW((la + L"\\applications").c_str(), nullptr);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((data + L"\\applications\\*.desktop").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (CopyFileW((data + L"\\applications\\" + fd.cFileName).c_str(), (la + L"\\applications\\" + fd.cFileName).c_str(), FALSE))
                ++files;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    log(L"KDE data mirrored to %LOCALAPPDATA% (" + std::to_wstring(files) + L" files)");
}

void WriteMenu(const std::wstring &root, const Log &log)
{
    auto slash = [](std::wstring p) {
        for (auto &c : p)
            if (c == L'\\')
                c = L'/';
        return p;
    };
    const std::wstring la = LocalAppData();
    CreateDirectoryW((la + L"\\menus").c_str(), nullptr);
    std::wstring xml = L"<Menu>\n  <Name>Applications</Name>\n  <Directory>applications.directory</Directory>\n"
                       L"  <AppDir>" + slash(la) + L"/applications</AppDir>\n"
                       L"  <AppDir>" + slash(root) + L"/bin/data/applications</AppDir>\n"
                       L"  <DefaultDirectoryDirs/>\n  <DefaultMergeDirs/>\n  <Include>\n    <All/>\n  </Include>\n</Menu>\n";
    WriteFileUtf8(la + L"\\menus\\applications.menu", ToUtf8(xml));
    log(L"Application menu written");
}

} // namespace pw
