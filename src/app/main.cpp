// Plasma for Windows - Qt Quick app: intro, compatibility check, installer
// and the control panel. The engine (session, Explorer, shell, install) is
// the same C++ the native plasma-windows.exe uses (src/engine).

#include "controller.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>

#include <dwmapi.h>
#include <windows.h>

namespace {

// Windows 11 glass behind the whole window: dark title bar, Acrylic system
// backdrop and the frame extended over the client area, so the QML panels
// float on a blurred view of the desktop. Older builds ignore the
// attributes and keep the window's own background.
void applyGlass(QQuickWindow *window)
{
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    const int backdrop = 3; // DWMSBT_TRANSIENTWINDOW (Acrylic)
    if (SUCCEEDED(DwmSetWindowAttribute(hwnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &backdrop, sizeof(backdrop)))) {
        const MARGINS margins{-1, -1, -1, -1};
        DwmExtendFrameIntoClientArea(hwnd, &margins);
        window->setColor(Qt::transparent);
    }
    const int round = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &round, sizeof(round));
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Plasma for Windows"));
    app.setOrganizationName(QStringLiteral("plasma-windows"));
    app.setWindowIcon(QIcon(QStringLiteral(":/assets/logo.png")));
    QQuickWindow::setDefaultAlphaBuffer(true);

    // one window per user
    HANDLE single = CreateMutexW(nullptr, TRUE, L"Local\\PlasmaForWindowsApp");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // a process that is still being torn down can keep the mutex alive:
        // only defer to another instance that really has its window open
        if (HWND other = FindWindowW(nullptr, L"Plasma for Windows")) {
            ShowWindow(other, SW_RESTORE);
            SetForegroundWindow(other);
            return 0;
        }
    }

    Controller controller;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
        applyGlass(window);
    }
    const int rc = app.exec();
    CloseHandle(single);
    return rc;
}
