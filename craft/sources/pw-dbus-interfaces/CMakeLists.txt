# Installs the D-Bus interface descriptions plasma-workspace requires from
# KWin (KWinDBusInterface) and kscreenlocker (ScreenSaverDBusInterface),
# plus the StatusNotifierItem/Watcher XML kstatusnotifieritem only installs
# when built with D-Bus (USE_DBUS defaults to OFF on Windows and its D-Bus
# code does not build with MSVC), and KRunnerAppDBusInterface from
# plasma-workspace/krunner, which is not built on Windows.
# Neither project builds on Windows (DWM is the compositor; the lock screen
# is Windows'), but plasma-workspace only needs their XML to generate D-Bus
# client code. XML files are copied from kwin-6.7.4 / kscreenlocker-6.7.4;
# org.kde.kwin.VirtualKeyboard.xml was generated from kwin's
# src/virtualkeyboard_dbus.h with qdbuscpp2xml -A, as kwin's build does.
cmake_minimum_required(VERSION 3.16)
project(pw-dbus-interfaces VERSION 6.7.4 LANGUAGES NONE)

find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(CMakePackageConfigHelpers)

file(GLOB _xml "${CMAKE_CURRENT_SOURCE_DIR}/interfaces/*.xml")
install(FILES ${_xml} DESTINATION ${KDE_INSTALL_DBUSINTERFACEDIR})

foreach(_pkg KWinDBusInterface ScreenSaverDBusInterface KRunnerAppDBusInterface)
    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/${_pkg}Config.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/${_pkg}Config.cmake"
        INSTALL_DESTINATION ${KDE_INSTALL_CMAKEPACKAGEDIR}/${_pkg}
        PATH_VARS KDE_INSTALL_DBUSINTERFACEDIR)
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/${_pkg}ConfigVersion.cmake"
        VERSION ${PROJECT_VERSION} COMPATIBILITY AnyNewerVersion)
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/${_pkg}Config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/${_pkg}ConfigVersion.cmake"
        DESTINATION ${KDE_INSTALL_CMAKEPACKAGEDIR}/${_pkg})
endforeach()
