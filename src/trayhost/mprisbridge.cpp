/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/
// mprisbridge.cpp - see mprisbridge.h
#include "mprisbridge.h"

#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QMetaObject>
#include <QPointer>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

#include <windows.h>

#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>

#include <chrono>
#include <map>

namespace wmc = winrt::Windows::Media::Control;
namespace wss = winrt::Windows::Storage::Streams;

namespace {

QString AppName(const QString &aumid)
{
    try {
        const auto info = winrt::Windows::ApplicationModel::AppInfo::GetFromAppUserModelId(winrt::hstring(aumid.toStdWString()));
        const QString name = QString::fromStdWString(std::wstring(info.DisplayInfo().DisplayName()));
        if (!name.isEmpty())
            return name;
    } catch (...) {
    }
    // classic apps report their exe ("Spotify.exe", "chrome"), packaged ones "Publisher.App_hash!Id"
    QString name = aumid.section(u'\\', -1).section(u'!', 0, 0).section(u'_', 0, 0);
    if (name.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive))
        name.chop(4);
    name = name.section(u'.', -1);
    return name.isEmpty() ? QStringLiteral("Media") : name;
}

// saves the cover image once per track; MPRIS hands widgets a file URL
QString SaveArt(const wmc::GlobalSystemMediaTransportControlsSessionMediaProperties &props, const QString &key)
{
    const auto thumb = props.Thumbnail();
    if (!thumb)
        return QString();
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + QStringLiteral("/pw-mpris");
    QDir().mkpath(dir);
    const QString file = dir + u'/' + QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex().left(16)) + QStringLiteral(".img");
    if (QFile::exists(file))
        return QUrl::fromLocalFile(file).toString();
    try {
        const wss::IRandomAccessStreamWithContentType stream = thumb.OpenReadAsync().get();
        const uint32_t size = uint32_t(stream.Size());
        if (size == 0 || size > 16 * 1024 * 1024)
            return QString();
        wss::DataReader reader(stream);
        reader.LoadAsync(size).get();
        QByteArray bytes(int(size), Qt::Uninitialized);
        reader.ReadBytes(winrt::array_view<uint8_t>(reinterpret_cast<uint8_t *>(bytes.data()), reinterpret_cast<uint8_t *>(bytes.data()) + size));
        QFile out(file);
        if (out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size())
            return QUrl::fromLocalFile(file).toString();
    } catch (...) {
    }
    return QString();
}

} // namespace

// ---- bridge -----------------------------------------------------------------------------------

MprisBridge::MprisBridge(QObject *parent)
    : QObject(parent)
{
    if (!QDBusConnection::sessionBus().isConnected())
        return;
    m_worker = std::thread([this] { workerLoop(); });
}

MprisBridge::~MprisBridge()
{
    {
        std::lock_guard<std::mutex> g(m_lock);
        m_quit = true;
    }
    m_wake.notify_all();
    if (m_worker.joinable())
        m_worker.join();
    qDeleteAll(m_players);
}

void MprisBridge::command(const QString &id, const QString &action, qint64 value)
{
    {
        std::lock_guard<std::mutex> g(m_lock);
        m_jobs.push_back([id, action, value] {
            const auto manager = wmc::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
            for (const auto &s : manager.GetSessions()) {
                if (QString::fromStdWString(std::wstring(s.SourceAppUserModelId())) != id)
                    continue;
                if (action == QLatin1String("play"))
                    s.TryPlayAsync().get();
                else if (action == QLatin1String("pause"))
                    s.TryPauseAsync().get();
                else if (action == QLatin1String("playpause"))
                    s.TryTogglePlayPauseAsync().get();
                else if (action == QLatin1String("stop"))
                    s.TryStopAsync().get();
                else if (action == QLatin1String("next"))
                    s.TrySkipNextAsync().get();
                else if (action == QLatin1String("previous"))
                    s.TrySkipPreviousAsync().get();
                else if (action == QLatin1String("seek"))
                    s.TryChangePlaybackPositionAsync(qMax<qint64>(0, value) * 10).get(); // µs -> 100 ns
                break;
            }
        });
    }
    m_wake.notify_all();
}

