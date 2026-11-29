/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#include <QCoreApplication>
#include <QTimer>

#include "hangwatch.h"
#include "mprisbridge.h"
#include "screenshot.h"
#include "shellintegration.h"
#include "windowstrayhost.h"

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // --restore: undo the Alt+Tab and folder settings of a tray host that
    // did not exit cleanly (the launcher runs this when it stops Plasma)
    if (app.arguments().contains(QStringLiteral("--restore"))) {
        classicAltTab(false);
        dolphinForFolders(false);
        return 0;
    }

    // The session starts the tray host with Plasma. It waits while Explorer
    // owns the notification area, takes over once Explorer is gone (however
    // it was closed) and steps back while Explorer runs again.
    WindowsTrayHost host;
    HangWatch hangWatch; // restarts plasmashell if it stops responding
    MprisBridge mpris; // Windows media sessions as MPRIS players for Plasma media widgets
    ScreenshotKeys screenshots; // Print Screen while Explorer is off
    app.installNativeEventFilter(&screenshots);
    screenshots.createCommandWindow();
    bool started = false;
    QTimer watch;
    watch.setInterval(2000);
    auto tick = [&] {
        if (!started) {
            if (!otherTrayExists()) {
                started = host.start();
                if (started) {
                    classicAltTab(true);
                    dolphinForFolders(true);
                    hideMinimizedWindows(true);
                    screenshots.setEnabled(true);
                    closeIdleShellHosts();
                }
            }
        } else if (otherTrayExists()) {
            // Explorer is back: hand the icons back and wait again
            host.stop();
            classicAltTab(false);
            dolphinForFolders(false);
            ownShellWindow(false);
            hideMinimizedWindows(false); // Explorer manages minimized windows again
            screenshots.setEnabled(false);
            started = false;
        }
        if (started) {
            // retried each tick: a leftover desktop-only explorer.exe may still hold it
            ownShellWindow(true);
        }
    };
    QObject::connect(&watch, &QTimer::timeout, &app, tick);
    watch.start();
    tick();

    // Periodic dead-icon cleanup
    QTimer cleanupTimer;
    cleanupTimer.setInterval(10000);
    QObject::connect(&cleanupTimer, &QTimer::timeout, &host, [&] {
        if (started) {
            host.cleanupDeadIcons();
        }
    });
    cleanupTimer.start();

    const int rc = app.exec();
    classicAltTab(false);
    dolphinForFolders(false);
    ownShellWindow(false);
    return rc;
}
