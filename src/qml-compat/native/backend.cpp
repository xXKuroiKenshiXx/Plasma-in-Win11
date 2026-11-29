// backend.cpp - see backend.h
#include "backend.h"
#include "objects.h"

#include <QHash>
#include <QSet>
#include <QMetaObject>
#include <QPointer>

// Windows
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <wlanapi.h>
#include <netlistmgr.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
#include <physicalmonitorenumerationapi.h>
#include <highlevelmonitorconfigurationapi.h>
#include <wbemidl.h>
#include <powrprof.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>
#include <shellapi.h>
#include <wrl/client.h>

// WinRT (C++/WinRT headers ship with the Windows SDK)
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Radios.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Devices.Bluetooth.h>

#include <algorithm>
#include <chrono>
#include <map>

using Microsoft::WRL::ComPtr;
namespace wr = winrt::Windows::Devices::Radios;
namespace wbt = winrt::Windows::Devices::Bluetooth;
namespace wde = winrt::Windows::Devices::Enumeration;

namespace {

// Selects the default audio endpoint. Not in the SDK headers; this is the
// interface the Windows sound control panel itself uses and that every
// "switch audio device" tool declares (stable since Windows 7).
MIDL_INTERFACE("f8679f50-850a-41cf-9c72-430f290290c8")
IPolicyConfig : public IUnknown
{
public:
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, WAVEFORMATEX **) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX **) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, WAVEFORMATEX *, WAVEFORMATEX *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, const PROPERTYKEY &, PROPVARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, const PROPERTYKEY &, PROPVARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR, ERole) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) = 0;
};
const CLSID CLSID_PolicyConfigClient = {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};

QString FromSsid(const DOT11_SSID &ssid)
{
    return QString::fromUtf8(reinterpret_cast<const char *>(ssid.ucSSID), int(ssid.uSSIDLength));
}

QString XmlEscape(QString s)
{
    return s.replace(u'&', QLatin1String("&amp;")).replace(u'<', QLatin1String("&lt;")).replace(u'>', QLatin1String("&gt;"))
        .replace(u'"', QLatin1String("&quot;")).replace(u'\'', QLatin1String("&apos;"));
}

// NetworkManager security type numbers (plasma-nm Enums.SecurityType)
int SecurityType(DOT11_AUTH_ALGORITHM auth, bool secured)
{
    switch (auth) {
    case DOT11_AUTH_ALGO_80211_OPEN: return secured ? 1 : 0;  // NoneSecurity / StaticWep
    case DOT11_AUTH_ALGO_80211_SHARED_KEY: return 1;          // StaticWep
    case DOT11_AUTH_ALGO_WPA_PSK: return 4;                   // WpaPsk
    case DOT11_AUTH_ALGO_WPA: return 5;                       // WpaEap
    case DOT11_AUTH_ALGO_RSNA_PSK: return 6;                  // Wpa2Psk
    case DOT11_AUTH_ALGO_RSNA: return 7;                      // Wpa2Eap
    default: return secured ? 8 : 0;                          // SAE (WPA3) and newer
    }
}

QString WifiIcon(int signal, bool secured)
{
    const int level = signal >= 80 ? 100 : signal >= 55 ? 75 : signal >= 30 ? 50 : signal >= 5 ? 25 : 0;
    return QStringLiteral("network-wireless-%1%2").arg(level).arg(secured ? QStringLiteral("-locked") : QString());
}

QString BtAddress(uint64_t a)
{
    return QStringLiteral("%1:%2:%3:%4:%5:%6")
        .arg((a >> 40) & 0xff, 2, 16, QLatin1Char('0')).arg((a >> 32) & 0xff, 2, 16, QLatin1Char('0'))
        .arg((a >> 24) & 0xff, 2, 16, QLatin1Char('0')).arg((a >> 16) & 0xff, 2, 16, QLatin1Char('0'))
        .arg((a >> 8) & 0xff, 2, 16, QLatin1Char('0')).arg(a & 0xff, 2, 16, QLatin1Char('0')).toUpper();
}

// BluezQt::Device::Type and its freedesktop icon from the Bluetooth class of device
void BtKind(uint32_t major, uint32_t minor, int &type, QString &icon)
{
    // numbering of the Device.Type enum in src/qml-compat/org/kde/bluezqt/Device.qml:
    // Phone 0, Modem 1, Computer 2, Network 3, Headset 4, Headphones 5, AudioVideo 6, Keyboard 7,
    // Mouse 8, Joypad 9, Tablet 10, Peripheral 11, Camera 12, Printer 13, Imaging 14, Wearable 15,
    // Toy 16, Health 17, Uncategorized 18, OtherAudio 19
    switch (major) {
    case 1: type = 2; icon = QStringLiteral("computer"); return;
    case 2: type = 0; icon = QStringLiteral("phone"); return;
    case 3: type = 3; icon = QStringLiteral("network-workgroup"); return;
    case 4:
        if (minor == 1 || minor == 2) { type = 4; icon = QStringLiteral("audio-headset"); return; }
        if (minor == 6) { type = 5; icon = QStringLiteral("audio-headphones"); return; }
        type = 19; icon = QStringLiteral("audio-speakers"); return;
    case 5: {
        const uint32_t kind = (minor >> 4) & 0x3;
        if (kind == 1) { type = 7; icon = QStringLiteral("input-keyboard"); return; }
        if (kind == 2) { type = 8; icon = QStringLiteral("input-mouse"); return; }
        if ((minor & 0xf) == 1 || (minor & 0xf) == 2) { type = 9; icon = QStringLiteral("input-gaming"); return; }
        if ((minor & 0xf) == 5) { type = 10; icon = QStringLiteral("input-tablet"); return; }
        type = 11; icon = QStringLiteral("input-keyboard"); return;
    }
    case 6: type = 12; icon = QStringLiteral("camera-photo"); return;
    case 7: type = 15; icon = QStringLiteral("smartwatch"); return;
    case 8: type = 16; icon = QStringLiteral("toy"); return;
    case 9: type = 17; icon = QStringLiteral("health"); return;
    default: type = 18; icon = QStringLiteral("preferences-system-bluetooth"); return;
    }
}

template<typename F>
void OnGui(QObject *target, F &&f)
{
    QMetaObject::invokeMethod(target, std::forward<F>(f), Qt::QueuedConnection);
}

} // namespace

