"""Shared helper for the plasma-windows Craft overlay recipes.

pin() replaces versionInfo.setDefaultValues(): it registers exactly one
tarball target (the version from upstream-versions.json) and applies every
patch in patches/<component>/ in name order.
"""

from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
PATCHES = REPO / "patches"

KDE_URLS = {
    "frameworks": (
        "https://download.kde.org/stable/frameworks/{mm}/{name}-{v}.tar.xz",
        ".sha256",
    ),
    "plasma": (
        "https://download.kde.org/stable/plasma/{v}/{name}-{v}.tar.xz",
        ".sha256",
    ),
    # KDE Gear applications (Dolphin): YY.MM.patch
    "release-service": (
        "https://download.kde.org/stable/release-service/{v}/src/{name}-{v}.tar.xz",
        ".sha256",
    ),
}


def _series(version: str) -> str:
    major, minor = version.split(".")[:2]
    if int(major) >= 20:
        return "release-service"
    # Frameworks 6.x and Plasma 6.x share the major version; frameworks
    # minor numbers are >= 10 since KF 6.10, Plasma minors stay below 10.
    return "frameworks" if int(minor) >= 10 else "plasma"


def patches_for(component: str) -> list:
    folder = PATCHES / component
    if not folder.is_dir():
        return []
    return [(str(p), 1) for p in sorted(folder.glob("*.patch"))]


def pin(info, component: str, version: str, name: str = None) -> None:
    name = name or component
    url, digest = KDE_URLS[_series(version)]
    mm = ".".join(version.split(".")[:2])
    tarball = url.format(mm=mm, name=name, v=version)
    info.targets[version] = tarball
    info.targetDigestUrls[version] = tarball + digest
    info.targetInstSrc[version] = f"{name}-{version}"
    patches = patches_for(component)
    if patches:
        info.patchToApply[version] = patches
    info.defaultTarget = version


def stock_patch(stock_rel: str, name: str) -> str:
    """Absolute path of a patch shipped next to a stock Craft recipe."""
    from CraftCore import CraftCore

    return str(CraftCore.standardDirs.blueprintRoot() / "craft-blueprints-kde" / stock_rel / name)
