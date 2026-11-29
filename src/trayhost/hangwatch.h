/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#pragma once

#include <QObject>
#include <QTimer>

// Restarts plasmashell when it stops responding.
//
// Every widget runs inside plasmashell (as on Linux), so a widget that
// blocks freezes the whole desktop and panel. Windows reports such a window
// as hung (IsHungAppWindow, the "Not responding" state); after a grace
// period only plasmashell is ended and started again. Windows programs,
// the tray and the rest of the session keep running.
class HangWatch : public QObject
{
    Q_OBJECT

public:
    explicit HangWatch(QObject *parent = nullptr);

private:
    void check();

    QTimer m_timer;
    int m_hungSeconds = 0;
    int m_missingSeconds = 0;
};