void MprisBridge::workerLoop()
{
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    wmc::GlobalSystemMediaTransportControlsSessionManager manager{nullptr};
    std::map<std::wstring, QString> art; // session -> "title|artist" of the saved cover
    for (;;) {
        QList<MediaSessionState> sessions;
        try {
            if (!manager)
                manager = wmc::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
            for (const auto &s : manager.GetSessions()) {
                MediaSessionState st;
                st.id = QString::fromStdWString(std::wstring(s.SourceAppUserModelId()));
                st.identity = AppName(st.id);
                const auto info = s.GetPlaybackInfo();
                switch (info.PlaybackStatus()) {
                case wmc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing: st.status = QStringLiteral("Playing"); break;
                case wmc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused: st.status = QStringLiteral("Paused"); break;
                default: st.status = QStringLiteral("Stopped"); break;
                }
                const auto controls = info.Controls();
                st.canPlay = controls.IsPlayEnabled() || controls.IsPlayPauseToggleEnabled();
                st.canPause = controls.IsPauseEnabled() || controls.IsPlayPauseToggleEnabled();
                st.canNext = controls.IsNextEnabled();
                st.canPrevious = controls.IsPreviousEnabled();
                st.canSeek = controls.IsPlaybackPositionEnabled();
                const auto timeline = s.GetTimelineProperties();
                st.lengthUs = std::chrono::duration_cast<std::chrono::microseconds>(timeline.EndTime() - timeline.StartTime()).count();
                st.positionUs = std::chrono::duration_cast<std::chrono::microseconds>(timeline.Position()).count();
                // the reported position is from LastUpdatedTime; advance it while playing
                if (st.status == QLatin1String("Playing")) {
                    const auto since = winrt::clock::now() - timeline.LastUpdatedTime();
                    st.positionUs += std::chrono::duration_cast<std::chrono::microseconds>(since).count();
                    if (st.lengthUs > 0)
                        st.positionUs = qMin(st.positionUs, st.lengthUs);
                }
                try {
                    const auto props = s.TryGetMediaPropertiesAsync().get();
                    st.title = QString::fromStdWString(std::wstring(props.Title()));
                    st.album = QString::fromStdWString(std::wstring(props.AlbumTitle()));
                    const QString artist = QString::fromStdWString(std::wstring(props.Artist()));
                    if (!artist.isEmpty())
                        st.artists = {artist};
                    const QString key = st.id + u'|' + st.title + u'|' + artist;
                    st.artUrl = SaveArt(props, key);
                } catch (...) {
                }
                sessions.append(st);
            }
        } catch (...) {
            manager = nullptr;
        }
        QPointer<MprisBridge> self(this);
        QMetaObject::invokeMethod(this, [self, sessions] {
            if (self)
                self->apply(sessions);
        }, Qt::QueuedConnection);

        std::unique_lock<std::mutex> g(m_lock);
        m_wake.wait_for(g, std::chrono::seconds(1), [this] { return m_quit || !m_jobs.empty(); });
        if (m_quit)
            break;
        while (!m_jobs.empty()) {
            auto job = std::move(m_jobs.front());
            m_jobs.pop_front();
            g.unlock();
            try {
                job();
            } catch (...) {
            }
            g.lock();
        }
    }
    winrt::uninit_apartment();
}

void MprisBridge::apply(const QList<MediaSessionState> &sessions)
{
    QSet<QString> present;
    int number = 0;
    for (const MediaSessionState &st : sessions) {
        present.insert(st.id);
        if (MprisPlayer *p = m_players.value(st.id))
            p->update(st);
        else
            m_players.insert(st.id, new MprisPlayer(this, st, ++number + int(m_players.size())));
    }
    for (auto it = m_players.begin(); it != m_players.end();) {
        if (!present.contains(it.key())) {
            delete it.value();
            it = m_players.erase(it);
        } else {
            ++it;
        }
    }
}

// ---- one player ---------------------------------------------------------------------------------

