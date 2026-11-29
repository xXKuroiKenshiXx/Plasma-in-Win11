// objects.cpp - see objects.h
#include "objects.h"
#include "backend.h"
#include "sensors.h"

#include <QTimer>


namespace pw {

// ---- Bluetooth ------------------------------------------------------------------------------

bool BtAdapter::powered() const
{
    return Backend::instance()->bluetoothEnabled();
}

void BtAdapter::setPowered(bool on)
{
    if (on != powered())
        Backend::instance()->setBluetoothEnabled(on);
}

QVariant BtAdapter::startDiscovery()
{
    // pairing a new device is done in Windows Settings
    Backend::instance()->openSettings(QStringLiteral("bluetooth"));
    return {};
}

BtDevice::BtDevice(const QString &address, QObject *adapter, QObject *parent)
    : QObject(parent)
    , m_address(address)
    , m_adapter(adapter)
{
}

QString BtDevice::ubi() const
{
    return QStringLiteral("/org/bluez/hci0/dev_") + QString(m_address).replace(u':', u'_');
}

void BtDevice::update(const QVariantMap &row)
{
    const QString name = row.value(QStringLiteral("Name")).toString();
    const QString icon = row.value(QStringLiteral("Icon")).toString();
    const int type = row.value(QStringLiteral("Type")).toInt();
    const bool connected = row.value(QStringLiteral("Connected")).toBool();
    const QStringList uuids = row.value(QStringLiteral("Uuids")).toStringList();
    if (name == m_name && icon == m_icon && type == m_type && connected == m_connected && uuids == m_uuids)
        return;
    m_name = name;
    m_icon = icon;
    m_type = type;
    m_connected = connected;
    m_uuids = uuids;
    Q_EMIT changed();
}

QVariant BtDevice::connectToDevice()
{
    Backend::instance()->openSettings(QStringLiteral("bluetooth"));
    return {};
}

QVariant BtDevice::disconnectFromDevice()
{
    Backend::instance()->openSettings(QStringLiteral("bluetooth"));
    return {};
}

// ---- audio ----------------------------------------------------------------------------------

AudioObject::AudioObject(Kind kind, const QString &id, QObject *parent)
    : QObject(parent)
    , m_kind(kind)
    , m_id(id)
{
}

void AudioObject::update(const QVariantMap &row)
{
    const QString description = row.value(QStringLiteral("Description")).toString();
    const QString icon = row.value(QStringLiteral("IconName")).toString();
    const int index = row.value(QStringLiteral("Index")).toInt();
    const qint64 volume = row.value(QStringLiteral("Volume")).toLongLong();
    const bool muted = row.value(QStringLiteral("Muted")).toBool();
    const bool isDefault = row.value(QStringLiteral("Default")).toBool();
    if (description == m_description && icon == m_icon && index == m_index && volume == m_volume && muted == m_muted && isDefault == m_default)
        return;
    m_description = description;
    m_icon = icon;
    m_index = index;
    m_volume = volume;
    m_muted = muted;
    m_default = isDefault;
    Q_EMIT changed();
}

QVariantMap AudioObject::row() const
{
    return {{QStringLiteral("Description"), m_description}, {QStringLiteral("IconName"), m_icon},
            {QStringLiteral("Index"), m_index},             {QStringLiteral("Volume"), m_volume},
            {QStringLiteral("Muted"), m_muted},             {QStringLiteral("Default"), m_default}};
}

QVariantMap AudioObject::pulseProperties() const
{
    return {{QStringLiteral("node.nick"), m_description},
            {QStringLiteral("device.description"), m_description},
            {QStringLiteral("application.name"), m_description}};
}

void AudioObject::setVolume(qint64 volume)
{
    volume = qBound(qint64(0), volume, qint64(65536));
    if (volume == m_volume)
        return;
    m_volume = volume;
    Q_EMIT changed();
    Backend::instance()->setObjectVolume(int(m_kind), m_id, double(volume) / 65536.0);
}

void AudioObject::setMuted(bool muted)
{
    if (muted == m_muted)
        return;
    m_muted = muted;
    Q_EMIT changed();
    Backend::instance()->setObjectMuted(int(m_kind), m_id, muted);
}

void AudioObject::setDefault(bool isDefault)
{
    if (!isDefault || m_kind == Stream)
        return;
    m_default = true;
    Q_EMIT changed();
    Backend::instance()->setDefaultSink(m_id);
}

// ---- models ---------------------------------------------------------------------------------

FilterModel::FilterModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setFilterCaseSensitivity(Qt::CaseInsensitive);
    setDynamicSortFilter(true);
    auto count = [this] { Q_EMIT countChanged(); };
    connect(this, &QAbstractItemModel::rowsInserted, this, count);
    connect(this, &QAbstractItemModel::rowsRemoved, this, count);
    connect(this, &QAbstractItemModel::modelReset, this, count);
    connect(this, &QAbstractItemModel::layoutChanged, this, count);
}

