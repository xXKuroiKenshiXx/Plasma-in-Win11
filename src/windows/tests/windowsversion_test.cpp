// Standalone test for WindowsVersion (no test framework, exit code = failures).
#include "../WindowsVersion.h"

#include <cstdio>

using namespace WindowsCompat;

static int failures = 0;

static void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

int main()
{
    check(WindowsVersion::releaseForBuild(0, 0) == Release::Unknown, "unknown");
    check(WindowsVersion::releaseForBuild(6, 9600) == Release::Older, "8.1");
    check(WindowsVersion::releaseForBuild(10, 19041) == Release::Windows10, "19041 -> Win10");
    check(WindowsVersion::releaseForBuild(10, 19044) == Release::Windows10, "LTSC 2021 -> Win10");
    check(WindowsVersion::releaseForBuild(10, 22000) == Release::Windows11_21H2, "22000");
    check(WindowsVersion::releaseForBuild(10, 22621) == Release::Windows11_22H2, "22621");
    check(WindowsVersion::releaseForBuild(10, 22631) == Release::Windows11_23H2, "22631");
    check(WindowsVersion::releaseForBuild(10, 26100) == Release::Windows11_24H2, "26100");
    check(WindowsVersion::releaseForBuild(10, 26200) == Release::Windows11_25H2, "26200");
    check(WindowsVersion::releaseForBuild(10, 27000) == Release::Windows11_Newer, "27000");

    check(!WindowsVersion::buildSupports(19041, Feature::DwmWindowCornerPreference), "no corners on 19041");
    check(WindowsVersion::buildSupports(22000, Feature::DwmWindowCornerPreference), "corners on 22000");
    check(!WindowsVersion::buildSupports(22000, Feature::DwmSystemBackdropType), "no backdrop on 22000");
    check(WindowsVersion::buildSupports(26100, Feature::DwmSystemBackdropType), "backdrop on 26100");
    check(WindowsVersion::buildSupports(19041, Feature::DwmCloaking), "cloaking on 19041");

    const Version v = WindowsVersion::current();
    check(v.major >= 10 && v.build > 0, "live detection returns a build");
    check(WindowsVersion::isWindows11() == (v.build >= 22000), "isWindows11 consistent");
    std::printf("Host: %lu.%lu.%lu.%lu = %s\n", v.major, v.minor, v.build, v.ubr,
                WindowsVersion::releaseName(WindowsVersion::release()));
    std::printf("%s (%d failures)\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
