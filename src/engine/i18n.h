// User interface language for plasma-windows.exe.
//
// The launcher follows the Windows display language: Spanish when the
// user's UI language is Spanish, English otherwise. Source strings stay in
// English (they are also what goes into launcher.log); T() and TrLog()
// return the text to show.
#pragma once

#include <string>

namespace pw {

bool UiIsSpanish();

// Translated text for an English UI string (the string itself when there
// is no translation or the UI language is English).
const wchar_t *T(const wchar_t *en);

// Translates a log line: whole-line matches, then known prefixes (paths and
// numbers after them are kept), then known fragments.
std::wstring TrLog(const std::wstring &line);

} // namespace pw
