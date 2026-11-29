/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

// pw-taskswitcher: Plasma-style Alt+Tab while Explorer is not running.
//
// Keyboard policy (CLAUDE.md, phase 15): Alt+Tab belongs to Windows. This
// process only takes it when Explorer, which draws the Windows 11 switcher,
// is not running; otherwise every key passes through untouched. The
// low-level keyboard hook is the only way to see "Alt held, Tab pressed,
// Alt released" - RegisterHotKey reports the press but not the release.

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>

#include <atomic>
#include <memory>

#include "switcher.h"

namespace {

Switcher *s_switcher = nullptr;
HHOOK s_hook = nullptr;
std::atomic_bool s_explorerRunning{true};
bool s_tabbing = false;

bool explorerTaskbarRunning()
{
    HWND w = nullptr;
    while ((w = FindWindowExW(nullptr, w, L"Shell_TrayWnd", nullptr)) != nullptr) {
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!h) {
            continue;
        }
        wchar_t path[MAX_PATH];
        DWORD n = MAX_PATH;
        const bool ok = QueryFullProcessImageNameW(h, 0, path, &n);
        CloseHandle(h);
        const wchar_t *base = ok ? wcsrchr(path, L'\\') : nullptr;
        if (base && _wcsicmp(base + 1, L"explorer.exe") == 0) {
            return true;
        }
    }
    return false;
}

void post(void (Switcher::*slot)())
{
    QMetaObject::invokeMethod(s_switcher, slot, Qt::QueuedConnection);
}

LRESULT CALLBACK keyboardProc(int code, WPARAM wp, LPARAM lp)
{
    if (code != HC_ACTION || s_explorerRunning) {
        return CallNextHookEx(s_hook, code, wp, lp);
    }
    const auto *kb = reinterpret_cast<const KBDLLHOOKSTRUCT *>(lp);
    if (kb->flags & LLKHF_INJECTED) {
        return CallNextHookEx(s_hook, code, wp, lp);
    }
    const bool down = wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN;
    const bool alt = (kb->flags & LLKHF_ALTDOWN) != 0;

    if (kb->vkCode == VK_TAB && alt && down) {
        s_tabbing = true;
        post(GetAsyncKeyState(VK_SHIFT) < 0 ? &Switcher::previous : &Switcher::next);
        return 1;
    }
    if (!s_tabbing) {
        return CallNextHookEx(s_hook, code, wp, lp);
    }
    switch (kb->vkCode) {
    case VK_ESCAPE:
        if (down) {
            s_tabbing = false;
            post(&Switcher::cancel);
        }
        return 1;
    case VK_LEFT:
    case VK_UP:
        if (down) {
            post(&Switcher::previous);
        }
        return 1;
    case VK_RIGHT:
    case VK_DOWN:
        if (down) {
            post(&Switcher::next);
        }
        return 1;
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU:
        if (!down) {
            s_tabbing = false;
            // Alt pressed and released with nothing between (Tab was
            // swallowed) would open the menu bar of the active window: send
            // an unassigned key first, as the Windows switcher does.
            INPUT in[2] = {};
            in[0].type = in[1].type = INPUT_KEYBOARD;
            in[0].ki.wVk = in[1].ki.wVk = 0xE8;
            in[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, in, sizeof(INPUT));
            post(&Switcher::accept);
        }
        break;
    default:
        break;
    }
    return CallNextHookEx(s_hook, code, wp, lp);
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);

    // one switcher per user session
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\PlasmaWindowsTaskSwitcher");
    if (GetLastError() == ERROR_ALREADY_EXISTS && !app.arguments().contains(QStringLiteral("--preview"))) {
        return 0;
    }

    Switcher switcher;
    s_switcher = &switcher;

    // The QML engine and the window are created on the first Alt+Tab.
    std::unique_ptr<QQmlApplicationEngine> engine;
    switcher.setWindowFactory([&]() -> QQuickWindow * {
        engine = std::make_unique<QQmlApplicationEngine>();
        engine->addImageProvider(QStringLiteral("wicon"), new WindowIconProvider(&switcher));
        engine->rootContext()->setContextProperty(QStringLiteral("switcher"), &switcher);
        engine->load(QUrl(QStringLiteral("qrc:/switcher.qml")));
        return engine->rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine->rootObjects().constFirst());
    });

    // --preview <file.png>: open the switcher once, save what it draws and
    // exit (diagnostics; works with Explorer running)
    const int previewArg = app.arguments().indexOf(QStringLiteral("--preview"));
    if (previewArg > 0 && previewArg + 1 < app.arguments().size()) {
        const QString file = app.arguments().at(previewArg + 1);
        switcher.next();
        QTimer::singleShot(1500, &app, [&] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine->rootObjects().constFirst())) {
                window->grabWindow().save(file);
            }
            switcher.cancel();
            app.quit();
        });
        return app.exec();
    }

    QTimer explorerWatch;
    explorerWatch.setInterval(2000);
    QObject::connect(&explorerWatch, &QTimer::timeout, [] {
        s_explorerRunning = explorerTaskbarRunning();
    });
    explorerWatch.start();
    s_explorerRunning = explorerTaskbarRunning();

    s_hook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboardProc, GetModuleHandleW(nullptr), 0);
    if (!s_hook) {
        return 1;
    }
    const int rc = app.exec();
    UnhookWindowsHookEx(s_hook);
    CloseHandle(mutex);
    return rc;
}