namespace pw {

Backend *Backend::instance()
{
    static Backend *backend = new Backend; // lives as long as the process
    return backend;
}

Backend::Backend()
    : m_networks(new VariantListModel(
          {QStringLiteral("ItemUniqueName"), QStringLiteral("Name"), QStringLiteral("Ssid"), QStringLiteral("Signal"),
           QStringLiteral("SecurityType"), QStringLiteral("SecurityTypeString"), QStringLiteral("ConnectionState"),
           QStringLiteral("Type"), QStringLiteral("ConnectionPath"), QStringLiteral("DevicePath"), QStringLiteral("SpecificPath"),
           QStringLiteral("Uuid"), QStringLiteral("Uni"), QStringLiteral("ConnectionIcon"), QStringLiteral("Section"),
           QStringLiteral("Duplicate"), QStringLiteral("DeviceName"), QStringLiteral("ConnectionDetails"),
           QStringLiteral("LastUsed"), QStringLiteral("RxBytes"), QStringLiteral("TxBytes"), QStringLiteral("VpnState"),
           QStringLiteral("VpnType"), QStringLiteral("Slave"), QStringLiteral("DelayModelUpdates"), QStringLiteral("ItemType"),
           QStringLiteral("DeviceState"), QStringLiteral("TimeStamp"), QStringLiteral("SavedConnection")},
          QStringLiteral("ItemUniqueName"), this))
    , m_btDevices(new VariantListModel( // roles a bluedevil-style delegate reads
          {QStringLiteral("Name"), QStringLiteral("FriendlyName"), QStringLiteral("Address"), QStringLiteral("Ubi"),
           QStringLiteral("Icon"), QStringLiteral("Type"), QStringLiteral("Class"), QStringLiteral("Connected"),
           QStringLiteral("Paired"), QStringLiteral("Trusted"), QStringLiteral("Blocked"), QStringLiteral("Battery"),
           QStringLiteral("AdapterName"), QStringLiteral("LowEnergy"), QStringLiteral("DeviceFullName"),
           QStringLiteral("RemoteName"), QStringLiteral("Connecting"), QStringLiteral("ConnectionFailed"),
           QStringLiteral("Uuids"), QStringLiteral("MediaPlayer"), QStringLiteral("Device"), QStringLiteral("Adapter"),
           QStringLiteral("Section")},
          QStringLiteral("Address"), this))
    , m_displays(new VariantListModel({QStringLiteral("displayName"), QStringLiteral("label"), QStringLiteral("brightness"),
                                       QStringLiteral("maxBrightness"), QStringLiteral("isInternal")},
                                      QStringLiteral("displayName"), this))
    , m_adapter(new BtAdapter(this))
{
    const QStringList audioRoles = {QStringLiteral("Name"), QStringLiteral("Description"), QStringLiteral("Index"),
                                    QStringLiteral("Default"), QStringLiteral("Volume"), QStringLiteral("Muted"),
                                    QStringLiteral("IconName"), QStringLiteral("PulseObject"), QStringLiteral("HasVolume"),
                                    QStringLiteral("VolumeWritable"), QStringLiteral("Corked"), QStringLiteral("VirtualStream"),
                                    QStringLiteral("VirtualDevice"), QStringLiteral("Ports"), QStringLiteral("ActivePortIndex"),
                                    QStringLiteral("Client"), QStringLiteral("DeviceIndex"), QStringLiteral("Properties")};
    m_sinks = new VariantListModel(audioRoles, QStringLiteral("Name"), this);
    m_sources = new VariantListModel(audioRoles, QStringLiteral("Name"), this);
    m_streams = new VariantListModel(audioRoles, QStringLiteral("Name"), this);
    connect(m_sinks, &VariantListModel::edited, this, [this](int r, const QString &role, const QVariant &v) { onRowEdited(0, r, role, v); });
    connect(m_sources, &VariantListModel::edited, this, [this](int r, const QString &role, const QVariant &v) { onRowEdited(1, r, role, v); });
    connect(m_streams, &VariantListModel::edited, this, [this](int r, const QString &role, const QVariant &v) { onRowEdited(2, r, role, v); });
    connect(this, &Backend::bluetoothChanged, static_cast<BtAdapter *>(m_adapter), &BtAdapter::poweredChanged);
    m_worker = std::thread([this] { workerLoop(); });
}

Backend::~Backend()
{
    {
        std::lock_guard<std::mutex> g(m_lock);
        m_quit = true;
    }
    m_wake.notify_all();
    if (m_worker.joinable())
        m_worker.join();
}

void Backend::post(std::function<void()> job)
{
    {
        std::lock_guard<std::mutex> g(m_lock);
        m_jobs.push_back(std::move(job));
    }
    m_wake.notify_all();
}

void Backend::workerLoop()
{
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    try {
        wr::Radio::RequestAccessAsync().get();
    } catch (...) {
    }
    int cycle = 0;
    for (;;) {
        pollRadios();
        pollNetwork();
        pollAudio();
        pollBattery();
        if (cycle % 2 == 0)
            pollBluetooth();
        if (cycle % 5 == 0) {
            pollBrightness();
            pollPower();
        }
        ++cycle;

        std::unique_lock<std::mutex> g(m_lock);
        m_wake.wait_for(g, std::chrono::seconds(3), [this] { return m_quit || !m_jobs.empty(); });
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

// ---- network ------------------------------------------------------------------------------

void Backend::pollNetwork()
{
    QVariantList rows;
    QString connected;
    int connectedSignal = 0;
    bool wifi = false;

    HANDLE h = nullptr;
    DWORD version = 0;
    if (WlanOpenHandle(2, nullptr, &version, &h) == ERROR_SUCCESS) {
        PWLAN_INTERFACE_INFO_LIST ifs = nullptr;
        if (WlanEnumInterfaces(h, nullptr, &ifs) == ERROR_SUCCESS && ifs->dwNumberOfItems > 0) {
            wifi = true;
            const GUID guid = ifs->InterfaceInfo[0].InterfaceGuid;
            PWLAN_AVAILABLE_NETWORK_LIST list = nullptr;
            if (WlanGetAvailableNetworkList(h, &guid, 0, nullptr, &list) == ERROR_SUCCESS) {
                std::map<QString, QVariantMap> best; // one row per SSID: the strongest entry
                for (DWORD i = 0; i < list->dwNumberOfItems; ++i) {
                    const WLAN_AVAILABLE_NETWORK &n = list->Network[i];
                    const QString ssid = FromSsid(n.dot11Ssid);
                    if (ssid.isEmpty())
                        continue;
                    const bool isConnected = n.dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED;
                    const bool saved = n.dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE;
                    const int signal = int(n.wlanSignalQuality);
                    auto it = best.find(ssid);
                    if (it != best.end() && !isConnected && it->second.value(QStringLiteral("Signal")).toInt() >= signal)
                        continue;
                    const int security = SecurityType(n.dot11DefaultAuthAlgorithm, n.bSecurityEnabled);
                    if (isConnected) {
                        connected = ssid;
                        connectedSignal = signal;
                    }
                    QVariantMap row{
                        {QStringLiteral("ItemUniqueName"), ssid},
                        {QStringLiteral("Name"), ssid},
                        {QStringLiteral("Ssid"), ssid},
                        {QStringLiteral("Signal"), signal},
                        {QStringLiteral("SecurityType"), security},
                        {QStringLiteral("SecurityTypeString"), security == 0 ? QStringLiteral("Insecure") : security == 8 ? QStringLiteral("WPA3 Personal") : security >= 6 ? QStringLiteral("WPA2 Personal") : QStringLiteral("WPA")},
                        {QStringLiteral("ConnectionState"), isConnected ? 2 : 4}, // Activated / Deactivated
                        {QStringLiteral("Type"), 14},                              // Wireless
                        {QStringLiteral("ConnectionPath"), saved ? ssid : QString()},
                        {QStringLiteral("DevicePath"), QStringLiteral("wlan")},
                        {QStringLiteral("SpecificPath"), ssid},
                        {QStringLiteral("Uuid"), saved ? ssid : QString()},
                        {QStringLiteral("Uni"), ssid},
                        {QStringLiteral("ConnectionIcon"), WifiIcon(signal, n.bSecurityEnabled)},
                        {QStringLiteral("Section"), isConnected ? QStringLiteral("Connected") : QStringLiteral("Available")},
                        {QStringLiteral("Duplicate"), false},
                        {QStringLiteral("DeviceName"), QStringLiteral("Wi-Fi")},
                        {QStringLiteral("ConnectionDetails"), QStringList()},
                        {QStringLiteral("LastUsed"), QString()},
                        {QStringLiteral("RxBytes"), 0},
                        {QStringLiteral("TxBytes"), 0},
                        {QStringLiteral("VpnState"), 0},
                        {QStringLiteral("VpnType"), QString()},
                        {QStringLiteral("Slave"), false},
                        {QStringLiteral("DelayModelUpdates"), false},
                        {QStringLiteral("ItemType"), saved ? 1 : 2},
                        {QStringLiteral("DeviceState"), isConnected ? 100 : 30},
                        {QStringLiteral("TimeStamp"), 0},
                        {QStringLiteral("SavedConnection"), saved},
                    };
                    best[ssid] = row;
                }
                WlanFreeMemory(list);
                std::vector<QVariantMap> sorted;
                for (auto &kv : best)
                    sorted.push_back(kv.second);
                std::sort(sorted.begin(), sorted.end(), [](const QVariantMap &a, const QVariantMap &b) {
                    const bool ca = a.value(QStringLiteral("ConnectionState")).toInt() == 2;
                    const bool cb = b.value(QStringLiteral("ConnectionState")).toInt() == 2;
                    if (ca != cb)
                        return ca;
                    return a.value(QStringLiteral("Signal")).toInt() > b.value(QStringLiteral("Signal")).toInt();
                });
                for (const QVariantMap &r : sorted)
                    rows.append(r);
            }
        }
        if (ifs)
            WlanFreeMemory(ifs);
        WlanCloseHandle(h, nullptr);
    }

    // wired: an Ethernet adapter that is up
    bool wired = false;
    ULONG size = 16 * 1024;
    std::vector<unsigned char> buffer(size);
    if (GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr,
                             reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data()), &size) == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(size);
        GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr,
                             reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data()), &size);
    }
    for (auto *a = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data()); a; a = a->Next) {
        if (a->IfType == IF_TYPE_ETHERNET_CSMACD && a->OperStatus == IfOperStatusUp && a->FirstGatewayAddress)
            wired = true;
    }

    bool internet = false;
    ComPtr<INetworkListManager> nlm;
    if (SUCCEEDED(CoCreateInstance(CLSID_NetworkListManager, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&nlm)))) {
        NLM_CONNECTIVITY c = NLM_CONNECTIVITY_DISCONNECTED;
        if (SUCCEEDED(nlm->GetConnectivity(&c)))
            internet = c & (NLM_CONNECTIVITY_IPV4_INTERNET | NLM_CONNECTIVITY_IPV6_INTERNET);
    }

    QPointer<Backend> self(this);
    OnGui(this, [self, rows, connected, connectedSignal, wifi, wired, internet] {
        if (!self)
            return;
        self->m_networks->setRows(rows);
        const bool changed = self->m_connectedSsid != connected || self->m_connectedSignal != connectedSignal
            || self->m_wifiAvailable != wifi || self->m_wired != wired || self->m_internet != internet || self->m_scanning;
        self->m_connectedSsid = connected;
        self->m_connectedSignal = connectedSignal;
        self->m_wifiAvailable = wifi;
        self->m_wired = wired;
        self->m_internet = internet;
        self->m_scanning = false;
        if (changed)
            Q_EMIT self->networkChanged();
    });
}

