/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#include "screenshot.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDateTime>
#include <QDir>
#include <QImage>
#include <QStandardPaths>
#include <QUrl>

#include <windows.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <windowsx.h>

#include <algorithm>

void logLine(const QString &line); // windowstrayhost.cpp

namespace {

const int kScreenHotkey = 0x5057; // ids of our RegisterHotKey registrations
const int kWindowHotkey = 0x5058;
const int kRegionHotkey = 0x5059;

// Pixels of a screen rectangle, as the user sees them.
QImage grab(const RECT &r)
{
    const int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) {
        return {};
    }
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, w, h, screen, r.left, r.top, SRCCOPY | CAPTUREBLT);
    SelectObject(mem, old);
    QImage image = QImage::fromHBITMAP(bmp).convertToFormat(QImage::Format_RGB32);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return image;
}

RECT screenRect()
{
    return {GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
            GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN),
            GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
}

// the visible frame of the active window (without the invisible resize borders)
RECT activeWindowRect()
{
    RECT r{};
    HWND w = GetForegroundWindow();
    if (!w || FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r)))) {
        GetWindowRect(w, &r);
    }
    return r;
}

// ---- region selection (Win+Shift+S) ---------------------------------------------
//
// A topmost window over every monitor shows the frozen screen, dimmed; the
// dragged rectangle is shown undimmed with a blue border. Releasing the
// mouse returns that rectangle, Esc or a right click cancel.
struct RegionPicker {
    HBITMAP bright = nullptr, dim = nullptr;
    RECT screen{};
    POINT from{}, to{};
    bool dragging = false, done = false, cancelled = false;
};
RegionPicker *s_picker = nullptr;

RECT pickerRect(const RegionPicker &p)
{
    return {(std::min)(p.from.x, p.to.x), (std::min)(p.from.y, p.to.y), (std::max)(p.from.x, p.to.x), (std::max)(p.from.y, p.to.y)};
}

