# Hand-written plasma-windows recipe: installs the KWin and kscreenlocker
# D-Bus interface XML (+ CMake configs) that plasma-workspace requires.
# Source: craft/sources/pw-dbus-interfaces (srcDir set by scripts/craft-setup.ps1).
import info
from Blueprints.CraftPackageObject import CraftPackageObject


class subinfo(info.infoclass):
    def setTargets(self):
        self.svnTargets["6.7.4"] = ""
        self.defaultTarget = "6.7.4"
        self.description = "KWin/ScreenSaver D-Bus interface descriptions (plasma-windows)"

    def setDependencies(self):
        self.buildDependencies["virtual/base"] = None
        self.buildDependencies["kde/frameworks/extra-cmake-modules"] = None


class Package(CraftPackageObject.get("kde/plasma").pattern):
    def __init__(self, **kwargs):
        super().__init__(**kwargs)