void Backend::pollRadios()
{
    bool wifiOn = false, btOn = false, btPresent = false, any = false, allOff = true;
    try {
        for (const wr::Radio &radio : wr::Radio::GetRadiosAsync().get()) {
            any = true;
            const bool on = radio.State() == wr::RadioState::On;
            allOff = allOff && !on;
            if (radio.Kind() == wr::RadioKind::WiFi)
                wifiOn = wifiOn || on;
            if (radio.Kind() == wr::RadioKind::Bluetooth) {
                btPresent = true;
                btOn = btOn || on;
            }
        }
    } catch (...) {
    }
    const bool airplane = any && allOff;
    QPointer<Backend> self(this);
    OnGui(this, [self, wifiOn, btOn, btPresent, airplane] {
        if (!self)
            return;
        if (self->m_wifiEnabled != wifiOn || self->m_airplane != airplane) {
            self->m_wifiEnabled = wifiOn;
            self->m_airplane = airplane;
            Q_EMIT self->networkChanged();
        }
        if (self->m_btEnabled != btOn || self->m_btAvailable != btPresent) {
            self->m_btEnabled = btOn;
            self->m_btAvailable = btPresent;
            Q_EMIT self->bluetoothChanged();
        }
    });
}

void Backend::refresh()
{
    post([] {}); // wakes the worker, which polls everything
}

void Backend::scan()
{
    m_scanning = true;
    Q_EMIT networkChanged();
    post([] {
        HANDLE h = nullptr;
        DWORD version = 0;
        if (WlanOpenHandle(2, nullptr, &version, &h) != ERROR_SUCCESS)
            return;
        PWLAN_INTERFACE_INFO_LIST ifs = nullptr;
        if (WlanEnumInterfaces(h, nullptr, &ifs) == ERROR_SUCCESS) {
            for (DWORD i = 0; i < ifs->dwNumberOfItems; ++i)
                WlanScan(h, &ifs->InterfaceInfo[i].InterfaceGuid, nullptr, nullptr, nullptr);
            WlanFreeMemory(ifs);
        }
        WlanCloseHandle(h, nullptr);
        Sleep(3000); // results arrive within ~4 s
    });
}

void Backend::connectWifi(const QString &ssid, const QString &password)
{
    QPointer<Backend> self(this);
    post([self, ssid, password] {
        HANDLE h = nullptr;
        DWORD version = 0;
        if (WlanOpenHandle(2, nullptr, &version, &h) != ERROR_SUCCESS)
            return;
        QString error;
        PWLAN_INTERFACE_INFO_LIST ifs = nullptr;
        if (WlanEnumInterfaces(h, nullptr, &ifs) == ERROR_SUCCESS && ifs->dwNumberOfItems > 0) {
            const GUID guid = ifs->InterfaceInfo[0].InterfaceGuid;
            // find the network: its saved profile name and security
            QString profile;
            DOT11_AUTH_ALGORITHM auth = DOT11_AUTH_ALGO_80211_OPEN;
            bool secured = false;
            PWLAN_AVAILABLE_NETWORK_LIST list = nullptr;
            if (WlanGetAvailableNetworkList(h, &guid, 0, nullptr, &list) == ERROR_SUCCESS) {
                for (DWORD i = 0; i < list->dwNumberOfItems; ++i) {
                    const WLAN_AVAILABLE_NETWORK &n = list->Network[i];
                    if (FromSsid(n.dot11Ssid) != ssid)
                        continue;
                    auth = n.dot11DefaultAuthAlgorithm;
                    secured = n.bSecurityEnabled;
                    if (n.dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)
                        profile = QString::fromWCharArray(n.strProfileName);
                }
                WlanFreeMemory(list);
            }
            if (profile.isEmpty() || !password.isEmpty()) {
                // a new Windows Wi-Fi profile, as the Windows network flyout creates
                const QString name = XmlEscape(ssid);
                QString security;
                if (!secured) {
                    security = QStringLiteral("<authEncryption><authentication>open</authentication><encryption>none</encryption><useOneX>false</useOneX></authEncryption>");
                } else {
                    const QString method = auth == DOT11_AUTH_ALGO_WPA_PSK ? QStringLiteral("WPAPSK")
                        : (auth == DOT11_AUTH_ALGO_RSNA_PSK ? QStringLiteral("WPA2PSK") : QStringLiteral("WPA3SAE"));
                    security = QStringLiteral("<authEncryption><authentication>%1</authentication><encryption>AES</encryption><useOneX>false</useOneX></authEncryption>"
                                              "<sharedKey><keyType>passPhrase</keyType><protected>false</protected><keyMaterial>%2</keyMaterial></sharedKey>")
                                   .arg(method, XmlEscape(password));
                }
                const QString xml = QStringLiteral("<?xml version=\"1.0\"?><WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\">"
                                                   "<name>%1</name><SSIDConfig><SSID><name>%1</name></SSID></SSIDConfig><connectionType>ESS</connectionType>"
                                                   "<connectionMode>auto</connectionMode><MSM><security>%2</security></MSM></WLANProfile>")
                                        .arg(name, security);
                DWORD reason = 0;
                const DWORD rc = WlanSetProfile(h, &guid, 0, reinterpret_cast<LPCWSTR>(xml.utf16()), nullptr, TRUE, nullptr, &reason);
                if (rc == ERROR_SUCCESS) {
                    profile = ssid;
                } else {
                    wchar_t text[256] = {};
                    WlanReasonCodeToString(reason, 256, text, nullptr);
                    error = QString::fromWCharArray(text);
                }
            }
            if (error.isEmpty()) {
                const std::wstring p = profile.toStdWString();
                WLAN_CONNECTION_PARAMETERS params{};
                params.wlanConnectionMode = wlan_connection_mode_profile;
                params.strProfile = p.c_str();
                params.dot11BssType = dot11_BSS_type_any;
                if (WlanConnect(h, &guid, &params, nullptr) != ERROR_SUCCESS)
                    error = QStringLiteral("Windows could not connect to %1").arg(ssid);
            }
        }
        if (ifs)
            WlanFreeMemory(ifs);
        WlanCloseHandle(h, nullptr);
        if (!error.isEmpty() && self)
            OnGui(self.data(), [self, ssid, error] {
                if (self)
                    Q_EMIT self->connectionFailed(ssid, error);
            });
        Sleep(1500);
    });
}

