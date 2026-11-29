# Hand-written plasma-windows recipe: installs only Breeze's wallpaper
# packages (Next). Building all of breeze pulls in KDecoration/KWin.
# Without an image wallpaper package the desktop's wallpaper never finishes
# loading, UiReady never fires and plasmashell never creates the panel
# (see docs/functionality-report.md 1.1).
import info
from Package.BinaryPackageBase import BinaryPackageBase


class subinfo(info.infoclass):
    def setTargets(self):
        ver = "6.7.4"
        url = f"https://download.kde.org/stable/plasma/{ver}/breeze-{ver}.tar.xz"
        self.targets[ver] = url
        self.targetDigestUrls[ver] = url + ".sha256"
        self.targetInstSrc[ver] = f"breeze-{ver}/wallpapers"
        # KDE_INSTALL_DATADIR on Windows is <prefix>/bin/data
        self.targetInstallPath[ver] = "bin/data/wallpapers"
        self.defaultTarget = ver
        self.description = "Breeze wallpapers (plasma-windows)"

    def setDependencies(self):
        self.runtimeDependencies["virtual/base"] = None


class Package(BinaryPackageBase):
    def __init__(self, **kwargs):
        super().__init__(**kwargs)
