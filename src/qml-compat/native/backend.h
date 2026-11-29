// backend.h - Windows implementations behind the Linux-only QML modules
// third-party Plasma widgets import (NetworkManager, BlueZ, PulseAudio,
// UPower). QML stand-ins in src/qml-compat keep the Linux module names and
// APIs and read everything from this singleton.
//
//   network    WLAN API (wlanapi), connectivity via INetworkListManager
//   radios     Windows.Devices.Radios (Wi-Fi / Bluetooth on-off, airplane)
//   bluetooth  Windows.Devices.Bluetooth (paired devices, connection state)
//   audio      Core Audio (default output device, volume, mute, devices)
//   battery    GetSystemPowerStatus
//
// Every Windows call runs on one worker thread (MTA): WinRT async calls
// cannot block the GUI thread, and WLAN scans take seconds. Results come
// back to the GUI thread as plain QVariant data.
#pragma once

#include "listmodel.h"

#include <QHash>
#include <QObject>
#include <QVariantList>

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace pw {

class Backend : public QObject
{
    Q_OBJECT
    // network
    Q_PROPERTY(bool wifiAvailable READ wifiAvailable NOTIFY networkChanged)
    Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY networkChanged)
    Q_PROPERTY(bool wiredConnected READ wiredConnected NOTIFY networkChanged)
    Q_PROPERTY(bool internet READ internet NOTIFY networkChanged)
    Q_PROPERTY(QString connectedSsid READ connectedSsid NOTIFY networkChanged)
    Q_PROPERTY(int connectedSignal READ connectedSignal NOTIFY networkChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY networkChanged)
    Q_PROPERTY(bool airplaneMode READ airplaneMode NOTIFY networkChanged)
    Q_PROPERTY(pw::VariantListModel *networks READ networks CONSTANT)
    // bluetooth
    Q_PROPERTY(bool bluetoothAvailable READ bluetoothAvailable NOTIFY bluetoothChanged)
    Q_PROPERTY(bool bluetoothEnabled READ bluetoothEnabled NOTIFY bluetoothChanged)
    Q_PROPERTY(int connectedDevices READ connectedDevices NOTIFY bluetoothChanged)
    Q_PROPERTY(pw::VariantListModel *bluetoothDevices READ bluetoothDevices CONSTANT)
    // audio (volume 0..1)
    Q_PROPERTY(bool audioAvailable READ audioAvailable NOTIFY audioChanged)
    Q_PROPERTY(double volume READ volume NOTIFY audioChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY audioChanged)
    Q_PROPERTY(QString defaultSink READ defaultSink NOTIFY audioChanged)
    Q_PROPERTY(QString defaultSinkName READ defaultSinkName NOTIFY audioChanged)
    Q_PROPERTY(pw::VariantListModel *sinks READ sinks CONSTANT)
    Q_PROPERTY(pw::VariantListModel *sources READ sources CONSTANT)
    Q_PROPERTY(pw::VariantListModel *streams READ streams CONSTANT)
    Q_PROPERTY(QObject *defaultSinkObject READ defaultSinkObject NOTIFY audioChanged)
    Q_PROPERTY(QObject *defaultSourceObject READ defaultSourceObject NOTIFY audioChanged)
    // bluetooth objects (BluezQt::Manager adapters / devices)
    Q_PROPERTY(QObject *adapter READ adapter CONSTANT)
    Q_PROPERTY(QVariantList deviceObjects READ deviceObjects NOTIFY bluetoothChanged)
    // brightness: [{displayName, label, brightness, maxBrightness}]
    Q_PROPERTY(pw::VariantListModel *displays READ displays CONSTANT)
    Q_PROPERTY(bool brightnessAvailable READ brightnessAvailable NOTIFY brightnessChanged)
    // power: "power-saver" | "balanced" | "performance" (Windows power mode)
    Q_PROPERTY(QString powerProfile READ powerProfile NOTIFY powerChanged)
    Q_PROPERTY(bool powerProfilesAvailable READ powerProfilesAvailable NOTIFY powerChanged)
    Q_PROPERTY(bool sleepInhibited READ sleepInhibited NOTIFY powerChanged)
    Q_PROPERTY(bool lidPresent READ lidPresent CONSTANT)
    // battery
    Q_PROPERTY(bool batteryPresent READ batteryPresent NOTIFY batteryChanged)
    Q_PROPERTY(int batteryPercent READ batteryPercent NOTIFY batteryChanged)
    Q_PROPERTY(bool pluggedIn READ pluggedIn NOTIFY batteryChanged)
    Q_PROPERTY(bool charging READ charging NOTIFY batteryChanged)
    Q_PROPERTY(int batteryMinutesLeft READ batteryMinutesLeft NOTIFY batteryChanged)

public:
    static Backend *instance();
    ~Backend() override;

    bool wifiAvailable() const { return m_wifiAvailable; }
    bool wifiEnabled() const { return m_wifiEnabled; }
    bool wiredConnected() const { return m_wired; }
    bool internet() const { return m_internet; }
    QString connectedSsid() const { return m_connectedSsid; }
    int connectedSignal() const { return m_connectedSignal; }
    bool scanning() const { return m_scanning; }
    bool airplaneMode() const { return m_airplane; }
    VariantListModel *networks() const { return m_networks; }

    bool bluetoothAvailable() const { return m_btAvailable; }
    bool bluetoothEnabled() const { return m_btEnabled; }
    int connectedDevices() const { return m_btConnected; }
    VariantListModel *bluetoothDevices() const { return m_btDevices; }

    bool audioAvailable() const { return m_audioAvailable; }
    double volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    QString defaultSink() const { return m_defaultSink; }
    QString defaultSinkName() const { return m_defaultSinkName; }
    VariantListModel *sinks() const { return m_sinks; }
    VariantListModel *sources() const { return m_sources; }
    VariantListModel *streams() const { return m_streams; }
    QObject *defaultSinkObject() const;
    QObject *defaultSourceObject() const;
    QObject *adapter() const { return m_adapter; }
    QVariantList deviceObjects() const;
    VariantListModel *displays() const { return m_displays; }
    bool brightnessAvailable() const { return m_displays->rowCount() > 0; }
    QString powerProfile() const { return m_powerProfile; }
    bool powerProfilesAvailable() const { return m_powerProfilesAvailable; }
    bool sleepInhibited() const { return m_inhibit != nullptr; }
    bool lidPresent() const;

    // kind: AudioObject::Kind (0 sink, 1 source, 2 stream); volume 0..1
    void setObjectVolume(int kind, const QString &id, double volume);
    void setObjectMuted(int kind, const QString &id, bool muted);
    Q_INVOKABLE void setBrightness(const QString &displayName, int value);
    Q_INVOKABLE void setPowerProfile(const QString &profile);
    // keeps the PC and screen awake (PowerSetRequest), like an inhibition on Linux
    Q_INVOKABLE void inhibitSleep(const QString &reason);
    Q_INVOKABLE void uninhibitSleep();

    bool batteryPresent() const { return m_batteryPresent; }
    int batteryPercent() const { return m_batteryPercent; }
    bool pluggedIn() const { return m_pluggedIn; }
    bool charging() const { return m_charging; }
    int batteryMinutesLeft() const { return m_batteryMinutes; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void scan();
    // ssid of a listed network; the password is only used for a network
    // without a saved Windows profile
    Q_INVOKABLE void connectWifi(const QString &ssid, const QString &password = {});
    Q_INVOKABLE void disconnectWifi();
    Q_INVOKABLE void forgetWifi(const QString &ssid);
    Q_INVOKABLE void setWifiEnabled(bool enabled);
    Q_INVOKABLE void setBluetoothEnabled(bool enabled);
    Q_INVOKABLE void setAirplaneMode(bool enabled);
    Q_INVOKABLE void setVolume(double volume);
    Q_INVOKABLE void setMuted(bool muted);
    Q_INVOKABLE void setDefaultSink(const QString &id);
    // opens a Windows Settings page: "network", "wifi", "bluetooth", "sound", "battery", "display",
    // "nightlight", "vpn", "hotspot", "phone" (Phone Link); "sendfile" opens the Bluetooth file transfer wizard
    Q_INVOKABLE void openSettings(const QString &page);
    // the volume-change feedback sound
    Q_INVOKABLE void beep();

Q_SIGNALS:
    void networkChanged();
    void bluetoothChanged();
    void audioChanged();
    void batteryChanged();
    void brightnessChanged();
    void powerChanged();
    void connectionFailed(const QString &ssid, const QString &message);

private:
    Backend();
    void post(std::function<void()> job);
    void workerLoop();
    void pollNetwork();
    void pollRadios();
    void pollBluetooth();
    void pollAudio();
    void pollBattery();
    void pollBrightness();
    void pollPower();
    void applyAudio(int kind, QVariantList rows);
    void onRowEdited(int kind, int row, const QString &role, const QVariant &value);

    VariantListModel *m_networks;
    VariantListModel *m_btDevices;
    VariantListModel *m_sinks;
    VariantListModel *m_sources;
    VariantListModel *m_streams;
    VariantListModel *m_displays;
    QObject *m_adapter;
    QHash<QString, QObject *> m_btObjects;
    QHash<QString, QObject *> m_audioObjects[3];
    QString m_defaultSource;
    QString m_powerProfile = QStringLiteral("balanced");
    bool m_powerProfilesAvailable = false;
    void *m_inhibit = nullptr;

    bool m_wifiAvailable = false, m_wifiEnabled = false, m_wired = false, m_internet = false;
    bool m_scanning = false, m_airplane = false;
    QString m_connectedSsid;
    int m_connectedSignal = 0;
    bool m_btAvailable = false, m_btEnabled = false;
    int m_btConnected = 0;
    bool m_audioAvailable = false, m_muted = false;
    double m_volume = 0;
    QString m_defaultSink, m_defaultSinkName;
    bool m_batteryPresent = false, m_pluggedIn = true, m_charging = false;
    int m_batteryPercent = 100, m_batteryMinutes = -1;

    std::thread m_worker;
    std::mutex m_lock;
    std::condition_variable m_wake;
    std::deque<std::function<void()>> m_jobs;
    bool m_quit = false;
};

} // namespace pw