void Backend::disconnectWifi()
{
    post([] {
        HANDLE h = nullptr;
        DWORD version = 0;
        if (WlanOpenHandle(2, nullptr, &version, &h) != ERROR_SUCCESS)
            return;
        PWLAN_INTERFACE_INFO_LIST ifs = nullptr;
        if (WlanEnumInterfaces(h, nullptr, &ifs) == ERROR_SUCCESS) {
            for (DWORD i = 0; i < ifs->dwNumberOfItems; ++i)
                WlanDisconnect(h, &ifs->InterfaceInfo[i].InterfaceGuid, nullptr);
            WlanFreeMemory(ifs);
        }
        WlanCloseHandle(h, nullptr);
        Sleep(800);
    });
}

void Backend::forgetWifi(const QString &ssid)
{
    post([ssid] {
        HANDLE h = nullptr;
        DWORD version = 0;
        if (WlanOpenHandle(2, nullptr, &version, &h) != ERROR_SUCCESS)
            return;
        PWLAN_INTERFACE_INFO_LIST ifs = nullptr;
        if (WlanEnumInterfaces(h, nullptr, &ifs) == ERROR_SUCCESS) {
            const std::wstring name = ssid.toStdWString();
            for (DWORD i = 0; i < ifs->dwNumberOfItems; ++i)
                WlanDeleteProfile(h, &ifs->InterfaceInfo[i].InterfaceGuid, name.c_str(), nullptr);
            WlanFreeMemory(ifs);
        }
        WlanCloseHandle(h, nullptr);
    });
}

static void SetRadios(bool wifi, bool bt, bool on)
{
    try {
        for (const wr::Radio &radio : wr::Radio::GetRadiosAsync().get()) {
            if ((wifi && radio.Kind() == wr::RadioKind::WiFi) || (bt && radio.Kind() == wr::RadioKind::Bluetooth)
                || (wifi && bt && radio.Kind() != wr::RadioKind::Other))
                radio.SetStateAsync(on ? wr::RadioState::On : wr::RadioState::Off).get();
        }
    } catch (...) {
    }
}

void Backend::setWifiEnabled(bool enabled)
{
    m_wifiEnabled = enabled; // the UI follows at once, the next poll confirms
    Q_EMIT networkChanged();
    post([enabled] { SetRadios(true, false, enabled); });
}

void Backend::setBluetoothEnabled(bool enabled)
{
    m_btEnabled = enabled;
    Q_EMIT bluetoothChanged();
    post([enabled] { SetRadios(false, true, enabled); });
}

void Backend::setAirplaneMode(bool enabled)
{
    m_airplane = enabled;
    Q_EMIT networkChanged();
    post([enabled] { SetRadios(true, true, !enabled); });
}

// ---- bluetooth ----------------------------------------------------------------------------

