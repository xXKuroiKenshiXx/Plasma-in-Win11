// sensors.cpp - see sensors.h
#include "sensors.h"

#include <QDateTime>
#include <QLocale>
#include <QSysInfo>

#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <powerbase.h>
#include <winternl.h>

#include <vector>

namespace {

quint64 FileTimeValue(const FILETIME &f)
{
    return (quint64(f.dwHighDateTime) << 32) | f.dwLowDateTime;
}

// declared in the DDK only; layout is stable since Windows 2000
struct ProcessorPowerInformation {
    ULONG Number, MaxMhz, CurrentMhz, MhzLimit, MaxIdleState, CurrentIdleState;
};

// ksysguard Formatter units (KSysGuard::Unit)
enum Unit { UnitNone = 0, UnitByte = 1, UnitByteRate = 8, UnitHertz = 15, UnitPercent = 21, UnitTime = 23, UnitSecond = 24 };

int UnitOf(const QString &id)
{
    if (id.endsWith(QLatin1String("Percent")) || id.endsWith(QLatin1String("/usage")) || id.endsWith(QLatin1String("/system"))
        || id.endsWith(QLatin1String("/user")))
        return UnitPercent;
    if (id.startsWith(QLatin1String("memory/")) || id.startsWith(QLatin1String("disk/")) || id.endsWith(QLatin1String("totalDownload"))
        || id.endsWith(QLatin1String("totalUpload")))
        return UnitByte;
    if (id.startsWith(QLatin1String("network/")))
        return UnitByteRate;
    if (id.endsWith(QLatin1String("requency")))
        return UnitHertz;
    if (id == QLatin1String("os/system/uptime"))
        return UnitSecond;
    return UnitNone;
}

} // namespace

namespace pw {

SystemStats *SystemStats::instance()
{
    static SystemStats *stats = new SystemStats;
    return stats;
}

SystemStats::SystemStats()
{
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &SystemStats::sample);
    sample();
}

void SystemStats::addUser()
{
    if (m_users++ == 0) {
        sample();
        m_timer.start();
    }
}

void SystemStats::removeUser()
{
    if (--m_users <= 0) {
        m_users = 0;
        m_timer.stop();
    }
}

