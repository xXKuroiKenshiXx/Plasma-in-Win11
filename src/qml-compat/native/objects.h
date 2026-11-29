// objects.h - QML-facing objects of the Windows backends: the per-device
// objects Linux APIs hand to widgets (BluezQt::Device, a PulseAudio sink),
// the filter model the Linux proxy models map to, and the constants Linux
// modules expose as C++ enums (names that QML itself could not declare).
#pragma once

#include <QAbstractTableModel>
#include <QObject>
#include <QSortFilterProxyModel>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace pw {

// ---- Bluetooth ------------------------------------------------------------------------------

class BtAdapter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString systemName READ name CONSTANT)
    Q_PROPERTY(QString address READ address CONSTANT)
    Q_PROPERTY(QString ubi READ ubi CONSTANT)
    Q_PROPERTY(bool powered READ powered WRITE setPowered NOTIFY poweredChanged)
    Q_PROPERTY(bool discoverable READ falseValue CONSTANT)
    Q_PROPERTY(bool discovering READ falseValue CONSTANT)
    Q_PROPERTY(bool pairable READ trueValue CONSTANT)

public:
    using QObject::QObject;
    QString name() const { return QStringLiteral("Bluetooth"); }
    QString address() const { return QString(); }
    QString ubi() const { return QStringLiteral("/org/bluez/hci0"); }
    bool powered() const;
    void setPowered(bool on);
    bool falseValue() const { return false; }
    bool trueValue() const { return true; }
    // BluezQt API: return a pending call; nothing to wait for on Windows
    Q_INVOKABLE QVariant startDiscovery();
    Q_INVOKABLE QVariant stopDiscovery() { return {}; }

Q_SIGNALS:
    void poweredChanged();
};

class BtDevice : public QObject // BluezQt.Device
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString friendlyName READ name NOTIFY changed)
    Q_PROPERTY(QString remoteName READ name NOTIFY changed)
    Q_PROPERTY(QString address READ address CONSTANT)
    Q_PROPERTY(QString ubi READ ubi CONSTANT)
    Q_PROPERTY(QString icon READ icon NOTIFY changed)
    Q_PROPERTY(int type READ type NOTIFY changed)
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    Q_PROPERTY(bool paired READ trueValue CONSTANT)
    Q_PROPERTY(bool trusted READ trueValue CONSTANT)
    Q_PROPERTY(bool blocked READ falseValue CONSTANT)
    Q_PROPERTY(QStringList uuids READ uuids NOTIFY changed)
    Q_PROPERTY(QObject *adapter READ adapter CONSTANT)
    Q_PROPERTY(QVariant battery READ battery CONSTANT)
    Q_PROPERTY(QVariant mediaPlayer READ battery CONSTANT)

public:
    // numbers as backend.cpp BtKind() assigns them
    enum Type { Phone, Modem, Computer, Network, Headset, Headphones, AudioVideo, Keyboard, Mouse, Joypad, Tablet,
                Peripheral, Camera, Printer, Imaging, Wearable, Toy, Health, Uncategorized, OtherAudio };
    Q_ENUM(Type)
    BtDevice(const QString &address, QObject *adapter, QObject *parent);
    void update(const QVariantMap &row);
    QString name() const { return m_name; }
    QString address() const { return m_address; }
    QString ubi() const;
    QString icon() const { return m_icon; }
    int type() const { return m_type; }
    bool connected() const { return m_connected; }
    QStringList uuids() const { return m_uuids; }
    QObject *adapter() const { return m_adapter; }
    QVariant battery() const { return {}; }
    bool trueValue() const { return true; }
    bool falseValue() const { return false; }
    // Windows has no public API to connect a paired classic device from an
    // app: the Bluetooth page of Windows Settings opens instead
    Q_INVOKABLE QVariant connectToDevice();
    Q_INVOKABLE QVariant disconnectFromDevice();

Q_SIGNALS:
    void changed();

private:
    QString m_address, m_name, m_icon;
    QStringList m_uuids;
    int m_type = 18;
    bool m_connected = false;
    QObject *m_adapter;
};

// BluezQt.MediaPlayer: Windows exposes no AVRCP player to apps; the type
// exists for its enum and as a property type
class BtMediaPlayer : public QObject
{
    Q_OBJECT
public:
    enum Status { Playing, Stopped, Paused, ForwardSeek, ReverseSeek, Error };
    Q_ENUM(Status)
    using QObject::QObject;
};

