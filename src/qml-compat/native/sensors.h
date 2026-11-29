// sensors.h - ksystemstats sensors (org.kde.ksysguard.sensors) from Windows:
// CPU (GetSystemTimes, per core NtQuerySystemInformation, frequency from
// CallNtPowerInformation), memory and page file (GlobalMemoryStatusEx),
// network (GetIfTable2), system drive (GetDiskFreeSpaceEx) and system info.
// Sensor ids and units follow ksystemstats, so system monitor widgets work.
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariant>
#include <QVariantMap>
#include <vector>

namespace pw {

class SystemStats : public QObject
{
    Q_OBJECT

public:
    static SystemStats *instance();
    QVariant value(const QString &id) const;
    QString name(const QString &id) const;
    QString unitSuffix(const QString &id) const;
    QString formatted(const QString &id) const;
    // known sensor ids (for SensorTreeModel-style listings)
    QStringList ids() const { return m_values.keys(); }
    // keeps sampling while something watches (Sensor / SensorDataModel)
    void addUser();
    void removeUser();

Q_SIGNALS:
    void updated();

private:
    SystemStats();
    void sample();

    QTimer m_timer;
    int m_users = 0;
    QVariantMap m_values;
    // previous counters for rates
    quint64 m_idle = 0, m_kernel = 0, m_user = 0;
    std::vector<quint64> m_coreIdle, m_coreTotal;
    quint64 m_rx = 0, m_tx = 0;
    qint64 m_lastNetMs = 0;
};

// org.kde.ksysguard.sensors Sensor
class Sensor : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sensorId READ sensorId WRITE setSensorId NOTIFY sensorIdChanged)
    Q_PROPERTY(QVariant value READ value NOTIFY valueChanged)
    Q_PROPERTY(QString formattedValue READ formattedValue NOTIFY valueChanged)
    Q_PROPERTY(QString name READ name NOTIFY sensorIdChanged)
    Q_PROPERTY(QString shortName READ name NOTIFY sensorIdChanged)
    Q_PROPERTY(QString description READ name NOTIFY sensorIdChanged)
    Q_PROPERTY(qreal minimum READ minimum NOTIFY sensorIdChanged)
    Q_PROPERTY(qreal maximum READ maximum NOTIFY sensorIdChanged)
    Q_PROPERTY(int unit READ unit NOTIFY sensorIdChanged)
    Q_PROPERTY(int type READ type NOTIFY sensorIdChanged)
    Q_PROPERTY(bool enabled MEMBER m_enabled NOTIFY enabledChanged)
    Q_PROPERTY(uint updateRateLimit MEMBER m_rateLimit NOTIFY updateRateLimitChanged)
    Q_PROPERTY(QString status READ status NOTIFY valueChanged)

public:
    explicit Sensor(QObject *parent = nullptr);
    ~Sensor() override;
    QString sensorId() const { return m_id; }
    void setSensorId(const QString &id);
    QVariant value() const;
    QString formattedValue() const;
    QString name() const;
    qreal minimum() const { return 0; }
    qreal maximum() const;
    int unit() const;
    int type() const { return value().typeId(); }
    QString status() const { return value().isValid() ? QStringLiteral("Ready") : QStringLiteral("Unknown"); }

Q_SIGNALS:
    void sensorIdChanged();
    void valueChanged();
    void enabledChanged();
    void updateRateLimitChanged();

private:
    QString m_id;
    bool m_enabled = true;
    uint m_rateLimit = 0;
};

} // namespace pw
