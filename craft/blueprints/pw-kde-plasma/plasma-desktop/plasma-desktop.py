# Hand-written plasma-windows recipe (no stock Craft blueprint exists).
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / ".pwlib"))
from pwpin import pin  # noqa: E402
import info
from Blueprints.CraftPackageObject import CraftPackageObject


class subinfo(info.infoclass):
    def setTargets(self):
        pin(self, "plasma-desktop", "6.7.4")
        self.description = "plasma-desktop (plasma-windows)"

    def setDependencies(self):
        self.buildDependencies["virtual/base"] = None
        self.buildDependencies["kde/frameworks/extra-cmake-modules"] = None
        self.runtimeDependencies["libs/qt/qtbase"] = None
        self.runtimeDependencies["libs/qt/qtdeclarative"] = None
        self.runtimeDependencies["libs/qt/qtsvg"] = None
        self.runtimeDependencies["kde/plasma/plasma-workspace"] = None
        self.runtimeDependencies["kde/plasma/libplasma"] = None
        self.runtimeDependencies["kde/plasma/plasma5support"] = None
        self.runtimeDependencies["kde/plasma/plasma-activities"] = None
        self.runtimeDependencies["kde/plasma/plasma-activities-stats"] = None
        self.runtimeDependencies["kde/frameworks/tier3/kcmutils"] = None
        self.runtimeDependencies["kde/frameworks/tier3/kio"] = None
        self.runtimeDependencies["kde/frameworks/tier3/knotifications"] = None
        self.runtimeDependencies["kde/frameworks/tier3/kglobalaccel"] = None
        self.runtimeDependencies["kde/frameworks/tier3/krunner"] = None
        self.runtimeDependencies["kde/frameworks/tier1/kirigami"] = None
        self.runtimeDependencies["kde/frameworks/tier3/kdeclarative"] = None
        self.runtimeDependencies["kde/frameworks/tier2/kpackage"] = None
        self.runtimeDependencies["kde/frameworks/tier3/ksvg"] = None
        # Kickoff imports org.kde.kirigamiaddons.components
        self.runtimeDependencies["kde/unreleased/kirigami-addons"] = None
        # Breeze application style and the Breeze color schemes (BreezeLight/Dark)
        self.runtimeDependencies["kde/plasma/breeze"] = None
        # file manager: folders open in Dolphin while Plasma replaces Explorer
        self.runtimeDependencies["kde/applications/dolphin"] = None
        # thumbnailers (wallpaper picker, folder view previews)
        self.runtimeDependencies["kde/kdenetwork/kio-extras"] = None
        # global shortcuts (Alt+F1 Kickoff, Alt+Space KRunner)
        self.runtimeDependencies["kde/plasma/kglobalacceld"] = None
        # KRunner window result list
        self.runtimeDependencies["kde/plasma/milou"] = None
        # customization pack: the extra widgets every Plasma ships, widget and
        # theme tools (plasmoidviewer, lookandfeelexplorer) and Kvantum themes
        self.runtimeDependencies["kde/plasma/kdeplasma-addons"] = None
        self.runtimeDependencies["kde/plasma/plasma-sdk"] = None
        self.runtimeDependencies["qt-apps/kvantum"] = None


class Package(CraftPackageObject.get("kde/plasma").pattern):
    def __init__(self, **kwargs):
        super().__init__(**kwargs)
