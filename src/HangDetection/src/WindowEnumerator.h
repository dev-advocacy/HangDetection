#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace HangDetection {

struct WindowInfo {
    HWND         hwnd;
    std::wstring title;
};

// Enumerates top-level, visible, unowned windows belonging to a given PID.
// This is the same set ProcDump scans when checking for hangs.
class WindowEnumerator {
public:
    static std::vector<WindowInfo> GetTopLevel(DWORD pid);
};

} // namespace HangDetection
