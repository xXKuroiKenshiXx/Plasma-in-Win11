// controller.h - the Plasma for Windows engine (src/engine) exposed to QML.
//
// Every action runs on a worker thread, one at a time; QML follows the
// state properties (refreshed every two seconds) and the log signal.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

class Controller : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString windowsVersion READ windowsVersion CONSTANT)
    Q_PROPERTY(QString root READ root NOTIFY stateChanged)
    Q_PROPERTY(bool installed READ installed NOTIFY stateChanged)
    Q_PROPERTY(bool plasmaRunning READ plasmaRunning NOTIFY stateChanged)
    Q_PROPERTY(bool explorerRunning READ explorerRunning NOTIFY stateChanged)
    Q_PROPERTY(bool testMode READ testMode NOTIFY stateChanged)
    Q_PROPERTY(bool plasmaIsShell READ plasmaIsShell NOTIFY stateChanged)
    Q_PROPERTY(bool hasShellBackup READ hasShellBackup NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool spanish READ spanish CONSTANT)
    Q_PROPERTY(QString defaultInstallDir READ defaultInstallDir CONSTANT)
    // "--setup": open the installer even when Plasma is installed
    Q_PROPERTY(bool forceSetup READ forceSetup CONSTANT)
    // "--zip <file>": preselect a runtime zip in the installer (offline install)
    Q_PROPERTY(QString initialZip READ initialZip CONSTANT)
    // "--target <folder>": preset the install folder
    Q_PROPERTY(QString initialTarget READ initialTarget CONSTANT)

public:
    explicit Controller(QObject *parent = nullptr);

    QString windowsVersion() const;
    QString root() const { return m_root; }
    bool installed() const { return m_installed; }
    bool plasmaRunning() const { return m_plasmaRunning; }
    bool explorerRunning() const { return m_explorerRunning; }
    bool testMode() const { return m_testMode; }
    bool plasmaIsShell() const { return m_plasmaIsShell; }
    bool hasShellBackup() const { return m_hasShellBackup; }
    bool busy() const { return m_busy; }
    bool spanish() const;
    QString defaultInstallDir() const;
    bool forceSetup() const;
    QString initialZip() const;
    QString initialTarget() const;

    // UI text in the Windows display language (English source strings)
    Q_INVOKABLE QString t(const QString &english) const;

    Q_INVOKABLE void startPlasma();
    Q_INVOKABLE void stopPlasma();
    Q_INVOKABLE void startTest(int minutes);
    Q_INVOKABLE void stopTest();
    Q_INVOKABLE void closeExplorer();
    Q_INVOKABLE void startExplorer();
    Q_INVOKABLE void restartExplorer();
    Q_INVOKABLE void usePlasmaAsShell();
    Q_INVOKABLE void useExplorerAsShell();
    Q_INVOKABLE void backupShell();
    Q_INVOKABLE void restoreShell();
    Q_INVOKABLE void importTaskbarPins();
    Q_INVOKABLE void openLogsFolder();
    Q_INVOKABLE void setRoot(const QString &root);
    Q_INVOKABLE void refresh();
    // The intro chime through the Windows sound API (no Qt Multimedia).
    Q_INVOKABLE void playIntroSound();
    // Installer background music (looped); stops with false.
    Q_INVOKABLE void playMusic(bool on);

    // Installer: compatibility check, then download (or local zip) and install.
    Q_INVOKABLE void checkSystem(const QString &targetDir); // -> systemChecked
    Q_INVOKABLE void install(const QString &targetDir, const QString &localZip); // -> installProgress, installFinished
    // Runtime integrity of the current install (results in the log).
    Q_INVOKABLE void checkRuntime();

Q_SIGNALS:
    void stateChanged();
    void busyChanged();
    void logLine(const QString &line);
    // [{title, detail, state: "ok" | "warning" | "failed"}]
    void systemChecked(const QVariantList &results);
    void installProgress(int percent, const QString &text);
    void installFinished(bool ok, const QString &error);

private:
    template<typename Fn>
    void run(Fn job);

    QString m_root;
    bool m_installed = false;
    bool m_plasmaRunning = false;
    bool m_explorerRunning = false;
    bool m_testMode = false;
    bool m_plasmaIsShell = false;
    bool m_hasShellBackup = false;
    bool m_busy = false;
    QTimer m_refresh;
    QByteArray m_sound, m_music; // must outlive the asynchronous PlaySound
};
