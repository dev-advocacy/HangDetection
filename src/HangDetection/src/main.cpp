// HangDetector – entry point
// Mirrors ProcDump -h: detects Win32 GUI application hangs and writes minidumps.
#include "pch.h"
#include "ProcessUtils.h"
#include "HangMonitor.h"

namespace fs = std::filesystem;

static void PrintUsage(const wchar_t* exe)
{
    std::wcout
        << L"HangDetector – Win32 GUI hang detector (mirrors ProcDump -h)\n\n"
           L"Usage:\n  "
        << exe
        << L" <pid | name.exe> [options]\n\n"
           L"Hang-detection:\n"
           L"  -t <ms>   Probe timeout in ms           (default: 5000, requires -m)\n"
           L"  -m        Use SendMessageTimeout instead of IsHungAppWindow\n\n"
           L"Trigger:\n"
           L"  -n <n>    Consecutive hang readings      (default: 3)\n"
           L"  -p <ms>   Poll interval in ms            (default: 1000)\n\n"
           L"Output:\n"
           L"  -o <dir>  Output directory               (default: current dir)\n"
           L"  -d <n>    Max dumps to write             (default: 1)\n\n"
           L"Notes:\n"
           L"  Only Win32 GUI applications (with visible windows) are supported.\n"
           L"  Open dumps in WinDbg with: !analyze -v -hang\n";
}

int wmain(int argc, wchar_t* argv[])
{
    if (argc < 2) { PrintUsage(argv[0]); return EXIT_FAILURE; }

    ProcessUtils::EnableDebugPrivilege(); // best-effort; non-fatal if denied

    // ── Resolve target ───────────────────────────────────────────────────────
    std::wstring target = argv[1];
    DWORD        pid    = 0;
    std::wstring name;

    const bool looksLikePid = std::ranges::all_of(target, ::iswdigit);
    if (looksLikePid) {
        pid  = static_cast<DWORD>(std::stoul(target));
        name = ProcessUtils::GetImageStem(pid);
        wil::unique_handle hTest{ OpenProcess(SYNCHRONIZE, FALSE, pid) };
        if (!hTest) {
            std::wcerr << std::format(L"[error] no process with PID {}.\n", pid);
            return EXIT_FAILURE;
        }
    } else {
        if (!target.ends_with(L".exe") && !target.ends_with(L".EXE"))
            target += L".exe";
        auto found = ProcessUtils::FindByName(target);
        if (!found) {
            std::wcerr << std::format(L"[error] process \"{}\" not found.\n", target);
            return EXIT_FAILURE;
        }
        pid  = *found;
        name = fs::path(target).stem().wstring();
    }

    // ── Parse options ────────────────────────────────────────────────────────
    HangDetection::MonitorOptions opts;
    opts.outputDir = fs::current_path();

    for (int i = 2; i < argc; ++i) {
        std::wstring_view a = argv[i];
        if      (a == L"-t" && i+1 < argc) opts.probeTimeout         = std::chrono::milliseconds(std::stol(argv[++i]));
        else if (a == L"-p" && i+1 < argc) opts.pollInterval          = std::chrono::milliseconds(std::stol(argv[++i]));
        else if (a == L"-n" && i+1 < argc) opts.consecutiveRequired   = std::stoi(argv[++i]);
        else if (a == L"-o" && i+1 < argc) opts.outputDir             = argv[++i];
        else if (a == L"-d" && i+1 < argc) opts.maxDumps              = std::stoi(argv[++i]);
        else if (a == L"-m")               opts.hangMethod            = HangDetection::HangMethod::Probe;
        else {
            std::wcerr << std::format(L"[error] unknown option: {}\n", a);
            PrintUsage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    fs::create_directories(opts.outputDir);

    HangDetection::HangMonitor monitor(pid, name, std::move(opts));
    monitor.Run();
    return EXIT_SUCCESS;
}
