// check.h - compatibility check before installing, and runtime integrity.
#pragma once

#include "core.h"

#include <string>
#include <vector>

namespace pw {

enum class CheckState { Ok, Warning, Failed };

struct CheckResult {
    std::wstring title;  // English UI string (translate with T())
    std::wstring detail; // what was found
    CheckState state;
};

// Can Plasma be installed into targetDir on this machine? Windows 11 x64,
// free space on the target drive, access to the GitHub release.
std::vector<CheckResult> CheckSystem(const std::wstring &targetDir);

// Does the runtime under root work from any folder? Every .exe/.dll in bin,
// plugins and qml finds its imports in the runtime or in Windows, and no
// config file carries buildRoot (skipped when empty). Problems are logged;
// returns their count.
int CheckRuntime(const std::wstring &root, const std::wstring &buildRoot, const Log &log);

} // namespace pw
