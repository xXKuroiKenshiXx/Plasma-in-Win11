/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#include "switcher.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QScreen>

namespace {

QString processName(HWND hwnd, QString *description = nullptr)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) {
        return {};
    }
    wchar_t path[MAX_PATH];
    DWORD n = MAX_PATH;
    QString name;
    if (QueryFullProcessImageNameW(h, 0, path, &n)) {
        name = QString::fromWCharArray(path, int(n));
        if (description) {
            *description = QFileInfo(name).completeBaseName();
        }
        name = QFileInfo(name).fileName().toLower();
    }
    CloseHandle(h);
    return name;
}

// Raymond Chen's Alt+Tab rule: the window is the last active popup of its
// root owner, is not a tool window and is not cloaked (other virtual
// desktop, suspended UWP frame).
bool isAltTabWindow(HWND hwnd)
{
    if (!IsWindowVisible(hwnd)) {
        return false;
    }
    HWND walk = GetAncestor(hwnd, GA_ROOTOWNER);
    HWND tryHwnd;
    while ((tryHwnd = GetLastActivePopup(walk)) != tryHwnd) {
        if (IsWindowVisible(tryHwnd)) {
            break;
        }
        walk = tryHwnd;
    }
    if (walk != hwnd) {
        return false;
    }
    const LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((ex & WS_EX_TOOLWINDOW) && !(ex & WS_EX_APPWINDOW)) {
        return false;
    }
    if (ex & WS_EX_NOACTIVATE) {
        return false;
    }
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked) {
        return false;
    }
    return GetWindowTextLengthW(hwnd) > 0;
}

HICON windowIcon(HWND hwnd)
{
    DWORD_PTR icon = 0;
    if (SendMessageTimeoutW(hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 100, &icon) && icon) {
        return reinterpret_cast<HICON>(icon);
    }
    if (auto big = reinterpret_cast<HICON>(GetClassLongPtrW(hwnd, GCLP_HICON))) {
        return big;
    }
    if (SendMessageTimeoutW(hwnd, WM_GETICON, ICON_SMALL2, 0, SMTO_ABORTIFHUNG, 100, &icon) && icon) {
        return reinterpret_cast<HICON>(icon);
    }
    return reinterpret_cast<HICON>(GetClassLongPtrW(hwnd, GCLP_HICONSM));
}

} // namespace

Switcher::Switcher(QObject *parent)
    : QAbstractListModel(parent)
{
}

Switcher::~Switcher()
{
    releaseThumbnails();
}

int Switcher::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_windows.size();
}

QVariant Switcher::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_windows.size()) {
        return {};
    }
    const SwitchWindow &w = m_windows.at(index.row());
    switch (role) {
    case TitleRole:
        return w.title;
    case AppNameRole:
        return w.appName;
    case IconRole:
        return QStringLiteral("image://wicon/%1").arg(reinterpret_cast<quintptr>(w.hwnd));
    }
    return {};
}

QHash<int, QByteArray> Switcher::roleNames() const
{
    return {{TitleRole, "title"}, {AppNameRole, "appName"}, {IconRole, "iconSource"}};
}

void Switcher::setCurrentIndex(int index)
{
    if (m_windows.isEmpty()) {
        return;
    }
    index = (index % m_windows.size() + m_windows.size()) % m_windows.size();
    if (index != m_current) {
        m_current = index;
        Q_EMIT currentIndexChanged();
    }
}

void Switcher::setWindow(QQuickWindow *window)
{
    m_window = window;
}

HWND Switcher::hostWindow() const
{
    return m_window ? reinterpret_cast<HWND>(m_window->winId()) : nullptr;
}

QImage Switcher::iconFor(quintptr id) const
{
    HICON icon = windowIcon(reinterpret_cast<HWND>(id));
    return icon ? QImage::fromHICON(icon) : QImage();
}

void Switcher::collectWindows()
{
    QVector<SwitchWindow> list;
    EnumWindows(
        [](HWND hwnd, LPARAM lp) -> BOOL {
            auto *out = reinterpret_cast<QVector<SwitchWindow> *>(lp);
            if (!isAltTabWindow(hwnd)) {
                return TRUE;
            }
            QString app;
            const QString exe = processName(hwnd, &app);
            // the Plasma desktop, panels and popups belong to plasmashell
            if (exe == QLatin1String("plasmashell.exe") || exe == QLatin1String("pw-taskswitcher.exe")) {
                return TRUE;
            }
            wchar_t title[512];
            GetWindowTextW(hwnd, title, 512);
            out->append({hwnd, QString::fromWCharArray(title), app});
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&list));

    beginResetModel();
    m_windows = list;
    endResetModel();
    m_current = m_windows.size() > 1 ? 1 : 0;
    Q_EMIT currentIndexChanged();
}

