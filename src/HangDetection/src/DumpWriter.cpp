#include "pch.h"
#include "DumpWriter.h"

namespace HangDetection {

// Full user-mode dump suited for hang/deadlock analysis:
//   • MiniDumpWithFullMemory        – all committed memory pages
//   • MiniDumpWithHandleData        – open handles and synchronization objects
//   • MiniDumpWithThreadInfo        – thread CPU time, priority, affinity
//   • MiniDumpWithProcessThreadData – thread TEB/PEB and stack-related data
//   • MiniDumpWithFullMemoryInfo    – memory region descriptors
//   • MiniDumpWithUnloadedModules   – recently unloaded modules
constexpr MINIDUMP_TYPE kHangDumpType = static_cast<MINIDUMP_TYPE>(
    MiniDumpWithFullMemory        |
    MiniDumpWithHandleData        |
    MiniDumpWithThreadInfo        |
    MiniDumpWithProcessThreadData |
    MiniDumpWithFullMemoryInfo    |
    MiniDumpWithUnloadedModules
);

DumpWriter::DumpWriter(std::filesystem::path outputDir)
    : m_outputDir(std::move(outputDir))
{}

std::optional<std::filesystem::path>
DumpWriter::Write(DWORD pid, std::wstring_view processName)
{
    ++m_sequence;
    auto path = BuildPath(pid, processName);

    // OpenProcess returns NULL on failure → wil::unique_handle is correct.
    wil::unique_handle hProc{
        OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid)
    };
    if (!hProc) {
        std::wcerr << std::format(
            L"[error] OpenProcess({}): {}\n", pid, GetLastError());
        return std::nullopt;
    }

    // CreateFileW returns INVALID_HANDLE_VALUE on failure → wil::unique_hfile.
    wil::unique_hfile hFile{
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)
    };
    if (!hFile) {
        std::wcerr << std::format(
            L"[error] CreateFile(\"{}\"): {}\n",
            path.wstring(), GetLastError());
        return std::nullopt;
    }

    BOOL ok = MiniDumpWriteDump(
        hProc.get(), pid, hFile.get(),
        kHangDumpType,
        nullptr, nullptr, nullptr);

    if (!ok) {
        std::wcerr << std::format(
            L"[error] MiniDumpWriteDump: {}\n", GetLastError());
        return std::nullopt;
    }

    std::wcout << std::format(L"[dump] written → \"{}\"\n", path.wstring());
    return path;
}

std::filesystem::path
DumpWriter::BuildPath(DWORD pid, std::wstring_view processName) const
{
    SYSTEMTIME st{};
    GetLocalTime(&st);

    auto filename = std::format(
        L"{}_{}_{:04}{:02}{:02}_{:02}{:02}{:02}_{}.dmp",
        processName, pid,
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond,
        m_sequence);

    return m_outputDir / filename;
}

} // namespace HangDetection
