#include "WindowsVersion.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace WindowsCompat {

namespace {
using RtlGetVersionFn = LONG(WINAPI *)(PRTL_OSVERSIONINFOW);

unsigned long readUbr()
{
    DWORD ubr = 0;
    DWORD size = sizeof(ubr);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"UBR",
                     RRF_RT_REG_DWORD, nullptr, &ubr, &size) != ERROR_SUCCESS) {
        return 0;
    }
    return ubr;
}

Version detect()
{
    Version v;
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    auto fn = ntdll ? reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion")) : nullptr;
    if (fn) {
        RTL_OSVERSIONINFOW info = {};
        info.dwOSVersionInfoSize = sizeof(info);
        if (fn(&info) == 0) {
            v.major = info.dwMajorVersion;
            v.minor = info.dwMinorVersion;
            v.build = info.dwBuildNumber;
        }
    }
    v.ubr = readUbr();
    return v;
}
} // namespace

Version WindowsVersion::current()
{
    static const Version cached = detect();
    return cached;
}

unsigned long WindowsVersion::buildNumber()
{
    return current().build;
}

Release WindowsVersion::releaseForBuild(unsigned long major, unsigned long build)
{
    if (major == 0)
        return Release::Unknown;
    if (major < 10)
        return Release::Older;
    // Windows 11 still reports major 10; the build number is the only reliable signal.
    if (build < 22000)
        return Release::Windows10;
    if (build < 22621)
        return Release::Windows11_21H2;
    if (build < 22631)
        return Release::Windows11_22H2;
    if (build < 26100)
        return Release::Windows11_23H2; // includes 22635+ insider/Moment builds on the 23H2 base
    if (build < 26200)
        return Release::Windows11_24H2;
    if (build < 26300)
        return Release::Windows11_25H2;
    return Release::Windows11_Newer;
}

Release WindowsVersion::release()
{
    const Version v = current();
    return releaseForBuild(v.major, v.build);
}

bool WindowsVersion::isWindows11()
{
    const Version v = current();
    return v.major >= 10 && v.build >= 22000;
}

bool WindowsVersion::buildSupports(unsigned long build, Feature feature)
{
    switch (feature) {
    case Feature::DwmCloaking:
        return build >= 9200;
    case Feature::DwmImmersiveDarkMode:
        return build >= 19041;
    case Feature::DwmWindowCornerPreference:
    case Feature::DwmBorderColor:
        return build >= 22000;
    case Feature::DwmSystemBackdropType:
        return build >= 22621;
    }
    return false;
}

bool WindowsVersion::supportsFeature(Feature feature)
{
    const Version v = current();
    return v.major >= 10 && buildSupports(v.build, feature);
}

const char *WindowsVersion::releaseName(Release r)
{
    switch (r) {
    case Release::Unknown: return "Unknown";
    case Release::Older: return "Pre-Windows 10";
    case Release::Windows10: return "Windows 10";
    case Release::Windows11_21H2: return "Windows 11 21H2";
    case Release::Windows11_22H2: return "Windows 11 22H2";
    case Release::Windows11_23H2: return "Windows 11 23H2";
    case Release::Windows11_24H2: return "Windows 11 24H2";
    case Release::Windows11_25H2: return "Windows 11 25H2";
    case Release::Windows11_Newer: return "Windows 11 (newer than 25H2)";
    }
    return "Unknown";
}

} // namespace WindowsCompat