void Switcher::open()
{
    if (!m_window && m_factory) {
        setWindow(m_factory());
    }
    if (!m_window) {
        return;
    }
    // visible first: the delegates created by the model reset report their
    // thumbnail slots right away
    m_visible = true;
    Q_EMIT visibleChanged();
    collectWindows();
    if (m_windows.isEmpty()) {
        close();
        return;
    }
    // the screen with the active window, like the Windows switcher
    QScreen *screen = QGuiApplication::primaryScreen();
    if (HWND fg = GetForegroundWindow()) {
        RECT r;
        if (GetWindowRect(fg, &r)) {
            const qreal dpr = screen ? screen->devicePixelRatio() : 1.0;
            if (QScreen *s = QGuiApplication::screenAt(QPoint(int((r.left + r.right) / 2 / dpr), int((r.top + r.bottom) / 2 / dpr)))) {
                screen = s;
            }
        }
    }
    m_window->setScreen(screen);
    // the QML size follows the window count; center it on that screen
    const QRect area = screen->geometry();
    m_window->setPosition(area.center() - QPoint(m_window->width() / 2, m_window->height() / 2));
    m_window->show();
    // Windows 11 rounded corners (DWMWA_WINDOW_CORNER_PREFERENCE = 33, round = 2)
    const DWORD round = 2;
    DwmSetWindowAttribute(hostWindow(), 33, &round, sizeof(round));
    SetWindowPos(hostWindow(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Switcher::close()
{
    releaseThumbnails();
    m_visible = false;
    Q_EMIT visibleChanged();
    if (m_window) {
        m_window->hide();
    }
}

void Switcher::releaseThumbnails()
{
    for (HTHUMBNAIL t : std::as_const(m_thumbnails)) {
        DwmUnregisterThumbnail(t);
    }
    m_thumbnails.clear();
}

void Switcher::setThumbnailRect(int index, qreal x, qreal y, qreal width, qreal height)
{
    if (!m_visible || index < 0 || index >= m_windows.size() || width <= 0 || height <= 0) {
        return;
    }
    const HWND source = m_windows.at(index).hwnd;
    HTHUMBNAIL thumb = m_thumbnails.value(source);
    if (!thumb) {
        if (FAILED(DwmRegisterThumbnail(hostWindow(), source, &thumb))) {
            return;
        }
        m_thumbnails.insert(source, thumb);
    }
    // keep the window's aspect ratio inside the slot
    SIZE src{};
    DwmQueryThumbnailSourceSize(thumb, &src);
    const qreal dpr = m_window->devicePixelRatio();
    QRectF slot(x * dpr, y * dpr, width * dpr, height * dpr);
    QRectF dest = slot;
    if (src.cx > 0 && src.cy > 0) {
        const qreal scale = qMin(slot.width() / src.cx, slot.height() / src.cy);
        dest.setSize(QSizeF(src.cx * qMin(scale, 1.0), src.cy * qMin(scale, 1.0)));
        dest.moveCenter(slot.center());
    }
    DWM_THUMBNAIL_PROPERTIES props{};
    props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
    props.rcDestination = {int(dest.left()), int(dest.top()), int(dest.right()), int(dest.bottom())};
    props.fVisible = TRUE;
    props.opacity = 255;
    props.fSourceClientAreaOnly = FALSE;
    DwmUpdateThumbnailProperties(thumb, &props);
}

void Switcher::activate(int index)
{
    if (index < 0 || index >= m_windows.size()) {
        close();
        return;
    }
    const HWND target = m_windows.at(index).hwnd;
    close();
    if (IsIconic(target)) {
        ShowWindow(target, SW_RESTORE);
    }
    // the same call the Windows switcher uses; it may take the foreground
    SwitchToThisWindow(target, TRUE);
}

void Switcher::next()
{
    if (!m_visible) {
        open();
        return;
    }
    setCurrentIndex(m_current + 1);
}

void Switcher::previous()
{
    if (!m_visible) {
        open();
        setCurrentIndex(m_windows.size() - 1);
        return;
    }
    setCurrentIndex(m_current - 1);
}

void Switcher::accept()
{
    if (m_visible) {
        activate(m_current);
    }
}

void Switcher::cancel()
{
    if (m_visible) {
        close();
    }
}

WindowIconProvider::WindowIconProvider(Switcher *switcher)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_switcher(switcher)
{
}

QImage WindowIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QImage img = m_switcher->iconFor(id.toULongLong());
    if (img.isNull()) {
        img = QImage(32, 32, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
    }
    if (requestedSize.isValid()) {
        img = img.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (size) {
        *size = img.size();
    }
    return img;
}
