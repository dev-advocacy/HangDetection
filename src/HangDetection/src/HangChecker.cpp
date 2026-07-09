#include "pch.h"
#include "HangChecker.h"

namespace HangDetection {

HangChecker::HangChecker(HangMethod method,
                         std::chrono::milliseconds probeTimeout)
    : m_method(method)
    , m_probeTimeout(probeTimeout)
{}

bool HangChecker::IsHung(HWND hwnd) const noexcept
{
    if (m_method == HangMethod::Builtin)
        return IsHungAppWindow(hwnd) != FALSE;

    // Probe: send a harmless WM_NULL and wait for the window to process it.
    DWORD_PTR result = 0;
    LRESULT   lr = SendMessageTimeoutW(
        hwnd, WM_NULL, 0, 0,
        SMTO_ABORTIFHUNG | SMTO_BLOCK,
        static_cast<UINT>(m_probeTimeout.count()),
        &result);
    return lr == 0;   // 0 = timeout or error → window is hung
}

HangMethod HangChecker::Method() const noexcept
{
    return m_method;
}

std::chrono::milliseconds HangChecker::ProbeTimeout() const noexcept
{
    return m_probeTimeout;
}

} // namespace HangDetection