MprisPlayer::MprisPlayer(MprisBridge *bridge, const MediaSessionState &state, int number)
    : m_bridge(bridge)
    , m_state(state)
{
    new MprisRootAdaptor(this);
    new MprisPlayerAdaptor(this);
    QString name = state.identity;
    name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")), QStringLiteral("_"));
    if (name.isEmpty() || name[0].isDigit())
        name.prepend(u'p');
    m_service = QStringLiteral("org.mpris.MediaPlayer2.%1.windows%2").arg(name).arg(number);
    m_connection = QStringLiteral("pw-mpris-%1").arg(number);
    QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, m_connection);
    bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), this, QDBusConnection::ExportAdaptors);
    bus.registerService(m_service);
}

MprisPlayer::~MprisPlayer()
{
    QDBusConnection bus(m_connection);
    bus.unregisterService(m_service);
    bus.unregisterObject(QStringLiteral("/org/mpris/MediaPlayer2"));
    QDBusConnection::disconnectFromBus(m_connection);
}

QVariantMap MprisPlayer::metadata() const
{
    QVariantMap m;
    const QString track = QStringLiteral("/org/plasmawindows/track/%1").arg(qHash(m_state.title + m_state.artists.join(u',')));
    m.insert(QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath(track)));
    if (m_state.lengthUs > 0)
        m.insert(QStringLiteral("mpris:length"), qlonglong(m_state.lengthUs));
    if (!m_state.artUrl.isEmpty())
        m.insert(QStringLiteral("mpris:artUrl"), m_state.artUrl);
    m.insert(QStringLiteral("xesam:title"), m_state.title);
    if (!m_state.artists.isEmpty())
        m.insert(QStringLiteral("xesam:artist"), m_state.artists);
    if (!m_state.album.isEmpty())
        m.insert(QStringLiteral("xesam:album"), m_state.album);
    return m;
}

void MprisPlayer::update(const MediaSessionState &st)
{
    const MediaSessionState old = m_state;
    m_state = st;
    QVariantMap changed;
    if (old.status != st.status)
        changed.insert(QStringLiteral("PlaybackStatus"), st.status);
    if (old.title != st.title || old.artists != st.artists || old.album != st.album || old.artUrl != st.artUrl || old.lengthUs != st.lengthUs)
        changed.insert(QStringLiteral("Metadata"), metadata());
    if (old.canPlay != st.canPlay)
        changed.insert(QStringLiteral("CanPlay"), st.canPlay);
    if (old.canPause != st.canPause)
        changed.insert(QStringLiteral("CanPause"), st.canPause);
    if (old.canNext != st.canNext)
        changed.insert(QStringLiteral("CanGoNext"), st.canNext);
    if (old.canPrevious != st.canPrevious)
        changed.insert(QStringLiteral("CanGoPrevious"), st.canPrevious);
    if (old.canSeek != st.canSeek)
        changed.insert(QStringLiteral("CanSeek"), st.canSeek);
    if (!changed.isEmpty())
        propertiesChanged(QStringLiteral("org.mpris.MediaPlayer2.Player"), changed);
    // a jump in position that playing time does not explain: tell widgets (MPRIS Seeked)
    const qint64 expected = old.positionUs + (old.status == QLatin1String("Playing") ? 1000000 : 0);
    if (qAbs(st.positionUs - expected) > 3000000) {
        QDBusMessage seeked = QDBusMessage::createSignal(QStringLiteral("/org/mpris/MediaPlayer2"),
                                                         QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("Seeked"));
        seeked << qlonglong(st.positionUs);
        QDBusConnection(m_connection).send(seeked);
    }
}

void MprisPlayer::propertiesChanged(const QString &iface, const QVariantMap &changed)
{
    QDBusMessage msg = QDBusMessage::createSignal(QStringLiteral("/org/mpris/MediaPlayer2"), QStringLiteral("org.freedesktop.DBus.Properties"),
                                                  QStringLiteral("PropertiesChanged"));
    msg << iface << changed << QStringList();
    QDBusConnection(m_connection).send(msg);
}

MprisRootAdaptor::MprisRootAdaptor(MprisPlayer *player)
    : QDBusAbstractAdaptor(player)
    , m_player(player)
{
}

MprisPlayerAdaptor::MprisPlayerAdaptor(MprisPlayer *player)
    : QDBusAbstractAdaptor(player)
    , m_player(player)
{
}