void FilterModel::setSourceModel(QAbstractItemModel *model)
{
    QSortFilterProxyModel::setSourceModel(model);
    // filterRole is a bindable property: changing it inside the binding that
    // assigns sourceModel would be reported as a binding loop
    QMetaObject::invokeMethod(this, [this] {
        const int role = roleId(QStringLiteral("Name"));
        if (role >= 0 && role != filterRole())
            setFilterRole(role);
        Q_EMIT countChanged();
    }, Qt::QueuedConnection);
}

int FilterModel::roleId(const QString &name) const
{
    const QHash<int, QByteArray> names = roleNames();
    for (auto it = names.begin(); it != names.end(); ++it)
        if (it.value() == name.toUtf8())
            return it.key();
    return -1;
}

void FilterModel::setFilters(const QVariantList &filters)
{
    m_filters = filters;
    invalidateFilter();
    Q_EMIT filtersChanged();
    Q_EMIT countChanged();
}

QVariantMap FilterModel::get(int row) const
{
    QVariantMap map;
    const QHash<int, QByteArray> names = roleNames();
    for (auto it = names.begin(); it != names.end(); ++it)
        map.insert(QString::fromUtf8(it.value()), data(index(row, 0), it.key()));
    return map;
}

bool FilterModel::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    const QModelIndex idx = sourceModel()->index(row, 0, parent);
    for (const QVariant &f : m_filters) {
        const QVariantMap filter = f.toMap();
        const int role = roleId(filter.value(QStringLiteral("role")).toString());
        if (role >= 0 && idx.data(role) != filter.value(QStringLiteral("value")))
            return false;
    }
    return QSortFilterProxyModel::filterAcceptsRow(row, parent);
}

QHash<int, QByteArray> SensorDataModel::roleNames() const
{
    return {{Qt::DisplayRole, "display"}, {SensorId, "SensorId"}, {Name, "Name"}, {ShortName, "ShortName"},
            {Description, "Description"}, {Unit, "Unit"}, {Minimum, "Minimum"}, {Maximum, "Maximum"},
            {Type, "Type"}, {Value, "Value"}, {FormattedValue, "FormattedValue"}};
}

void SensorDataModel::setSensors(const QStringList &sensors)
{
    if (sensors == m_sensors)
        return;
    beginResetModel();
    m_sensors = sensors;
    endResetModel();
    Q_EMIT sensorsChanged();
    // widgets read the value in onDataChanged, as with the live daemon
    QTimer::singleShot(0, this, [this] {
        if (columnCount() > 0)
            Q_EMIT dataChanged(index(0, 0), index(0, columnCount() - 1));
    });
}

SensorDataModel::SensorDataModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    SystemStats::instance()->addUser();
    connect(SystemStats::instance(), &SystemStats::updated, this, [this] {
        if (m_enabled && columnCount() > 0)
            Q_EMIT dataChanged(index(0, 0), index(0, columnCount() - 1));
    });
}

SensorDataModel::~SensorDataModel()
{
    SystemStats::instance()->removeUser();
}

QVariant SensorDataModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.column() >= m_sensors.size())
        return {};
    const QString id = m_sensors[index.column()];
    SystemStats *stats = SystemStats::instance();
    switch (role) {
    case SensorId: return id;
    case Name:
    case ShortName:
    case Description: return stats->name(id);
    case Unit: return stats->unitSuffix(id);
    case Minimum: return 0;
    case Maximum: return id.contains(QLatin1String("Percent")) || id.endsWith(QLatin1String("usage")) ? 100 : 0;
    case FormattedValue: return stats->formatted(id);
    case Value:
    case Qt::DisplayRole: return stats->value(id);
    default: return {};
    }
}

// ---- constants ------------------------------------------------------------------------------

QString BluezServices::uuid(const char *shortId)
{
    return QStringLiteral("0000%1-0000-1000-8000-00805f9b34fb").arg(QLatin1String(shortId));
}

QString AudioIcon::forVolume(int percent, bool muted, const QString &prefix) const
{
    const QString base = prefix.isEmpty() ? QStringLiteral("audio-volume") : prefix;
    if (muted || percent <= 0)
        return base + QStringLiteral("-muted");
    if (percent <= 25)
        return base + QStringLiteral("-low");
    if (percent <= 75)
        return base + QStringLiteral("-medium");
    if (percent <= 100)
        return base + QStringLiteral("-high");
    return base + QStringLiteral("-high-warning");
}

} // namespace pw