// BluezQt.Rfkill
class BtRfkill : public QObject
{
    Q_OBJECT
public:
    enum State { Unblocked, SoftBlocked, HardBlocked, Unknown };
    Q_ENUM(State)
    using QObject::QObject;
};

// ---- audio ----------------------------------------------------------------------------------

// an output or input device, or an application's stream (PulseAudio object)
class AudioObject : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ id CONSTANT)
    Q_PROPERTY(QString description READ description NOTIFY changed)
    Q_PROPERTY(int index READ index NOTIFY changed)
    Q_PROPERTY(qint64 volume READ volume WRITE setVolume NOTIFY changed)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY changed)
    Q_PROPERTY(bool default READ isDefault WRITE setDefault NOTIFY changed)
    Q_PROPERTY(bool hasVolume READ trueValue CONSTANT)
    Q_PROPERTY(bool volumeWritable READ trueValue CONSTANT)
    Q_PROPERTY(bool corked READ falseValue CONSTANT)
    Q_PROPERTY(bool virtualStream READ falseValue CONSTANT)
    Q_PROPERTY(qint64 deviceIndex READ deviceIndex WRITE setDeviceIndex NOTIFY changed)
    Q_PROPERTY(QVariantMap pulseProperties READ pulseProperties NOTIFY changed)
    Q_PROPERTY(QVariantMap client READ client NOTIFY changed)
    Q_PROPERTY(QVariantList ports READ ports CONSTANT)
    Q_PROPERTY(int activePortIndex READ activePortIndex CONSTANT)
    Q_PROPERTY(QString iconName READ iconName NOTIFY changed)

public:
    enum Kind { Sink, Source, Stream };
    AudioObject(Kind kind, const QString &id, QObject *parent);
    void update(const QVariantMap &row);
    QVariantMap row() const;

    QString id() const { return m_id; }
    QString description() const { return m_description; }
    int index() const { return m_index; }
    qint64 volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    bool isDefault() const { return m_default; }
    qint64 deviceIndex() const { return 0; }
    QVariantMap pulseProperties() const;
    QVariantMap client() const { return {{QStringLiteral("name"), m_description}}; }
    QVariantList ports() const { return {}; }
    int activePortIndex() const { return -1; }
    QString iconName() const { return m_icon; }
    bool trueValue() const { return true; }
    bool falseValue() const { return false; }

    void setVolume(qint64 volume);
    void setMuted(bool muted);
    void setDefault(bool isDefault);
    void setDeviceIndex(qint64) {}

Q_SIGNALS:
    void changed();

private:
    Kind m_kind;
    QString m_id, m_description, m_icon;
    int m_index = 0;
    qint64 m_volume = 0;
    bool m_muted = false, m_default = false;
};

// ---- models ---------------------------------------------------------------------------------

// The Linux proxy models (AppletProxyModel, DevicesProxyModel,
// PulseObjectFilterModel): text filter on the Name role plus role filters.
class FilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QVariantList filters READ filters WRITE setFilters NOTIFY filtersChanged)
    Q_PROPERTY(bool filterOutInactiveDevices MEMBER m_inactive NOTIFY filtersChanged)
    Q_PROPERTY(bool filterVirtualDevices MEMBER m_virtual NOTIFY filtersChanged)

public:
    explicit FilterModel(QObject *parent = nullptr);
    void setSourceModel(QAbstractItemModel *model) override;
    QVariantList filters() const { return m_filters; }
    void setFilters(const QVariantList &filters);
    int rowCount(const QModelIndex &parent = {}) const override { return QSortFilterProxyModel::rowCount(parent); }
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE int roleId(const QString &name) const;

Q_SIGNALS:
    void countChanged();
    void filtersChanged();

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;

private:
    QVariantList m_filters;
    bool m_inactive = false, m_virtual = false;
};

