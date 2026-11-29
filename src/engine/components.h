// components.h - the programs a Plasma session is made of, one at a time:
// open, restart or stop each from the control panel.
#pragma once

#include "core.h"

#include <string>
#include <vector>

namespace pw {

struct Component {
    std::wstring id;       // stable key used by the app
    std::wstring exe;      // in <root>\bin
    std::wstring args;     // arguments when (re)started
    std::wstring title;    // English UI string (translate with T())
    bool service;          // background part of the session (restart/stop) or an app (open)
};

const std::vector<Component> &Components();

bool ComponentRunning(const std::wstring &root, const std::wstring &id);
bool StartComponent(const std::wstring &root, const std::wstring &id, const Log &log);
void StopComponent(const std::wstring &root, const std::wstring &id, const Log &log);
bool RestartComponent(const std::wstring &root, const std::wstring &id, const Log &log);

// Windows Security "Controlled folder access" blocks unknown programs from
// writing to Documents, Pictures, Desktop... (Dolphin copies, screenshots).
bool FolderProtectionOn();
// Adds the Plasma programs to its allowed apps (asks for administrator
// rights once). Does not turn the protection off.
bool AllowInWindowsSecurity(const std::wstring &root, const Log &log);

} // namespace pw