LRESULT CALLBACK pickerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    RegionPicker &p = *s_picker;
    switch (msg) {
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(nullptr, IDC_CROSS));
        return TRUE;
    case WM_LBUTTONDOWN:
        p.dragging = true;
        p.from = p.to = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        SetCapture(hwnd);
        return 0;
    case WM_MOUSEMOVE:
        if (p.dragging) {
            p.to = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (p.dragging) {
            p.to = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            p.dragging = false;
            ReleaseCapture();
            const RECT r = pickerRect(p);
            p.cancelled = (r.right - r.left) < 4 || (r.bottom - r.top) < 4;
            p.done = true;
        }
        return 0;
    case WM_RBUTTONDOWN:
        p.cancelled = p.done = true;
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            p.cancelled = p.done = true;
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        const int w = p.screen.right - p.screen.left, h = p.screen.bottom - p.screen.top;
        HDC back = CreateCompatibleDC(dc);
        HBITMAP frame = CreateCompatibleBitmap(dc, w, h);
        HGDIOBJ oldFrame = SelectObject(back, frame);
        HDC src = CreateCompatibleDC(dc);
        HGDIOBJ oldSrc = SelectObject(src, p.dim);
        BitBlt(back, 0, 0, w, h, src, 0, 0, SRCCOPY);
        if (p.dragging) {
            const RECT r = pickerRect(p);
            SelectObject(src, p.bright);
            BitBlt(back, r.left, r.top, r.right - r.left, r.bottom - r.top, src, r.left, r.top, SRCCOPY);
            HPEN pen = CreatePen(PS_SOLID, 2, RGB(61, 174, 233));
            HGDIOBJ oldPen = SelectObject(back, pen);
            HGDIOBJ oldBrush = SelectObject(back, GetStockObject(NULL_BRUSH));
            Rectangle(back, r.left, r.top, r.right, r.bottom);
            SelectObject(back, oldBrush);
            SelectObject(back, oldPen);
            DeleteObject(pen);
        }
        BitBlt(dc, 0, 0, w, h, back, 0, 0, SRCCOPY);
        SelectObject(src, oldSrc);
        DeleteDC(src);
        SelectObject(back, oldFrame);
        DeleteObject(frame);
        DeleteDC(back);
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// The chosen part of the screen, empty when cancelled.
QImage pickRegion()
{
    RegionPicker picker;
    picker.screen = screenRect();
    const int w = picker.screen.right - picker.screen.left, h = picker.screen.bottom - picker.screen.top;
    HDC screenDc = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screenDc);
    picker.bright = CreateCompatibleBitmap(screenDc, w, h);
    picker.dim = CreateCompatibleBitmap(screenDc, w, h);
    HGDIOBJ old = SelectObject(mem, picker.bright);
    BitBlt(mem, 0, 0, w, h, screenDc, picker.screen.left, picker.screen.top, SRCCOPY | CAPTUREBLT);
    // dimmed copy: the frozen screen under 45 % black
    HDC dimDc = CreateCompatibleDC(screenDc);
    HGDIOBJ oldDim = SelectObject(dimDc, picker.dim);
    BitBlt(dimDc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    HDC blackDc = CreateCompatibleDC(screenDc);
    HBITMAP black = CreateCompatibleBitmap(screenDc, 1, 1);
    HGDIOBJ oldBlack = SelectObject(blackDc, black);
    SetPixel(blackDc, 0, 0, RGB(0, 0, 0));
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 115, 0};
    AlphaBlend(dimDc, 0, 0, w, h, blackDc, 0, 0, 1, 1, blend);
    SelectObject(blackDc, oldBlack);
    DeleteObject(black);
    DeleteDC(blackDc);
    SelectObject(dimDc, oldDim);
    DeleteDC(dimDc);
    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(nullptr, screenDc);

    WNDCLASSW wc{};
    wc.lpfnWndProc = pickerProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"PlasmaWindowsRegionPicker";
    RegisterClassW(&wc);
    s_picker = &picker;
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, L"", WS_POPUP, picker.screen.left, picker.screen.top, w, h, nullptr,
                                nullptr, wc.hInstance, nullptr);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    MSG m;
    while (!picker.done && GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    DestroyWindow(hwnd);
    s_picker = nullptr;

    QImage result;
    if (!picker.cancelled) {
        const RECT r = pickerRect(picker);
        result = QImage::fromHBITMAP(picker.bright).convertToFormat(QImage::Format_RGB32).copy(r.left, r.top, r.right - r.left, r.bottom - r.top);
    }
    DeleteObject(picker.bright);
    DeleteObject(picker.dim);
    return result;
}

// The Windows "Screenshots" folder when it is set, otherwise Pictures\Screenshots
// (where Windows creates it); Pictures may be redirected to another drive.
QString screenshotsFolder()
{
    QString dir;
    PWSTR path = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Screenshots, KF_FLAG_DONT_VERIFY, nullptr, &path)) && path && *path) {
        dir = QString::fromWCharArray(path);
    }
    CoTaskMemFree(path);
    if (dir.isEmpty()) {
        const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        dir = QDir(pictures.isEmpty() ? QDir::homePath() : pictures).filePath(QStringLiteral("Screenshots"));
    }
    if (!QDir().mkpath(dir)) {
        dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    }
    return dir;
}

void copyToClipboard(const QImage &image)
{
    const QImage rgb = image.convertToFormat(QImage::Format_RGB32).mirrored(); // DIBs are bottom-up
    BITMAPINFOHEADER header{sizeof(header), rgb.width(), rgb.height(), 1, 32, BI_RGB};
    const size_t bytes = size_t(rgb.sizeInBytes());
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, sizeof(header) + bytes);
    if (!mem) {
        return;
    }
    auto *dst = static_cast<unsigned char *>(GlobalLock(mem));
    memcpy(dst, &header, sizeof(header));
    memcpy(dst + sizeof(header), rgb.constBits(), bytes);
    GlobalUnlock(mem);
    if (OpenClipboard(nullptr)) {
        EmptyClipboard();
        if (!SetClipboardData(CF_DIB, mem)) {
            GlobalFree(mem);
        }
        CloseClipboard();
    } else {
        GlobalFree(mem);
    }
}