// org.kde.ksysguard.sensors SensorDataModel: one row, a column per sensor,
// values from SystemStats (sensors.h).
class SensorDataModel : public QAbstractTableModel
{
    Q_OBJECT
    Q_PROPERTY(QStringList sensors READ sensors WRITE setSensors NOTIFY sensorsChanged)
    Q_PROPERTY(bool enabled MEMBER m_enabled NOTIFY enabledChanged)
    Q_PROPERTY(bool ready READ trueValue CONSTANT)

public:
    enum AdditionalRoles {
        SensorId = Qt::UserRole + 1,
        Name,
        ShortName,
        Description,
        Unit,
        Minimum,
        Maximum,
        Type,
        Value,
        FormattedValue,
    };
    Q_ENUM(AdditionalRoles)

    explicit SensorDataModel(QObject *parent = nullptr);
    ~SensorDataModel() override;
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : 1; }
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_sensors.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QStringList sensors() const { return m_sensors; }
    void setSensors(const QStringList &sensors);
    bool trueValue() const { return true; }

Q_SIGNALS:
    void sensorsChanged();
    void enabledChanged();

private:
    QStringList m_sensors;
    bool m_enabled = true;
};

// ---- constants of Linux modules, exposed with their Linux names ----------------------------

class BluezServices : public QObject // BluezQt.Services
{
    Q_OBJECT
    Q_PROPERTY(QString ObexFileTransfer MEMBER m_ftp CONSTANT)
    Q_PROPERTY(QString ObexObjectPush MEMBER m_opp CONSTANT)
    Q_PROPERTY(QString HumanInterfaceDevice MEMBER m_hid CONSTANT)
    Q_PROPERTY(QString AdvancedAudioDistribution MEMBER m_a2dp CONSTANT)
    Q_PROPERTY(QString AudioSink MEMBER m_sink CONSTANT)
    Q_PROPERTY(QString AudioSource MEMBER m_source CONSTANT)
    Q_PROPERTY(QString Headset MEMBER m_hs CONSTANT)
    Q_PROPERTY(QString Handsfree MEMBER m_hf CONSTANT)
    Q_PROPERTY(QString Nap MEMBER m_nap CONSTANT)
    Q_PROPERTY(QString DialupNetworking MEMBER m_dun CONSTANT)

public:
    using QObject::QObject;
    static QString uuid(const char *shortId);

private:
    QString m_ftp = uuid("1106"), m_opp = uuid("1105"), m_hid = uuid("1124"), m_a2dp = uuid("110d"), m_sink = uuid("110b"),
            m_source = uuid("110a"), m_hs = uuid("1108"), m_hf = uuid("111e"), m_nap = uuid("1116"), m_dun = uuid("1103");
};

class NmConstants : public QObject // org.kde.networkmanager NetworkManager
{
    Q_OBJECT
    Q_PROPERTY(int UnknownConnectivity READ c0 CONSTANT)
    Q_PROPERTY(int NoConnectivity READ c1 CONSTANT)
    Q_PROPERTY(int Portal READ c2 CONSTANT)
    Q_PROPERTY(int Limited READ c3 CONSTANT)
    Q_PROPERTY(int Full READ c4 CONSTANT)

public:
    using QObject::QObject;
    int c0() const { return 0; }
    int c1() const { return 1; }
    int c2() const { return 2; }
    int c3() const { return 3; }
    int c4() const { return 4; }
};

class PulseConstants : public QObject // org.kde.plasma.private.volume PulseAudio
{
    Q_OBJECT
    Q_PROPERTY(qint64 NormalVolume READ normal CONSTANT)
    Q_PROPERTY(qint64 MinimalVolume READ minimal CONSTANT)
    Q_PROPERTY(qint64 MaximalVolume READ maximal CONSTANT)

public:
    using QObject::QObject;
    qint64 normal() const { return 65536; }
    qint64 minimal() const { return 0; }
    qint64 maximal() const { return 65536; } // Windows does not amplify past 100 %
};

class AudioIcon : public QObject // org.kde.plasma.private.volume AudioIcon
{
    Q_OBJECT
    Q_PROPERTY(int HIGH_UPPER_BOUND READ high CONSTANT)
    Q_PROPERTY(int VERY_HIGH_UPPER_BOUND READ veryHigh CONSTANT)

public:
    using QObject::QObject;
    int high() const { return 100; }
    int veryHigh() const { return 150; }
    Q_INVOKABLE QString forVolume(int percent, bool muted, const QString &prefix = {}) const;
};

} // namespace pw
