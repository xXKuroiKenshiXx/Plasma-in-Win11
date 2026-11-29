# Hand-written plasma-windows recipe. Kvantum: SVG-based Qt widget style
# and its theme manager; most KDE "dots" ship a Kvantum theme. Optional in
# KDE (not part of Plasma), included so such themes work out of the box.
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / ".pwlib"))
from pwpin import patches_for  # noqa: E402
import info
from Package.CMakePackageBase import CMakePackageBase
from Utils import CraftHash


class subinfo(info.infoclass):
    def setTargets(self):
        ver = "1.1.9"
        self.targets[ver] = f"https://github.com/tsujan/Kvantum/releases/download/V{ver}/Kvantum-{ver}.tar.xz"
        self.targetDigests[ver] = (["a9ca7d108b73e932227c10e435dc6c46b53306d752a8720f91813039770513df"], CraftHash.HashAlgorithm.SHA256)
        self.targetInstSrc[ver] = f"Kvantum-{ver}/Kvantum"
        self.patchToApply[ver] = patches_for("kvantum")
        self.defaultTarget = ver
        self.description = "Kvantum Qt style engine (plasma-windows)"

    def setDependencies(self):
        self.buildDependencies["virtual/base"] = None
        self.buildDependencies["kde/frameworks/extra-cmake-modules"] = None
        self.runtimeDependencies["libs/qt/qtbase"] = None
        self.runtimeDependencies["libs/qt/qtsvg"] = None
        self.runtimeDependencies["libs/qt/qttools"] = None
        self.runtimeDependencies["kde/frameworks/tier1/kwindowsystem"] = None


class Package(CMakePackageBase):
    def __init__(self, **kwargs):
        super().__init__(**kwargs)
        self.subinfo.options.configure.args += ["-DENABLE_QT5=OFF"]
