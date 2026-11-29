// plugin.cpp - QML module org.kde.plasmawindows.native: the Windows
// backends. The Linux module stand-ins in src/qml-compat re-export it (qmldir
// "import"), so a widget that imports e.g. org.kde.bluezqt also sees
// Services, and the QML files there build the Linux API on NativeBackend.
#include "backend.h"
#include "listmodel.h"
#include "objects.h"
#include "sensors.h"

#include <QQmlEngine>
#include <QQmlExtensionPlugin>

class PlasmaWindowsNativePlugin : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)

public:
    void registerTypes(const char *uri) override
    {
        // created on first use, in the engine's (GUI) thread: plugins may be
        // registered from a loader thread
        qmlRegisterSingletonType<pw::Backend>(uri, 1, 0, "NativeBackend", [](QQmlEngine *, QJSEngine *) -> QObject * {
            QQmlEngine::setObjectOwnership(pw::Backend::instance(), QQmlEngine::CppOwnership);
            return pw::Backend::instance();
        });
        qmlRegisterType<pw::FilterModel>(uri, 1, 0, "NativeFilterModel");
        qmlRegisterType<pw::SensorDataModel>(uri, 1, 0, "SensorDataModel");
        qmlRegisterType<pw::Sensor>(uri, 1, 0, "Sensor");
        // bluedevil's shared device list: the native list itself (a proxy here
        // would be a proxy of a proxy assigned inside a binding: binding loop)
        qmlRegisterSingletonType<pw::VariantListModel>(uri, 1, 0, "SharedDevicesStateProxyModel", [](QQmlEngine *, QJSEngine *) -> QObject * {
            QQmlEngine::setObjectOwnership(pw::Backend::instance()->bluetoothDevices(), QQmlEngine::CppOwnership);
            return pw::Backend::instance()->bluetoothDevices();
        });
        qmlRegisterUncreatableType<pw::VariantListModel>(uri, 1, 0, "NativeListModel", QStringLiteral("owned by NativeBackend"));
        // BluezQt names: widgets use them as property types and for their enums
        qmlRegisterUncreatableType<pw::BtDevice>(uri, 1, 0, "Device", QStringLiteral("owned by NativeBackend"));
        qmlRegisterUncreatableType<pw::BtAdapter>(uri, 1, 0, "Adapter", QStringLiteral("owned by NativeBackend"));
        qmlRegisterUncreatableType<pw::BtMediaPlayer>(uri, 1, 0, "MediaPlayer", QStringLiteral("not available on Windows"));
        qmlRegisterUncreatableType<pw::BtRfkill>(uri, 1, 0, "Rfkill", QStringLiteral("enum only"));
        // plasma-pa base classes of a sink, source or stream
        qmlRegisterUncreatableType<pw::AudioObject>(uri, 1, 0, "VolumeObject", QStringLiteral("owned by NativeBackend"));
        qmlRegisterUncreatableType<pw::AudioObject>(uri, 1, 0, "PulseObject", QStringLiteral("owned by NativeBackend"));
        // constants Linux modules expose with names QML could not declare
        qmlRegisterSingletonType<pw::BluezServices>(uri, 1, 0, "Services", [](QQmlEngine *, QJSEngine *) -> QObject * { return new pw::BluezServices; });
        qmlRegisterSingletonType<pw::NmConstants>(uri, 1, 0, "NetworkManager", [](QQmlEngine *, QJSEngine *) -> QObject * { return new pw::NmConstants; });
        qmlRegisterSingletonType<pw::PulseConstants>(uri, 1, 0, "PulseAudio", [](QQmlEngine *, QJSEngine *) -> QObject * { return new pw::PulseConstants; });
        qmlRegisterSingletonType<pw::AudioIcon>(uri, 1, 0, "AudioIcon", [](QQmlEngine *, QJSEngine *) -> QObject * { return new pw::AudioIcon; });
    }
};

#include "plugin.moc"