void notify(const QString &file, bool pictureFolderBlocked)
{
    const bool spanish = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH;
    QVariantMap hints;
    hints.insert(QStringLiteral("x-kde-urls"), QStringList{QUrl::fromLocalFile(file).toString()});
    hints.insert(QStringLiteral("image-path"), QUrl::fromLocalFile(file).toString());
    QDBusMessage msg = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
                                                      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
    msg << (spanish ? QStringLiteral("Captura de pantalla") : QStringLiteral("Screenshot")) << uint(0) << QStringLiteral("camera-photo")
        << (spanish ? QStringLiteral("Captura guardada") : QStringLiteral("Screenshot saved"))
        << QDir::toNativeSeparators(file) + (spanish ? QStringLiteral("\n(también en el portapapeles)") : QStringLiteral("\n(also on the clipboard)"))
               + (!pictureFolderBlocked ? QString()
                  : spanish ? QStringLiteral("\nSeguridad de Windows bloqueó la carpeta Imágenes: permite trayhost.exe en \"Acceso controlado a carpetas\" para guardarlas allí.")
                            : QStringLiteral("\nWindows Security blocked the Pictures folder: allow trayhost.exe in \"Controlled folder access\" to save there."))
        << QStringList() << hints << int(5000);
    QDBusConnection::sessionBus().call(msg, QDBus::NoBlock);
}

enum class Shot { Screen, Window, Region };

void takeScreenshot(Shot what)
{
    const QImage image = what == Shot::Region ? pickRegion() : grab(what == Shot::Window ? activeWindowRect() : screenRect());
    if (image.isNull()) {
        return;
    }
    copyToClipboard(image); // first: it works even when saving does not
    const QString name = QStringLiteral("Screenshot %1.png").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HHmmss")));
    QString file = QDir(screenshotsFolder()).filePath(name);
    bool blocked = false;
    if (!image.save(file, "PNG")) {
        // Pictures is often protected by Windows Security's "Controlled folder
        // access", which blocks unknown programs: keep the shot in the user's
        // own Screenshots folder instead and say how to allow Pictures
        blocked = true;
        const QString fallback = QDir::home().filePath(QStringLiteral("Screenshots"));
        QDir().mkpath(fallback);
        file = QDir(fallback).filePath(name);
        if (!image.save(file, "PNG")) {
            logLine(QStringLiteral("screenshot: could not write %1 (copied to the clipboard)").arg(file));
            return;
        }
    }
    notify(file, blocked);
    logLine(QStringLiteral("screenshot: %1").arg(file));
}

} // namespace

void ScreenshotKeys::createCommandWindow()
{
    CreateWindowExW(0, L"STATIC", L"PlasmaWindowsScreenshot", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
}

void ScreenshotKeys::setEnabled(bool enabled)
{
    if (enabled == m_enabled) {
        return;
    }
    m_enabled = enabled;
    if (enabled) {
        RegisterHotKey(nullptr, kScreenHotkey, MOD_NOREPEAT, VK_SNAPSHOT);
        RegisterHotKey(nullptr, kWindowHotkey, MOD_ALT | MOD_NOREPEAT, VK_SNAPSHOT);
        // keyboards without Print Screen; Windows' own snipping needs Explorer
        RegisterHotKey(nullptr, kRegionHotkey, MOD_WIN | MOD_SHIFT | MOD_NOREPEAT, 'S');
    } else {
        UnregisterHotKey(nullptr, kScreenHotkey);
        UnregisterHotKey(nullptr, kWindowHotkey);
        UnregisterHotKey(nullptr, kRegionHotkey);
    }
}

bool ScreenshotKeys::nativeEventFilter(const QByteArray &, void *message, qintptr *)
{
    const MSG *msg = static_cast<const MSG *>(message);
    if (msg->message == kScreenshotMessage) {
        Sleep(250); // let the control panel's click finish drawing
        takeScreenshot(msg->wParam == 2 ? Shot::Region : msg->wParam == 1 ? Shot::Window : Shot::Screen);
        return true;
    }
    if (msg->message != WM_HOTKEY || (msg->wParam != kScreenHotkey && msg->wParam != kWindowHotkey && msg->wParam != kRegionHotkey)) {
        return false;
    }
    takeScreenshot(msg->wParam == kRegionHotkey ? Shot::Region : msg->wParam == kWindowHotkey ? Shot::Window : Shot::Screen);
    return true;
}
