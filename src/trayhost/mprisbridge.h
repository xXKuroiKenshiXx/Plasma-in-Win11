/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/
// mprisbridge.h - the media sessions Windows knows (the "now playing" of
// Spotify, browsers, Media Player... : GlobalSystemMediaTransportControls)
// published as MPRIS2 players on the session D-Bus, the Linux protocol every
// Plasma media widget speaks (media controller, task manager, lock screen,
// third-party music widgets). One bus connection per player, as MPRIS needs
// one bus name per player with the same object path.
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

struct MediaSessionState {
    QString id;        // SourceAppUserModelId
    QString identity;  // display name of the application
    QString status;    // MPRIS PlaybackStatus: Playing, Paused, Stopped
    QString title, album, artUrl;
    QStringList artists;
    qint64 lengthUs = 0, positionUs = 0;
    bool canPlay = false, canPause = false, canNext = false, canPrevious = false, canSeek = false;
};

class MprisPlayer;

class MprisBridge : public QObject
{
    Q_OBJECT

public:
    explicit MprisBridge(QObject *parent = nullptr);
    ~MprisBridge() override;
    // runs a media command on the session with this id (worker thread)
    void command(const QString &id, const QString &action, qint64 value = 0);

private:
    void workerLoop();
    void apply(const QList<MediaSessionState> &sessions);

    QHash<QString, MprisPlayer *> m_players;
    std::thread m_worker;
    std::mutex m_lock;
    std::condition_variable m_wake;
    std::deque<std::function<void()>> m_jobs;
    bool m_quit = false;
};

// the object at /org/mpris/MediaPlayer2 of one player
class MprisPlayer : public QObject
{
    Q_OBJECT

public:
    MprisPlayer(MprisBridge *bridge, const MediaSessionState &state, int number);
    ~MprisPlayer() override;
    void update(const MediaSessionState &state);
    const MediaSessionState &state() const { return m_state; }
    void command(const QString &action, qint64 value = 0) { m_bridge->command(m_state.id, action, value); }
    QVariantMap metadata() const;

private:
    void propertiesChanged(const QString &iface, const QVariantMap &changed);

    MprisBridge *m_bridge;
    MediaSessionState m_state;
    QString m_connection, m_service;
};

class MprisRootAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ no)
    Q_PROPERTY(bool CanRaise READ no)
    Q_PROPERTY(bool CanSetFullscreen READ no)
    Q_PROPERTY(bool Fullscreen READ no)
    Q_PROPERTY(bool HasTrackList READ no)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ empty)
    Q_PROPERTY(QStringList SupportedMimeTypes READ empty)

public:
    explicit MprisRootAdaptor(MprisPlayer *player);
    bool no() const { return false; }
    QString identity() const { return m_player->state().identity; }
    QString desktopEntry() const { return QString(); }
    QStringList empty() const { return {}; }

public Q_SLOTS:
    void Raise() {}
    void Quit() {}

private:
    MprisPlayer *m_player;
};

class MprisPlayerAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus)
    Q_PROPERTY(double Rate READ one)
    Q_PROPERTY(double MinimumRate READ one)
    Q_PROPERTY(double MaximumRate READ one)
    Q_PROPERTY(bool Shuffle READ no)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ one)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(bool CanGoNext READ canNext)
    Q_PROPERTY(bool CanGoPrevious READ canPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ yes)

public:
    explicit MprisPlayerAdaptor(MprisPlayer *player);
    QString playbackStatus() const { return m_player->state().status; }
    QString loopStatus() const { return QStringLiteral("None"); }
    double one() const { return 1.0; }
    bool no() const { return false; }
    bool yes() const { return true; }
    QVariantMap metadata() const { return m_player->metadata(); }
    qlonglong position() const { return m_player->state().positionUs; }
    bool canNext() const { return m_player->state().canNext; }
    bool canPrevious() const { return m_player->state().canPrevious; }
    bool canPlay() const { return m_player->state().canPlay; }
    bool canPause() const { return m_player->state().canPause; }
    bool canSeek() const { return m_player->state().canSeek; }

public Q_SLOTS:
    void Next() { m_player->command(QStringLiteral("next")); }
    void Previous() { m_player->command(QStringLiteral("previous")); }
    void Pause() { m_player->command(QStringLiteral("pause")); }
    void PlayPause() { m_player->command(QStringLiteral("playpause")); }
    void Stop() { m_player->command(QStringLiteral("stop")); }
    void Play() { m_player->command(QStringLiteral("play")); }
    void Seek(qlonglong offsetUs) { m_player->command(QStringLiteral("seek"), m_player->state().positionUs + offsetUs); }
    void SetPosition(const QDBusObjectPath &, qlonglong positionUs) { m_player->command(QStringLiteral("seek"), positionUs); }
    void OpenUri(const QString &) {}

Q_SIGNALS:
    void Seeked(qlonglong positionUs);

private:
    MprisPlayer *m_player;
};
