#include "pch.h"
#include "HangMonitor.h"
#include "WindowEnumerator.h"

namespace HangDetection {

HangMonitor::HangMonitor(DWORD pid, std::wstring processName, MonitorOptions options)
    : m_pid(pid)
    , m_processName(std::move(processName))
    , m_options(std::move(options))
    , m_checker(m_options.hangMethod, m_options.probeTimeout)
    , m_writer(m_options.outputDir)
{}

void HangMonitor::Run()
{
    std::wcout << std::format(
        L"[info] monitoring PID {} ({})  poll={}ms  "
        L"probe-timeout={}ms  method={}\n",
        m_pid, m_processName,
        m_options.pollInterval.count(),
        m_options.probeTimeout.count(),
        m_checker.Method() == HangMethod::Builtin
            ? L"IsHungAppWindow"
            : L"SendMessageTimeout(WM_NULL)");

    while (m_dumpsWritten < m_options.maxDumps) {
        if (!IsAlive()) {
            std::wcout << L"[info] process has exited – stopping.\n";
            break;
        }
        Tick();
        std::this_thread::sleep_for(m_options.pollInterval);
    }

    std::wcout << std::format(
        L"[info] done – {} dump(s) written.\n", m_dumpsWritten);
}

bool HangMonitor::IsAlive() const noexcept
{
    wil::unique_handle h{ OpenProcess(SYNCHRONIZE, FALSE, m_pid) };
    if (!h) return false;
    return WaitForSingleObject(h.get(), 0) == WAIT_TIMEOUT;
}

void HangMonitor::Tick()
{
    auto windows = WindowEnumerator::GetTopLevel(m_pid);

    if (windows.empty()) {
        std::wcout << L"[warn] no visible top-level windows – "
                      L"only Win32 GUI applications are supported.\n";
        return;
    }

    bool anyHung = false;
    for (const auto& wi : windows) {
        if (m_checker.IsHung(wi.hwnd)) {
            anyHung = true;
            std::wcout << std::format(
                L"  [hang] HWND={:#010x}  title=\"{}\"\n",
                reinterpret_cast<uintptr_t>(wi.hwnd), wi.title);
        }
    }

    if (anyHung) {
        ++m_consecutiveHangs;
        std::wcout << std::format(
            L"[hang] consecutive={}/{}  (PID {})\n",
            m_consecutiveHangs, m_options.consecutiveRequired, m_pid);

        if (m_consecutiveHangs >= m_options.consecutiveRequired) {
            if (m_writer.Write(m_pid, m_processName))
                ++m_dumpsWritten;
            m_consecutiveHangs = 0;
        }
    } else if (m_consecutiveHangs > 0) {
        std::wcout << std::format(
            L"[info] process recovered after {} consecutive hang(s)\n",
            m_consecutiveHangs);
        m_consecutiveHangs = 0;
    }
}

} // namespace HangDetection