void Backend::pollBluetooth()
{
    QVariantList rows;
    int connectedCount = 0;
    std::map<QString, QVariantMap> seen;
    auto add = [&](const QString &name, uint64_t address, bool connected, uint32_t major, uint32_t minor, bool le) {
        const QString addr = BtAddress(address);
        if (seen.count(addr))
            return;
        int type = 18;
        QString icon = QStringLiteral("preferences-system-bluetooth");
        BtKind(major, minor, type, icon);
        // the services Windows would offer for this kind of device
        QStringList uuids;
        if (type == 4 || type == 5 || type == 6 || type == 19)
            uuids = {BluezServices::uuid("110b"), BluezServices::uuid("110d"), BluezServices::uuid("1108"), BluezServices::uuid("111e")};
        else if (type >= 7 && type <= 10)
            uuids = {BluezServices::uuid("1124")};
        else if (type == 0 || type == 2)
            uuids = {BluezServices::uuid("1105"), BluezServices::uuid("1106")};
        seen[addr] = QVariantMap{
            {QStringLiteral("DeviceFullName"), name},
            {QStringLiteral("RemoteName"), name},
            {QStringLiteral("Connecting"), false},
            {QStringLiteral("ConnectionFailed"), false},
            {QStringLiteral("Uuids"), uuids},
            {QStringLiteral("MediaPlayer"), QVariant()},
            {QStringLiteral("Section"), connected ? QStringLiteral("Connected") : QStringLiteral("Available")},
            {QStringLiteral("Name"), name},
            {QStringLiteral("FriendlyName"), name},
            {QStringLiteral("Address"), addr},
            {QStringLiteral("Ubi"), QStringLiteral("/org/bluez/hci0/dev_") + QString(addr).replace(u':', u'_')},
            {QStringLiteral("Icon"), icon},
            {QStringLiteral("Type"), type},
            {QStringLiteral("Class"), int((major << 8) | (minor << 2))},
            {QStringLiteral("Connected"), connected},
            {QStringLiteral("Paired"), true},
            {QStringLiteral("Trusted"), true},
            {QStringLiteral("Blocked"), false},
            {QStringLiteral("Battery"), -1},
            {QStringLiteral("AdapterName"), QStringLiteral("Bluetooth")},
            {QStringLiteral("LowEnergy"), le},
        };
        if (connected)
            ++connectedCount;
    };
    try {
        for (const wde::DeviceInformation &info : wde::DeviceInformation::FindAllAsync(wbt::BluetoothDevice::GetDeviceSelectorFromPairingState(true)).get()) {
            try {
                const wbt::BluetoothDevice dev = wbt::BluetoothDevice::FromIdAsync(info.Id()).get();
                if (!dev)
                    continue;
                const auto cod = dev.ClassOfDevice();
                add(QString::fromStdWString(std::wstring(dev.Name())), dev.BluetoothAddress(),
                    dev.ConnectionStatus() == wbt::BluetoothConnectionStatus::Connected, uint32_t(cod.MajorClass()), uint32_t(cod.MinorClass()), false);
                dev.Close();
            } catch (...) {
            }
        }
        for (const wde::DeviceInformation &info : wde::DeviceInformation::FindAllAsync(wbt::BluetoothLEDevice::GetDeviceSelectorFromPairingState(true)).get()) {
            try {
                const wbt::BluetoothLEDevice dev = wbt::BluetoothLEDevice::FromIdAsync(info.Id()).get();
                if (!dev)
                    continue;
                // LE appearance category -> rough class of device
                const uint16_t category = dev.Appearance().Category();
                const uint32_t major = category == 0x0f ? 5 : category == 0x0a ? 4 : category == 0x01 ? 2 : category == 0x02 ? 1 : 0x1f;
                const uint32_t minor = category == 0x0f ? (dev.Appearance().SubCategory() == 2 ? 0x20 : 0x10) : 0;
                add(QString::fromStdWString(std::wstring(dev.Name())), dev.BluetoothAddress(),
                    dev.ConnectionStatus() == wbt::BluetoothConnectionStatus::Connected, major, minor, true);
                dev.Close();
            } catch (...) {
            }
        }
    } catch (...) {
    }
    for (auto &kv : seen)
        rows.append(kv.second);
    std::sort(rows.begin(), rows.end(), [](const QVariant &a, const QVariant &b) {
        const bool ca = a.toMap().value(QStringLiteral("Connected")).toBool(), cb = b.toMap().value(QStringLiteral("Connected")).toBool();
        if (ca != cb)
            return ca;
        return a.toMap().value(QStringLiteral("Name")).toString().compare(b.toMap().value(QStringLiteral("Name")).toString(), Qt::CaseInsensitive) < 0;
    });

    QPointer<Backend> self(this);
    OnGui(this, [self, rows, connectedCount] {
        if (!self)
            return;
        // one BluezQt-like Device object per address, kept while the device is paired
        QVariantList withObjects;
        QSet<QString> present;
        bool listChanged = false;
        for (const QVariant &v : rows) {
            QVariantMap row = v.toMap();
            const QString addr = row.value(QStringLiteral("Address")).toString();
            present.insert(addr);
            auto *dev = qobject_cast<BtDevice *>(self->m_btObjects.value(addr));
            if (!dev) {
                dev = new BtDevice(addr, self->m_adapter, self.data());
                self->m_btObjects.insert(addr, dev);
                listChanged = true;
            }
            dev->update(row);
            row.insert(QStringLiteral("Device"), QVariant::fromValue<QObject *>(dev));
            row.insert(QStringLiteral("Adapter"), QVariant::fromValue<QObject *>(self->m_adapter));
            withObjects.append(row);
        }
        for (auto it = self->m_btObjects.begin(); it != self->m_btObjects.end();) {
            if (!present.contains(it.key())) {
                it.value()->deleteLater();
                it = self->m_btObjects.erase(it);
                listChanged = true;
            } else {
                ++it;
            }
        }
        self->m_btDevices->setRows(withObjects);
        if (self->m_btConnected != connectedCount || listChanged) {
            self->m_btConnected = connectedCount;
            Q_EMIT self->bluetoothChanged();
        }
    });
}

// ---- audio --------------------------------------------------------------------------------

namespace {

QString ProcessName(DWORD pid)
{
    QString name;
    if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[MAX_PATH];
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(p, 0, path, &size)) {
            name = QString::fromWCharArray(path, int(size)).section(u'\\', -1);
            name.chop(name.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive) ? 4 : 0);
        }
        CloseHandle(p);
    }
    return name;
}

QString SessionKey(IAudioSessionControl2 *s)
{
    LPWSTR raw = nullptr;
    QString key;
    if (SUCCEEDED(s->GetSessionInstanceIdentifier(&raw)) && raw) {
        key = QString::fromWCharArray(raw);
        CoTaskMemFree(raw);
    }
    return key;
}

// calls f with every session of the default output device
void ForEachSession(const std::function<void(IAudioSessionControl2 *, ISimpleAudioVolume *)> &f)
{
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> def;
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> sessions;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator)))
        || FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &def))
        || FAILED(def->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(manager.GetAddressOf())))
        || FAILED(manager->GetSessionEnumerator(&sessions)))
        return;
    int count = 0;
    sessions->GetCount(&count);
    for (int i = 0; i < count; ++i) {
        ComPtr<IAudioSessionControl> control;
        ComPtr<IAudioSessionControl2> control2;
        ComPtr<ISimpleAudioVolume> volume;
        if (FAILED(sessions->GetSession(i, &control)) || FAILED(control.As(&control2)) || FAILED(control.As(&volume)))
            continue;
        f(control2.Get(), volume.Get());
    }
}

QVariantMap AudioRow(const QString &id, const QString &description, int index, bool isDefault, float level, bool muted,
                     const QString &icon)
{
    return QVariantMap{
        {QStringLiteral("Name"), id},
        {QStringLiteral("Description"), description},
        {QStringLiteral("Index"), index},
        {QStringLiteral("Default"), isDefault},
        {QStringLiteral("Volume"), qRound64(level * 65536.0)}, // PulseAudio.NormalVolume = 65536
        {QStringLiteral("Muted"), muted},
        {QStringLiteral("IconName"), icon},
        {QStringLiteral("HasVolume"), true},
        {QStringLiteral("VolumeWritable"), true},
        {QStringLiteral("Corked"), false},
        {QStringLiteral("VirtualStream"), false},
        {QStringLiteral("VirtualDevice"), false},
        {QStringLiteral("Ports"), QVariantList()},
        {QStringLiteral("ActivePortIndex"), -1},
        {QStringLiteral("Client"), QVariantMap{{QStringLiteral("name"), description}}},
        {QStringLiteral("DeviceIndex"), 0},
        {QStringLiteral("Properties"), QVariantMap()},
    };
}

QVariantList EndpointRows(IMMDeviceEnumerator *enumerator, EDataFlow flow, QString &defaultId)
{
    QVariantList rows;
    ComPtr<IMMDevice> def;
    if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(flow, eConsole, &def))) {
        LPWSTR id = nullptr;
        if (SUCCEEDED(def->GetId(&id))) {
            defaultId = QString::fromWCharArray(id);
            CoTaskMemFree(id);
        }
    }
    ComPtr<IMMDeviceCollection> devices;
    if (FAILED(enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &devices)))
        return rows;
    UINT count = 0;
    devices->GetCount(&count);
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> dev;
        LPWSTR rawId = nullptr;
        if (FAILED(devices->Item(i, &dev)) || FAILED(dev->GetId(&rawId)))
            continue;
        const QString id = QString::fromWCharArray(rawId);
        CoTaskMemFree(rawId);
        QString name = id;
        ComPtr<IPropertyStore> props;
        if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, &props))) {
            PROPVARIANT v;
            PropVariantInit(&v);
            if (SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR)
                name = QString::fromWCharArray(v.pwszVal);
            PropVariantClear(&v);
        }
        float level = 0;
        BOOL mute = FALSE;
        ComPtr<IAudioEndpointVolume> ev;
        if (SUCCEEDED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(ev.GetAddressOf())))) {
            ev->GetMasterVolumeLevelScalar(&level);
            ev->GetMute(&mute);
        }
        QString icon = QStringLiteral("audio-input-microphone");
        if (flow == eRender) {
            const bool phones = name.contains(QLatin1String("Headphone"), Qt::CaseInsensitive) || name.contains(QLatin1String("Auricular"), Qt::CaseInsensitive)
                || name.contains(QLatin1String("Headset"), Qt::CaseInsensitive);
            icon = phones ? QStringLiteral("audio-headphones") : QStringLiteral("audio-speakers");
        }
        rows.append(AudioRow(id, name, int(i), id == defaultId, level, mute, icon));
    }
    return rows;
}