void SystemStats::sample()
{
    QVariantMap v;

    // ---- CPU ----
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const int cores = int(si.dwNumberOfProcessors);
    v[QStringLiteral("cpu/all/coreCount")] = cores;
    v[QStringLiteral("cpu/all/cpuCount")] = 1;
    v[QStringLiteral("cpu/all/name")] = QStringLiteral("CPU");
    FILETIME fi, fk, fu;
    if (GetSystemTimes(&fi, &fk, &fu)) {
        const quint64 idle = FileTimeValue(fi), kernel = FileTimeValue(fk), user = FileTimeValue(fu);
        const quint64 dIdle = idle - m_idle, dKernel = kernel - m_kernel, dUser = user - m_user;
        const quint64 total = dKernel + dUser; // kernel time includes idle time
        if (m_kernel && total) {
            v[QStringLiteral("cpu/all/usage")] = 100.0 * double(total - dIdle) / double(total);
            v[QStringLiteral("cpu/all/system")] = 100.0 * double(dKernel - dIdle) / double(total);
            v[QStringLiteral("cpu/all/user")] = 100.0 * double(dUser) / double(total);
        } else {
            v[QStringLiteral("cpu/all/usage")] = 0.0;
        }
        m_idle = idle;
        m_kernel = kernel;
        m_user = user;
    }
    // per core: SystemProcessorPerformanceInformation
    std::vector<SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION> perf(static_cast<size_t>(cores));
    ULONG got = 0;
    if (NT_SUCCESS(NtQuerySystemInformation(SystemProcessorPerformanceInformation, perf.data(),
                                            ULONG(perf.size() * sizeof(perf[0])), &got))) {
        m_coreIdle.resize(perf.size());
        m_coreTotal.resize(perf.size());
        for (size_t i = 0; i < perf.size(); ++i) {
            const quint64 idle = quint64(perf[i].IdleTime.QuadPart);
            const quint64 total = quint64(perf[i].KernelTime.QuadPart + perf[i].UserTime.QuadPart);
            const quint64 dt = total - m_coreTotal[i], di = idle - m_coreIdle[i];
            v[QStringLiteral("cpu/cpu%1/usage").arg(i)] = (m_coreTotal[i] && dt) ? 100.0 * double(dt - di) / double(dt) : 0.0;
            v[QStringLiteral("cpu/cpu%1/name").arg(i)] = QStringLiteral("Core %1").arg(i + 1);
            m_coreIdle[i] = idle;
            m_coreTotal[i] = total;
        }
    }
    std::vector<ProcessorPowerInformation> power(static_cast<size_t>(cores));
    if (CallNtPowerInformation(ProcessorInformation, nullptr, 0, power.data(), ULONG(power.size() * sizeof(power[0]))) == 0) {
        double sum = 0, mx = 0;
        for (size_t i = 0; i < power.size(); ++i) {
            v[QStringLiteral("cpu/cpu%1/frequency").arg(i)] = double(power[i].CurrentMhz);
            sum += power[i].CurrentMhz;
            mx = qMax(mx, double(power[i].MaxMhz));
        }
        v[QStringLiteral("cpu/all/averageFrequency")] = sum / double(qMax<size_t>(1, power.size()));
        v[QStringLiteral("cpu/all/maximumFrequency")] = mx;
    }

    // ---- memory ----
    MEMORYSTATUSEX mem{sizeof(mem)};
    if (GlobalMemoryStatusEx(&mem)) {
        const double total = double(mem.ullTotalPhys), free = double(mem.ullAvailPhys);
        v[QStringLiteral("memory/physical/total")] = total;
        v[QStringLiteral("memory/physical/free")] = free;
        v[QStringLiteral("memory/physical/available")] = free;
        v[QStringLiteral("memory/physical/used")] = total - free;
        v[QStringLiteral("memory/physical/application")] = total - free;
        v[QStringLiteral("memory/physical/usedPercent")] = total ? 100.0 * (total - free) / total : 0.0;
        v[QStringLiteral("memory/physical/freePercent")] = total ? 100.0 * free / total : 0.0;
        v[QStringLiteral("memory/physical/applicationPercent")] = total ? 100.0 * (total - free) / total : 0.0;
        // the page file beyond physical memory
        const double swapTotal = qMax(0.0, double(mem.ullTotalPageFile) - total);
        const double swapFree = qMin(swapTotal, qMax(0.0, double(mem.ullAvailPageFile) - free));
        v[QStringLiteral("memory/swap/total")] = swapTotal;
        v[QStringLiteral("memory/swap/free")] = swapFree;
        v[QStringLiteral("memory/swap/used")] = swapTotal - swapFree;
        v[QStringLiteral("memory/swap/usedPercent")] = swapTotal ? 100.0 * (swapTotal - swapFree) / swapTotal : 0.0;
    }

    // ---- network: physical adapters that are up ----
    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) == NO_ERROR) {
        quint64 rx = 0, tx = 0;
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const MIB_IF_ROW2 &row = table->Table[i];
            if (!row.InterfaceAndOperStatusFlags.HardwareInterface || row.OperStatus != IfOperStatusUp)
                continue;
            rx += row.InOctets;
            tx += row.OutOctets;
        }
        FreeMibTable(table);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const double seconds = m_lastNetMs ? double(now - m_lastNetMs) / 1000.0 : 0;
        v[QStringLiteral("network/all/download")] = (seconds > 0 && rx >= m_rx) ? double(rx - m_rx) / seconds : 0.0;
        v[QStringLiteral("network/all/upload")] = (seconds > 0 && tx >= m_tx) ? double(tx - m_tx) / seconds : 0.0;
        v[QStringLiteral("network/all/downloadBits")] = v[QStringLiteral("network/all/download")].toDouble() * 8;
        v[QStringLiteral("network/all/uploadBits")] = v[QStringLiteral("network/all/upload")].toDouble() * 8;
        v[QStringLiteral("network/all/totalDownload")] = double(rx);
        v[QStringLiteral("network/all/totalUpload")] = double(tx);
        m_rx = rx;
        m_tx = tx;
        m_lastNetMs = now;
    }

    // ---- system drive ----
    wchar_t windir[MAX_PATH];
    GetWindowsDirectoryW(windir, MAX_PATH);
    const std::wstring root = std::wstring(windir).substr(0, 3);
    ULARGE_INTEGER freeBytes, totalBytes, totalFree;
    if (GetDiskFreeSpaceExW(root.c_str(), &freeBytes, &totalBytes, &totalFree)) {
        const double total = double(totalBytes.QuadPart), free = double(freeBytes.QuadPart);
        v[QStringLiteral("disk/all/total")] = total;
        v[QStringLiteral("disk/all/free")] = free;
        v[QStringLiteral("disk/all/used")] = total - free;
        v[QStringLiteral("disk/all/usedPercent")] = total ? 100.0 * (total - free) / total : 0.0;
        v[QStringLiteral("disk/all/freePercent")] = total ? 100.0 * free / total : 0.0;
    }

    // ---- system ----
    v[QStringLiteral("os/system/uptime")] = double(GetTickCount64() / 1000);
    v[QStringLiteral("os/system/name")] = QStringLiteral("Windows");
    v[QStringLiteral("os/system/prettyName")] = QSysInfo::prettyProductName();
    v[QStringLiteral("os/system/version")] = QSysInfo::productVersion();
    v[QStringLiteral("os/system/hostname")] = QSysInfo::machineHostName();
    v[QStringLiteral("os/kernel/name")] = QStringLiteral("Windows NT");
    v[QStringLiteral("os/kernel/version")] = QSysInfo::kernelVersion();
    v[QStringLiteral("os/kernel/prettyName")] = QStringLiteral("Windows NT ") + QSysInfo::kernelVersion();
