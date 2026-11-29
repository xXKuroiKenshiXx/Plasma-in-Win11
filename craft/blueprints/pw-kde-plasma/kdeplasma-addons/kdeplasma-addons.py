# Hand-written plasma-windows recipe (no stock Craft blueprint exists).
# kdeplasma-addons: the extra widgets every Plasma install ships (color
# picker, comic, dictionary, quick share, weather, media frame, ...).
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / ".pwlib"))
from pwpin import pin  # noqa: E402
import info
from Blueprints.CraftPackageObject import CraftPackageObject


class subinfo(info.infoclass):
    def setTargets(self):
        pin(self, "kdeplasma-addons", "6.7.4")
        self.description = "kdeplasma-addons (plasma-windows)"

    def setDependencies(self):
        self.buildDependencies["virtual/base"] = None
        self.buildDependencies["kde/frameworks/extra-cmake-modules"] = None
        self.runtimeDependencies["libs/qt/qtbase"] = None
        self.runtimeDependencies["libs/qt/qtdeclarative"] = None
        self.runtimeDependencies["kde/plasma/libplasma"] = None
        self.runtimeDependencies["kde/plasma/plasma5support"] = None
        self.runtimeDependencies["kde/plasma/plasma-workspace"] = None
        self.runtimeDependencies["kde/frameworks/tier3/kio"] = None
        self.runtimeDependencies["kde/frameworks/tier3/knewstuff"] = None
        self.runtimeDependencies["kde/frameworks/tier3/kcmutils"] = None
        self.runtimeDependencies["kde/frameworks/tier3/krunner"] = None
        self.runtimeDependencies["kde/frameworks/tier1/kholidays"] = None


class Package(CraftPackageObject.get("kde/plasma").pattern):
    def __init__(self, **kwargs):
        super().__init__(**kwargs)
        self.subinfo.options.configure.args += ["-DKF_IGNORE_PLATFORM_CHECK=ON", "-DBUILD_TESTING=OFF"]