bool WithEndpoint(const QString &id, const std::function<void(IAudioEndpointVolume *)> &f)
{
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> dev;
    ComPtr<IAudioEndpointVolume> ev;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))))
        return false;
    const std::wstring w = id.toStdWString();
    HRESULT hr = id.isEmpty() ? enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &dev) : enumerator->GetDevice(w.c_str(), &dev);
    if (FAILED(hr) || FAILED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(ev.GetAddressOf()))))
        return false;
    f(ev.Get());
    return true;
}

} // namespace

void Backend::pollAudio()
{
    QVariantList sinks, sources, streams;
    QString defaultSink, defaultSource;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator)))) {
        sinks = EndpointRows(enumerator.Get(), eRender, defaultSink);
        sources = EndpointRows(enumerator.Get(), eCapture, defaultSource);
    }
    int index = 0;
    ForEachSession([&](IAudioSessionControl2 *s, ISimpleAudioVolume *v) {
        AudioSessionState state = AudioSessionStateExpired;
        s->GetState(&state);
        if (state == AudioSessionStateExpired)
            return;
        const QString key = SessionKey(s);
        if (key.isEmpty())
            return;
        DWORD pid = 0;
        s->GetProcessId(&pid);
        QString name;
        if (s->IsSystemSoundsSession() == S_OK) {
            name = QStringLiteral("System sounds");
        } else {
            LPWSTR display = nullptr;
            if (SUCCEEDED(s->GetDisplayName(&display)) && display) {
                name = QString::fromWCharArray(display);
                CoTaskMemFree(display);
            }
            if (name.isEmpty() || name.startsWith(u'@'))
                name = ProcessName(pid);
        }
        if (name.isEmpty())
            return;
        float level = 0;
        BOOL mute = FALSE;
        v->GetMasterVolume(&level);
        v->GetMute(&mute);
        QVariantMap row = AudioRow(key, name, index++, false, level, mute, ProcessName(pid).toLower());
        row.insert(QStringLiteral("Corked"), state != AudioSessionStateActive);
        streams.append(row);
    });

    QPointer<Backend> self(this);
    OnGui(this, [self, sinks, sources, streams, defaultSink, defaultSource] {
        if (!self)
            return;
        self->applyAudio(0, sinks);
        self->applyAudio(1, sources);
        self->applyAudio(2, streams);
        double volume = 0;
        bool muted = false;
        QString name;
        for (const QVariant &v : sinks) {
            const QVariantMap r = v.toMap();
            if (r.value(QStringLiteral("Default")).toBool()) {
                volume = r.value(QStringLiteral("Volume")).toDouble() / 65536.0;
                muted = r.value(QStringLiteral("Muted")).toBool();
                name = r.value(QStringLiteral("Description")).toString();
            }
        }
        const bool available = !defaultSink.isEmpty();
        if (qAbs(self->m_volume - volume) > 0.004 || self->m_muted != muted || self->m_audioAvailable != available
            || self->m_defaultSink != defaultSink || self->m_defaultSinkName != name || self->m_defaultSource != defaultSource) {
            self->m_volume = volume;
            self->m_muted = muted;
            self->m_audioAvailable = available;
            self->m_defaultSink = defaultSink;
            self->m_defaultSinkName = name;
            self->m_defaultSource = defaultSource;
            Q_EMIT self->audioChanged();
        }
    });
}

void Backend::applyAudio(int kind, QVariantList rows)
{
    QHash<QString, QObject *> &objects = m_audioObjects[kind];
    QSet<QString> present;
    for (QVariant &v : rows) {
        QVariantMap row = v.toMap();
        const QString id = row.value(QStringLiteral("Name")).toString();
        present.insert(id);
        auto *obj = qobject_cast<AudioObject *>(objects.value(id));
        if (!obj) {
            obj = new AudioObject(AudioObject::Kind(kind), id, this);
            objects.insert(id, obj);
        }
        obj->update(row);
        row.insert(QStringLiteral("PulseObject"), QVariant::fromValue<QObject *>(obj));
        v = row;
    }
    for (auto it = objects.begin(); it != objects.end();) {
        if (!present.contains(it.key())) {
            it.value()->deleteLater();
            it = objects.erase(it);
        } else {
            ++it;
        }
    }
    (kind == 0 ? m_sinks : kind == 1 ? m_sources : m_streams)->setRows(rows);
}

void Backend::onRowEdited(int kind, int row, const QString &role, const QVariant &value)
{
    VariantListModel *model = kind == 0 ? m_sinks : kind == 1 ? m_sources : m_streams;
    const QString id = model->get(row).value(QStringLiteral("Name")).toString();
    if (role == QLatin1String("Volume"))
        setObjectVolume(kind, id, value.toDouble() / 65536.0);
    else if (role == QLatin1String("Muted"))
        setObjectMuted(kind, id, value.toBool());
    else if (role == QLatin1String("Default") && value.toBool())
        setDefaultSink(id);
}

QObject *Backend::defaultSinkObject() const
{
    return m_audioObjects[0].value(m_defaultSink);
}

QObject *Backend::defaultSourceObject() const
{
    return m_audioObjects[1].value(m_defaultSource);
}

void Backend::setObjectVolume(int kind, const QString &id, double volume)
{
    volume = std::clamp(volume, 0.0, 1.0);
    if (kind == 0 && id == m_defaultSink) {
        m_volume = volume;
        Q_EMIT audioChanged();
    }
    if (auto *obj = qobject_cast<AudioObject *>(m_audioObjects[kind].value(id)))
        obj->update([&] { QVariantMap r = obj->row(); r.insert(QStringLiteral("Volume"), qRound64(volume * 65536.0)); return r; }());
    post([kind, id, volume] {
        if (kind == 2) {
            ForEachSession([&](IAudioSessionControl2 *s, ISimpleAudioVolume *v) {
                if (SessionKey(s) == id)
                    v->SetMasterVolume(float(volume), nullptr);
            });
        } else {
            WithEndpoint(id, [volume](IAudioEndpointVolume *ev) { ev->SetMasterVolumeLevelScalar(float(volume), nullptr); });
        }
    });
}

void Backend::setObjectMuted(int kind, const QString &id, bool muted)
{
    if (kind == 0 && id == m_defaultSink) {
        m_muted = muted;
        Q_EMIT audioChanged();
    }
    if (auto *obj = qobject_cast<AudioObject *>(m_audioObjects[kind].value(id)))
        obj->update([&] { QVariantMap r = obj->row(); r.insert(QStringLiteral("Muted"), muted); return r; }());
    post([kind, id, muted] {
        if (kind == 2) {
            ForEachSession([&](IAudioSessionControl2 *s, ISimpleAudioVolume *v) {
                if (SessionKey(s) == id)
                    v->SetMute(muted, nullptr);
            });
        } else {
            WithEndpoint(id, [muted](IAudioEndpointVolume *ev) { ev->SetMute(muted, nullptr); });
        }
    });
}

