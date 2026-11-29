#include "controller.h"

#include "../engine/check.h"
#include "../engine/components.h"
#include "../engine/core.h"
#include "../engine/installer.h"
#include "../engine/i18n.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QDesktopServices>
#include <QFile>
#include <QMetaObject>
#include <QPointer>
#include <QThread>
#include <QUrl>

#include <windows.h>
#include <mmsystem.h>

namespace {

std::wstring W(const QString &s)
{
    return s.toStdWString();
}

QString Q(const std::wstring &s)
{
    return QString::fromStdWString(s);
}

} // namespace

Controller::Controller(QObject *parent)
    : QObject(parent)
{
    m_refresh.setInterval(2000);
    connect(&m_refresh, &QTimer::timeout, this, &Controller::refresh);
    m_refresh.start();
    refresh();
}

QString Controller::windowsVersion() const
{
    return Q(pw::WindowsVersionText());
}

bool Controller::spanish() const
{
    return pw::UiIsSpanish();
}

QString Controller::t(const QString &english) const
{
    const std::wstring en = W(english);
    return Q(pw::T(en.c_str()));
}

void Controller::refresh()
{
    m_root = Q(pw::FindRoot());
    m_installed = pw::IsValidRoot(W(m_root));
    m_plasmaRunning = m_installed && pw::IsRunning(W(m_root), L"plasmashell.exe");
    m_explorerRunning = pw::ExplorerRunning();
    m_testMode = pw::TestActive();
    m_plasmaIsShell = pw::ShellValue().find(L"--session") != std::wstring::npos;
    m_hasShellBackup = !pw::ShellBackup().empty();
    m_folderProtection = pw::FolderProtectionOn();
    m_running.clear();
    for (const pw::Component &comp : pw::Components()) {
        m_running.insert(Q(comp.id), m_installed && pw::ComponentRunning(W(m_root), comp.id));
    }
    Q_EMIT stateChanged();
}

// One job at a time on a worker thread; log lines come back to the UI
// thread through a queued signal.
template<typename Fn>
void Controller::run(Fn job)
{
    if (m_busy) {
        return;
    }
    m_busy = true;
    Q_EMIT busyChanged();
    QPointer<Controller> self(this);
    const std::wstring root = W(m_root);
    QThread *thread = QThread::create([self, root, job] {
        pw::Log log = [self](const std::wstring &line) {
            if (self) {
                QMetaObject::invokeMethod(self, "logLine", Qt::QueuedConnection, Q_ARG(QString, Q(pw::TrLog(line))));
            }
        };
        job(root, log);
    });
    connect(thread, &QThread::finished, this, [this, thread] {
        thread->deleteLater();
        m_busy = false;
        Q_EMIT busyChanged();
        refresh();
    });
    thread->start();
}

void Controller::startPlasma()
{
    run([](const std::wstring &root, const pw::Log &log) { pw::StartSession(root, log); });
}

void Controller::stopPlasma()
{
    run([](const std::wstring &root, const pw::Log &log) { pw::StopSession(root, log); });
}

void Controller::startTest(int minutes)
{
    run([minutes](const std::wstring &root, const pw::Log &log) { pw::StartTest(root, minutes, log); });
}

void Controller::stopTest()
{
    run([](const std::wstring &root, const pw::Log &log) { pw::StopTest(root, log); });
}

void Controller::closeExplorer()
{
    run([](const std::wstring &, const pw::Log &log) { pw::ExplorerExit(log); });
}

void Controller::startExplorer()
{
    run([](const std::wstring &, const pw::Log &log) { pw::ExplorerStart(log); });
}

void Controller::restartExplorer()
{
    run([](const std::wstring &, const pw::Log &log) { pw::ExplorerRestart(log); });
}

void Controller::usePlasmaAsShell()
{
    run([](const std::wstring &root, const pw::Log &log) { pw::ShellUsePlasma(root, log); });
}

void Controller::useExplorerAsShell()
{
    run([](const std::wstring &, const pw::Log &log) { pw::ShellUseExplorer(log); });
}

void Controller::backupShell()
{
    run([](const std::wstring &, const pw::Log &log) { pw::ShellBackupNow(log); });
}

void Controller::restoreShell()
{
    run([](const std::wstring &, const pw::Log &log) { pw::ShellRestore(log); });
}

void Controller::importTaskbarPins()
{
    run([](const std::wstring &root, const pw::Log &log) { pw::ImportTaskbar(root, log); });
}

void Controller::openLogsFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(Q(pw::SessionDir())));
}

void Controller::setRoot(const QString &root)
{
    if (pw::IsValidRoot(W(root))) {
        pw::SaveRoot(W(root));
        refresh();
    }
}

QString Controller::defaultInstallDir() const
{
    return Q(pw::DefaultInstallDir());
}

