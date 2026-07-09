#pragma once
#include <windows.h>
#include <chrono>

namespace HangDetection {

// Selects the hang-detection strategy.
//
//  Builtin  – IsHungAppWindow()
//             Windows ghost mechanism: checks whether the thread owning the
//             window has not drained its message queue for > 5 000 ms.
//             Zero overhead; threshold is fixed by the OS.
//
//  Probe    – SendMessageTimeout(WM_NULL)
//             Injects a harmless message and waits up to probeTimeout ms.
//             Returns 0 (fail) if the message was never processed → hung.
//             Lets you choose your own threshold.
enum class HangMethod { Builtin, Probe };

class HangChecker {
public:
    explicit HangChecker(
        HangMethod                method       = HangMethod::Builtin,
        std::chrono::milliseconds probeTimeout = std::chrono::milliseconds{ 5'000 });

    // Returns true if hwnd is not responding.
    bool IsHung(HWND hwnd) const noexcept;

    HangMethod                Method()       const noexcept;
    std::chrono::milliseconds ProbeTimeout() const noexcept;

private:
    HangMethod                m_method;
    std::chrono::milliseconds m_probeTimeout;
};

} // namespace HangDetection