void Backend::setVolume(double volume)
{
    setObjectVolume(0, m_defaultSink, volume);
}

void Backend::setMuted(bool muted)
{
    setObjectMuted(0, m_defaultSink, muted);
}

void Backend::setDefaultSink(const QString &id)
{
    post([id] {
        ComPtr<IPolicyConfig> policy;
        if (FAILED(CoCreateInstance(CLSID_PolicyConfigClient, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&policy))))
            return;
        const std::wstring w = id.toStdWString();
        policy->SetDefaultEndpoint(w.c_str(), eConsole);
        policy->SetDefaultEndpoint(w.c_str(), eMultimedia);
        policy->SetDefaultEndpoint(w.c_str(), eCommunications);
    });
}

// ---- brightness ---------------------------------------------------------------------------
// External monitors through DDC/CI (dxva2), the built-in panel of a laptop
// through WMI (WmiMonitorBrightness), as Windows' own brightness slider.

namespace {

struct Monitor {
    QString name, label;
    int brightness = 0, max = 100;
    bool internal = false;
};

BOOL CALLBACK CollectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
    auto *out = reinterpret_cast<std::vector<Monitor> *>(data);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(monitor, &info);
    DWORD count = 0;
    if (!GetNumberOfPhysicalMonitorsFromHMONITOR(monitor, &count) || count == 0)
        return TRUE;
    std::vector<PHYSICAL_MONITOR> physical(count);
    if (!GetPhysicalMonitorsFromHMONITOR(monitor, count, physical.data()))
        return TRUE;
    for (DWORD i = 0; i < count; ++i) {
        DWORD min = 0, cur = 0, max = 0;
        if (GetMonitorBrightness(physical[i].hPhysicalMonitor, &min, &cur, &max) && max > min) {
            Monitor m;
            m.name = QString::fromWCharArray(info.szDevice) + QStringLiteral("#%1").arg(i);
            m.label = QString::fromWCharArray(physical[i].szPhysicalMonitorDescription);
            m.brightness = int(cur - min);
            m.max = int(max - min);
            out->push_back(m);
        }
    }
    DestroyPhysicalMonitors(count, physical.data());
    return TRUE;
}

ComPtr<IWbemServices> WmiNamespace()
{
    ComPtr<IWbemLocator> locator;
    ComPtr<IWbemServices> services;
    if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&locator))))
        return nullptr;
    BSTR ns = SysAllocString(L"ROOT\\WMI");
    const HRESULT hr = locator->ConnectServer(ns, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &services);
    SysFreeString(ns);
    if (FAILED(hr))
        return nullptr;
    CoSetProxyBlanket(services.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL,
                      RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
    return services;
}

void InternalPanel(std::vector<Monitor> &out)
{
    ComPtr<IWbemServices> wmi = WmiNamespace();
    if (!wmi)
        return;
    ComPtr<IEnumWbemClassObject> rows;
    BSTR lang = SysAllocString(L"WQL"), query = SysAllocString(L"SELECT CurrentBrightness FROM WmiMonitorBrightness");
    const HRESULT hr = wmi->ExecQuery(lang, query, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &rows);
    SysFreeString(lang);
    SysFreeString(query);
    if (FAILED(hr))
        return;
    ComPtr<IWbemClassObject> row;
    ULONG got = 0;
    if (rows->Next(2000, 1, &row, &got) == S_OK && got == 1) {
        VARIANT v;
        VariantInit(&v);
        if (SUCCEEDED(row->Get(L"CurrentBrightness", 0, &v, nullptr, nullptr))) {
            Monitor m;
            m.name = QStringLiteral("internal");
            m.label = QStringLiteral("Built-in display");
            m.brightness = int(v.bVal);
            m.max = 100;
            m.internal = true;
            out.insert(out.begin(), m);
        }
        VariantClear(&v);
    }
}

void SetInternalPanel(int value)
{
    ComPtr<IWbemServices> wmi = WmiNamespace();
    if (!wmi)
        return;
    ComPtr<IEnumWbemClassObject> rows;
    BSTR lang = SysAllocString(L"WQL"), query = SysAllocString(L"SELECT * FROM WmiMonitorBrightnessMethods");
    const HRESULT hr = wmi->ExecQuery(lang, query, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &rows);
    SysFreeString(lang);
    SysFreeString(query);
    if (FAILED(hr))
        return;
    ComPtr<IWbemClassObject> instance, cls, inDef, params;
    ULONG got = 0;
    if (rows->Next(2000, 1, &instance, &got) != S_OK || got != 1)
        return;
    VARIANT path;
    VariantInit(&path);
    instance->Get(L"__PATH", 0, &path, nullptr, nullptr);
    BSTR className = SysAllocString(L"WmiMonitorBrightnessMethods"), method = SysAllocString(L"WmiSetBrightness");
    if (SUCCEEDED(wmi->GetObject(className, 0, nullptr, &cls, nullptr)) && SUCCEEDED(cls->GetMethod(method, 0, &inDef, nullptr))
        && SUCCEEDED(inDef->SpawnInstance(0, &params))) {
        VARIANT timeout, level;
        VariantInit(&timeout);
        VariantInit(&level);
        timeout.vt = VT_I4;
        timeout.lVal = 0;
        level.vt = VT_UI1;
        level.bVal = BYTE(std::clamp(value, 0, 100));
        params->Put(L"Timeout", 0, &timeout, 0);
        params->Put(L"Brightness", 0, &level, 0);
        wmi->ExecMethod(path.bstrVal, method, 0, nullptr, params.Get(), nullptr, nullptr);
    }
    SysFreeString(className);
    SysFreeString(method);
    VariantClear(&path);
}

} // namespace

void Backend::pollBrightness()
{
    std::vector<Monitor> monitors;
    InternalPanel(monitors);
    EnumDisplayMonitors(nullptr, nullptr, CollectMonitor, reinterpret_cast<LPARAM>(&monitors));
    QVariantList rows;
    for (const Monitor &m : monitors)
        rows.append(QVariantMap{{QStringLiteral("displayName"), m.name},
                                {QStringLiteral("label"), m.label},
                                {QStringLiteral("brightness"), m.brightness},
                                {QStringLiteral("maxBrightness"), m.max},
                                {QStringLiteral("isInternal"), m.internal}});
    QPointer<Backend> self(this);
    OnGui(this, [self, rows] {
        if (!self)
            return;
        const bool had = self->brightnessAvailable();
        self->m_displays->setRows(rows);
        if (had != self->brightnessAvailable())
            Q_EMIT self->brightnessChanged();
    });
}