void Controller::checkSystem(const QString &targetDir)
{
    QPointer<Controller> self(this);
    const std::wstring target = W(targetDir);
    QThread *thread = QThread::create([self, target] {
        QVariantList list;
        for (const pw::CheckResult &r : pw::CheckSystem(target)) {
            const char *state = r.state == pw::CheckState::Ok ? "ok" : r.state == pw::CheckState::Warning ? "warning" : "failed";
            list.append(QVariantMap{{QStringLiteral("title"), Q(pw::T(r.title.c_str()))},
                                    {QStringLiteral("detail"), Q(pw::TrLog(r.detail))},
                                    {QStringLiteral("state"), QString::fromLatin1(state)}});
        }
        if (self) {
            QMetaObject::invokeMethod(self, "systemChecked", Qt::QueuedConnection, Q_ARG(QVariantList, list));
        }
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void Controller::install(const QString &targetDir, const QString &localZip)
{
    if (m_busy) {
        return;
    }
    m_busy = true;
    Q_EMIT busyChanged();
    QPointer<Controller> self(this);
    const std::wstring target = W(targetDir), zip = W(localZip);
    QThread *thread = QThread::create([self, target, zip] {
        auto progress = [](void *ctx, int percent, const std::wstring &text) {
            auto *c = static_cast<QPointer<Controller> *>(ctx);
            if (*c) {
                QMetaObject::invokeMethod(*c, "installProgress", Qt::QueuedConnection, Q_ARG(int, percent), Q_ARG(QString, Q(text)));
            }
        };
        QPointer<Controller> ctx = self;
        std::wstring error;
        const bool ok = pw::InstallRuntime(target, zip, progress, &ctx, error);
        if (self) {
            QMetaObject::invokeMethod(self, "installFinished", Qt::QueuedConnection, Q_ARG(bool, ok), Q_ARG(QString, Q(pw::TrLog(error))));
        }
    });
    connect(thread, &QThread::finished, this, [this, thread] {
        thread->deleteLater();
        m_busy = false;
        Q_EMIT busyChanged();
        refresh();
    });
    thread->start();
}

void Controller::checkRuntime()
{
    run([](const std::wstring &root, const pw::Log &log) { pw::CheckRuntime(root, L"", log); });
}

void Controller::playIntroSound()
{
    if (m_sound.isEmpty()) {
        QFile f(QStringLiteral(":/assets/intro.wav"));
        if (f.open(QIODevice::ReadOnly)) {
            m_sound = f.readAll();
        }
    }
    if (!m_sound.isEmpty()) {
        PlaySoundW(reinterpret_cast<LPCWSTR>(m_sound.constData()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
}

bool Controller::forceSetup() const
{
    const QStringList args = QCoreApplication::arguments();
    return args.contains(QStringLiteral("--setup")) || args.contains(QStringLiteral("--zip"));
}

void Controller::playMusic(bool on)
{
    if (!on) {
        PlaySoundW(nullptr, nullptr, 0);
        return;
    }
    if (m_music.isEmpty()) {
        QFile f(QStringLiteral(":/assets/setup-music.wav"));
        if (f.open(QIODevice::ReadOnly)) {
            m_music = f.readAll();
        }
    }
    if (!m_music.isEmpty()) {
        PlaySoundW(reinterpret_cast<LPCWSTR>(m_music.constData()), nullptr, SND_MEMORY | SND_ASYNC | SND_LOOP | SND_NODEFAULT);
    }
}

QString Controller::initialZip() const
{
    const QStringList args = QCoreApplication::arguments();
    const int i = args.indexOf(QStringLiteral("--zip"));
    return i > 0 && i + 1 < args.size() ? args.at(i + 1) : QString();
}

QString Controller::initialTarget() const
{
    const QStringList args = QCoreApplication::arguments();
    const int i = args.indexOf(QStringLiteral("--target"));
    return i > 0 && i + 1 < args.size() ? args.at(i + 1) : defaultInstallDir();
}

QVariantList Controller::components() const
{
    QVariantList list;
    for (const pw::Component &comp : pw::Components()) {
        list.append(QVariantMap{{QStringLiteral("id"), Q(comp.id)},
                                {QStringLiteral("title"), Q(pw::T(comp.title.c_str()))},
                                {QStringLiteral("service"), comp.service}});
    }
    return list;
}

void Controller::startComponent(const QString &id)
{
    run([id](const std::wstring &root, const pw::Log &log) { pw::StartComponent(root, W(id), log); });
}

void Controller::restartComponent(const QString &id)
{
    run([id](const std::wstring &root, const pw::Log &log) { pw::RestartComponent(root, W(id), log); });
}

void Controller::stopComponent(const QString &id)
{
    run([id](const std::wstring &root, const pw::Log &log) { pw::StopComponent(root, W(id), log); });
}

bool Controller::takeScreenshot(int mode)
{
    HWND target = FindWindowExW(HWND_MESSAGE, nullptr, L"STATIC", L"PlasmaWindowsScreenshot");
    if (!target) {
        Q_EMIT logLine(Q(pw::TrLog(L"ERROR: screenshots need the tray host (start Plasma first)")));
        return false;
    }
    return PostMessageW(target, 0x8000 + 0x50, WPARAM(mode), 0);
}

void Controller::allowInWindowsSecurity()
{
    run([](const std::wstring &root, const pw::Log &log) { pw::AllowInWindowsSecurity(root, log); });
}

void Controller::copyText(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}