#define PW_STR2(x) #x
#define PW_STR(x) PW_STR2(x)
    v[QStringLiteral("os/plasma/plasmaVersion")] = QStringLiteral(PW_STR(PW_PLASMA_VERSION));

    m_values = v;
    Q_EMIT updated();
}

QVariant SystemStats::value(const QString &id) const
{
    return m_values.value(id);
}

QString SystemStats::name(const QString &id) const
{
    static const QHash<QString, QString> names = {
        {QStringLiteral("cpu/all/usage"), QStringLiteral("Total Usage")},
        {QStringLiteral("memory/physical/used"), QStringLiteral("Used Physical Memory")},
        {QStringLiteral("memory/physical/total"), QStringLiteral("Total Physical Memory")},
        {QStringLiteral("network/all/download"), QStringLiteral("Download Rate")},
        {QStringLiteral("network/all/upload"), QStringLiteral("Upload Rate")},
    };
    return names.value(id, id.section(u'/', -1));
}

QString SystemStats::formatted(const QString &id) const
{
    const QVariant v = value(id);
    if (!v.isValid())
        return QString();
    const QLocale locale;
    switch (UnitOf(id)) {
    case UnitPercent: return QStringLiteral("%1%").arg(qRound(v.toDouble()));
    case UnitByte: return locale.formattedDataSize(qint64(v.toDouble()));
    case UnitByteRate: return locale.formattedDataSize(qint64(v.toDouble())) + QStringLiteral("/s");
    case UnitHertz: return QStringLiteral("%1 GHz").arg(v.toDouble() / 1000.0, 0, 'f', 2);
    case UnitSecond: {
        const qint64 s = qint64(v.toDouble());
        return QStringLiteral("%1:%2:%3").arg(s / 3600).arg((s / 60) % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
    }
    default: return v.toString();
    }
}

QString SystemStats::unitSuffix(const QString &id) const
{
    return UnitOf(id) == UnitPercent ? QStringLiteral("%") : QString();
}

Sensor::Sensor(QObject *parent)
    : QObject(parent)
{
    SystemStats::instance()->addUser();
    connect(SystemStats::instance(), &SystemStats::updated, this, [this] {
        if (m_enabled)
            Q_EMIT valueChanged();
    });
}

Sensor::~Sensor()
{
    SystemStats::instance()->removeUser();
}

void Sensor::setSensorId(const QString &id)
{
    if (id == m_id)
        return;
    m_id = id;
    Q_EMIT sensorIdChanged();
    Q_EMIT valueChanged();
}

QVariant Sensor::value() const
{
    return SystemStats::instance()->value(m_id);
}

QString Sensor::formattedValue() const
{
    return SystemStats::instance()->formatted(m_id);
}

QString Sensor::name() const
{
    return SystemStats::instance()->name(m_id);
}

qreal Sensor::maximum() const
{
    if (UnitOf(m_id) == UnitPercent)
        return 100;
    if (m_id.startsWith(QLatin1String("memory/physical/")))
        return SystemStats::instance()->value(QStringLiteral("memory/physical/total")).toDouble();
    if (m_id.startsWith(QLatin1String("memory/swap/")))
        return SystemStats::instance()->value(QStringLiteral("memory/swap/total")).toDouble();
    if (m_id.startsWith(QLatin1String("disk/all/")))
        return SystemStats::instance()->value(QStringLiteral("disk/all/total")).toDouble();
    return 0;
}

int Sensor::unit() const
{
    return UnitOf(m_id);
}

} // namespace pw