void Backend::setBrightness(const QString &displayName, int value)
{
    post([displayName, value] {
        if (displayName == QLatin1String("internal")) {
            SetInternalPanel(value);
            return;
        }
        struct Target {
            QString name;
            int value;
        } target{displayName, value};
        EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR monitor, HDC, LPRECT, LPARAM data) -> BOOL {
            auto *t = reinterpret_cast<Target *>(data);
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            GetMonitorInfoW(monitor, &info);
            DWORD count = 0;
            if (!GetNumberOfPhysicalMonitorsFromHMONITOR(monitor, &count) || count == 0)
                return TRUE;
            std::vector<PHYSICAL_MONITOR> physical(count);
            if (!GetPhysicalMonitorsFromHMONITOR(monitor, count, physical.data()))
                return TRUE;
            for (DWORD i = 0; i < count; ++i) {
                if (QString::fromWCharArray(info.szDevice) + QStringLiteral("#%1").arg(i) != t->name)
                    continue;
                DWORD min = 0, cur = 0, max = 0;
                if (GetMonitorBrightness(physical[i].hPhysicalMonitor, &min, &cur, &max))
                    SetMonitorBrightness(physical[i].hPhysicalMonitor, DWORD(std::clamp<long>(long(min) + t->value, long(min), long(max))));
            }
            DestroyPhysicalMonitors(count, physical.data());
            return TRUE;
        }, reinterpret_cast<LPARAM>(&target));
    });
    // the slider follows at once
    for (int i = 0; i < m_displays->rowCount(); ++i) {
        if (m_displays->get(i).value(QStringLiteral("displayName")) == displayName)
            m_displays->setData(m_displays->index(i), value, m_displays->roleId(QStringLiteral("brightness")));
    }
}

// ---- power ----------------------------------------------------------------------------------
// Windows power mode ("Best power efficiency" / "Balanced" / "Best
// performance", the slider of Settings > Power) is the counterpart of
// power-profiles-daemon. Its functions are exported by powrprof.dll but not
// declared in the SDK headers.

namespace {

const GUID kSaver = {0x961cc777, 0x2547, 0x4f9d, {0x81, 0x74, 0x7d, 0x86, 0x18, 0x1b, 0x8a, 0x7a}};
const GUID kBalanced = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};
const GUID kPerformance = {0xded574b5, 0x45a0, 0x4f42, {0x87, 0x37, 0x46, 0x34, 0x5c, 0x09, 0xc2, 0x38}};

using GetOverlay = DWORD(WINAPI *)(GUID *);
using SetOverlay = DWORD(WINAPI *)(const GUID &);

GetOverlay OverlayGetter()
{
    static auto f = reinterpret_cast<GetOverlay>(GetProcAddress(LoadLibraryW(L"powrprof.dll"), "PowerGetEffectiveOverlayScheme"));
    return f;
}

SetOverlay OverlaySetter()
{
    static auto f = reinterpret_cast<SetOverlay>(GetProcAddress(LoadLibraryW(L"powrprof.dll"), "PowerSetActiveOverlayScheme"));
    return f;
}

} // namespace

void Backend::pollPower()
{
    QString profile = QStringLiteral("balanced");
    bool available = false;
    if (GetOverlay get = OverlayGetter()) {
        GUID g{};
        if (get(&g) == ERROR_SUCCESS) {
            available = OverlaySetter() != nullptr;
            profile = IsEqualGUID(g, kSaver) ? QStringLiteral("power-saver")
                : IsEqualGUID(g, kPerformance) ? QStringLiteral("performance") : QStringLiteral("balanced");
        }
    }
    QPointer<Backend> self(this);
    OnGui(this, [self, profile, available] {
        if (self && (self->m_powerProfile != profile || self->m_powerProfilesAvailable != available)) {
            self->m_powerProfile = profile;
            self->m_powerProfilesAvailable = available;
            Q_EMIT self->powerChanged();
        }
    });
}

void Backend::setPowerProfile(const QString &profile)
{
    m_powerProfile = profile;
    Q_EMIT powerChanged();
    post([profile] {
        if (SetOverlay set = OverlaySetter())
            set(profile == QLatin1String("power-saver") ? kSaver : profile == QLatin1String("performance") ? kPerformance : kBalanced);
    });
}

void Backend::inhibitSleep(const QString &reason)
{
    if (m_inhibit)
        return;
    std::wstring text = (reason.isEmpty() ? QStringLiteral("Plasma widget") : reason).toStdWString();
    REASON_CONTEXT context{};
    context.Version = POWER_REQUEST_CONTEXT_VERSION;
    context.Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
    context.Reason.SimpleReasonString = text.data();
    HANDLE request = PowerCreateRequest(&context);
    if (request == INVALID_HANDLE_VALUE)
        return;
    PowerSetRequest(request, PowerRequestSystemRequired);
    PowerSetRequest(request, PowerRequestDisplayRequired);
    m_inhibit = request;
    Q_EMIT powerChanged();
}

void Backend::uninhibitSleep()
{
    if (!m_inhibit)
        return;
    PowerClearRequest(m_inhibit, PowerRequestSystemRequired);
    PowerClearRequest(m_inhibit, PowerRequestDisplayRequired);
    CloseHandle(m_inhibit);
    m_inhibit = nullptr;
    Q_EMIT powerChanged();
}

bool Backend::lidPresent() const
{
    SYSTEM_POWER_CAPABILITIES caps{};
    return GetPwrCapabilities(&caps) && caps.LidPresent;
}

QVariantList Backend::deviceObjects() const
{
    QVariantList list;
    for (QObject *o : m_btObjects)
        list.append(QVariant::fromValue(o));
    return list;
}

// ---- battery ------------------------------------------------------------------------------

void Backend::pollBattery()
{
    SYSTEM_POWER_STATUS s{};
    if (!GetSystemPowerStatus(&s))
        return;
    const bool present = !(s.BatteryFlag & 128) && s.BatteryFlag != 255;
    const int percent = s.BatteryLifePercent == 255 ? 100 : int(s.BatteryLifePercent);
    const bool plugged = s.ACLineStatus == 1;
    const bool charging = (s.BatteryFlag & 8) != 0;
    const int minutes = s.BatteryLifeTime == DWORD(-1) ? -1 : int(s.BatteryLifeTime / 60);
    QPointer<Backend> self(this);
    OnGui(this, [self, present, percent, plugged, charging, minutes] {
        if (!self)
            return;
        if (self->m_batteryPresent != present || self->m_batteryPercent != percent || self->m_pluggedIn != plugged
            || self->m_charging != charging || self->m_batteryMinutes != minutes) {
            self->m_batteryPresent = present;
            self->m_batteryPercent = percent;
            self->m_pluggedIn = plugged;
            self->m_charging = charging;
            self->m_batteryMinutes = minutes;
            Q_EMIT self->batteryChanged();
        }
    });
}

// ---- Windows Settings -----------------------------------------------------------------------

void Backend::beep()
{
    MessageBeep(MB_OK); // the Windows default sound, on the default output
}

void Backend::openSettings(const QString &page)
{
    static const std::map<QString, const wchar_t *> pages = {
        {QStringLiteral("network"), L"ms-settings:network"},     {QStringLiteral("wifi"), L"ms-settings:network-wifi"},
        {QStringLiteral("bluetooth"), L"ms-settings:bluetooth"}, {QStringLiteral("sound"), L"ms-settings:sound"},
        {QStringLiteral("battery"), L"ms-settings:batterysaver"}, {QStringLiteral("display"), L"ms-settings:display"},
        {QStringLiteral("nightlight"), L"ms-settings:nightlight"}, {QStringLiteral("vpn"), L"ms-settings:network-vpn"},
        {QStringLiteral("hotspot"), L"ms-settings:network-mobilehotspot"}, {QStringLiteral("phone"), L"ms-phone:"},
    };
    if (page == QLatin1String("sendfile")) { // Bluetooth File Transfer wizard
        ShellExecuteW(nullptr, L"open", L"fsquirt.exe", nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }
    const auto it = pages.find(page);
    ShellExecuteW(nullptr, L"open", it != pages.end() ? it->second : L"ms-settings:", nullptr, nullptr, SW_SHOWNORMAL);
}

} // namespace pw
