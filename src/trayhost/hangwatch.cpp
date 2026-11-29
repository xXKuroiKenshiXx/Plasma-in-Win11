/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#include "hangwatch.h"

#include <QCoreApplication>
#include <QDir>
#include <QProcess>

#include <windows.h>
#include <tlhelp32.h>

void logLine(const QString &line); // windowstrayhost.cpp

namespace {

const int kInterval = 5;       // seconds between checks
const int kHungLimit = 20;     // seconds "not responding" before a restart
const int kRestartAfter = 10;  // seconds without plasmashell after we ended it

DWORD plasmashellPid()
{
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok && !pid; ok = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, L"plasmashell.exe") == 0) {
            pid = pe.th32ProcessID;
        }
    }
    CloseHandle(snap);
    return pid;
}

// any visible top-level window of the process that Windows considers hung
bool isHung(DWORD pid)
{
    struct Ctx {
        DWORD pid;
        bool hung;
    } ctx{pid, false};
    EnumWindows(
        [](HWND hwnd, LPARAM lp) -> BOOL {
            auto *c = reinterpret_cast<Ctx *>(lp);
            DWORD owner = 0;
            GetWindowThreadProcessId(hwnd, &owner);
            if (owner == c->pid && IsWindowVisible(hwnd) && IsHungAppWindow(hwnd)) {
                c->hung = true;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));
    return ctx.hung;
}

} // namespace

HangWatch::HangWatch(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(kInterval * 1000);
    connect(&m_timer, &QTimer::timeout, this, &HangWatch::check);
    m_timer.start();
}

void HangWatch::check()
{
    const DWORD pid = plasmashellPid();
    if (!pid) {
        // ended by us: start it again; ended by the user (Stop Plasma): the
        // session stops this tray host too, so this never fights a stop
        if (m_missingSeconds > 0 && (m_missingSeconds += kInterval) >= kRestartAfter) {
            m_missingSeconds = 0;
            const QString exe = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("plasmashell.exe"));
            logLine(QStringLiteral("hang watch: starting plasmashell again"));
            QProcess::startDetached(exe, {});
        }
        return;
    }
    m_missingSeconds = 0;
    m_hungSeconds = isHung(pid) ? m_hungSeconds + kInterval : 0;
    if (m_hungSeconds < kHungLimit) {
        return;
    }
    logLine(QStringLiteral("hang watch: plasmashell not responding for %1 s - restarting it").arg(m_hungSeconds));
    m_hungSeconds = 0;
    if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid)) {
        TerminateProcess(h, 1);
        CloseHandle(h);
        m_missingSeconds = 1; // restart on the next checks
    }
}
