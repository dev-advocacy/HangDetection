#pragma once
#include "HangChecker.h"
#include "DumpWriter.h"
#include <filesystem>
#include <string>
#include <windows.h>

namespace HangDetection {

struct MonitorOptions {
    std::chrono::milliseconds pollInterval{       std::chrono::milliseconds{ 1'000 } };
    std::chrono::milliseconds probeTimeout{       std::chrono::milliseconds{ 5'000 } };
    HangMethod                hangMethod{         HangMethod::Builtin };
    int                       consecutiveRequired{ 3 };
    int                       maxDumps{            1 };
    std::filesystem::path     outputDir;
};

// Orchestrates the polling loop for a single monitored process.
// Call Run() to start blocking monitoring.
class HangMonitor {
public:
    HangMonitor(DWORD pid, std::wstring processName, MonitorOptions options);

    void Run();

private:
    bool IsAlive()  const noexcept;
    void Tick();

    DWORD          m_pid;
    std::wstring   m_processName;
    MonitorOptions m_options;
    HangChecker    m_checker;
    DumpWriter     m_writer;
    int            m_consecutiveHangs{ 0 };
    int            m_dumpsWritten{ 0 };
};

} // namespace HangDetection
