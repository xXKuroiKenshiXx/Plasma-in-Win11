/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#pragma once

#include <QAbstractNativeEventFilter>

// Print Screen while Plasma replaces Explorer.
//
// Windows 11 sends Print Screen to the Snipping Tool overlay, which needs
// Explorer. While the tray host stands in for Explorer it takes the key:
//   Print Screen        whole screen (every monitor)
//   Alt + Print Screen  the active window
//   Win + Shift + S     a region chosen with the mouse (Esc cancels)
// The image goes to Pictures\Screenshots (where Windows saves them), to the
// clipboard, and a Plasma notification reports the file.
class ScreenshotKeys : public QAbstractNativeEventFilter
{
public:
    void setEnabled(bool enabled);
    bool nativeEventFilter(const QByteArray &type, void *message, qintptr *result) override;

private:
    bool m_enabled = false;
};
