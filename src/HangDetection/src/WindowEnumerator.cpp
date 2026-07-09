#include "pch.h"
#include "WindowEnumerator.h"

namespace HangDetection {

std::vector<WindowInfo> WindowEnumerator::GetTopLevel(DWORD pid)
{
    struct Ctx { DWORD pid; std::vector<WindowInfo>* out; };
    std::vector<WindowInfo> result;
    Ctx ctx{ pid, &result };

    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
        auto& [targetPid, pOut] = *reinterpret_cast<Ctx*>(lp);

        DWORD ownerPid = 0;
        GetWindowThreadProcessId(hwnd, &ownerPid);
        if (ownerPid != targetPid)     return TRUE;
        if (!IsWindowVisible(hwnd))    return TRUE;
        if (GetWindow(hwnd, GW_OWNER)) return TRUE;  // skip dialogs / owned windows

        wchar_t title[256]{};
        GetWindowTextW(hwnd, title, 256);
        pOut->push_back({ hwnd, title });
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    return result;
}

} // namespace HangDetection
