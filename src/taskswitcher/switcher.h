/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QImage>
#include <QPointer>
#include <QQuickImageProvider>
#include <QRectF>
#include <QVector>

#include <functional>

#include <windows.h>
#include <dwmapi.h>

class QQuickWindow;

// One entry of the switcher: a top-level window the user can switch to.
struct SwitchWindow {
    HWND hwnd = nullptr;
    QString title;
    QString appName;
};

// Plasma-style Alt+Tab for Windows without KWin.
//
// Explorer draws the Windows 11 Alt+Tab, so without Explorer there is none.
// This model lists the windows the way Alt+Tab does (most recently used
// first), the QML view draws them with the Plasma theme, DWM paints live
// thumbnails into the view, and SwitchToThisWindow activates the choice.
class Switcher : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(bool visible READ isVisible NOTIFY visibleChanged)

public:
    enum Roles { TitleRole = Qt::UserRole + 1, AppNameRole, IconRole };

    explicit Switcher(QObject *parent = nullptr);
    ~Switcher() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int currentIndex() const { return m_current; }
    void setCurrentIndex(int index);
    bool isVisible() const { return m_visible; }

    void setWindow(QQuickWindow *window);
    // Creates the window on the first Alt+Tab (the QML engine costs memory
    // that an unused switcher should not hold).
    void setWindowFactory(std::function<QQuickWindow *()> factory) { m_factory = std::move(factory); }
    QImage iconFor(quintptr hwnd) const;

    // QML reports where each thumbnail goes (window coordinates, logical px)
    Q_INVOKABLE void setThumbnailRect(int index, qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void activate(int index);

public Q_SLOTS:
    void next();     // Alt+Tab (opens on the first press)
    void previous(); // Alt+Shift+Tab
    void accept();   // Alt released
    void cancel();   // Esc

Q_SIGNALS:
    void currentIndexChanged();
    void visibleChanged();

private:
    void open();
    void close();
    void collectWindows();
    void releaseThumbnails();
    HWND hostWindow() const;

    QVector<SwitchWindow> m_windows;
    QHash<HWND, HTHUMBNAIL> m_thumbnails;
    QPointer<QQuickWindow> m_window;
    std::function<QQuickWindow *()> m_factory;
    int m_current = 0;
    bool m_visible = false;
};

class WindowIconProvider : public QQuickImageProvider
{
public:
    explicit WindowIconProvider(Switcher *switcher);
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    Switcher *m_switcher;
};
