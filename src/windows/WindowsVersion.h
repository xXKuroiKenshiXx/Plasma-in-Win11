// WindowsVersion - centralized Windows version/build detection.
// Plain Win32 (no Qt) so it can be used by plasma patches and the C tools.
#pragma once

namespace WindowsCompat {

enum class Release {
    Unknown,
    Older,          // anything before Windows 10
    Windows10,      // builds 10240..21999
    Windows11_21H2, // 22000
    Windows11_22H2, // 22621
    Windows11_23H2, // 22631
    Windows11_24H2, // 26100
    Windows11_25H2, // 26200
    Windows11_Newer // > 26200
};

enum class Feature {
    DwmCloaking,            // DWMWA_CLOAKED (Win8+)
    DwmWindowCornerPreference, // DWMWA_WINDOW_CORNER_PREFERENCE (22000+)
    DwmBorderColor,         // DWMWA_BORDER_COLOR (22000+)
    DwmSystemBackdropType,  // DWMWA_SYSTEMBACKDROP_TYPE (22621+)
    DwmImmersiveDarkMode    // DWMWA_IMMERSIVE_DARK_MODE = 20 (19041+)
};

struct Version {
    unsigned long major = 0;
    unsigned long minor = 0;
    unsigned long build = 0;
    unsigned long ubr = 0; // update build revision (e.g. 26100.<ubr>)
};

class WindowsVersion {
public:
    // Real version via RtlGetVersion (not affected by manifest shimming).
    static Version current();
    static unsigned long buildNumber();
    static Release release();
    static bool isWindows11();
    static bool supportsFeature(Feature feature);
    static const char *releaseName(Release release);

    // Pure helpers, exposed for tests.
    static Release releaseForBuild(unsigned long major, unsigned long build);
    static bool buildSupports(unsigned long build, Feature feature);
};

} // namespace WindowsCompat
