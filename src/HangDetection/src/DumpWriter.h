#pragma once
#include <windows.h>
#include <filesystem>
#include <optional>
#include <string>

namespace HangDetection {

// Writes a minidump of a target process to disk.
// The dump flags are tuned for hang analysis (thread stacks, handle table,
// memory layout) without storing raw heap pages — sufficient for
// WinDbg "!analyze -v -hang", yet significantly smaller than a full dump.
class DumpWriter {
public:
    explicit DumpWriter(std::filesystem::path outputDir);

    // Write a dump of pid and return its path, or std::nullopt on failure.
    std::optional<std::filesystem::path> Write(DWORD pid,
                                               std::wstring_view processName);

private:
    std::filesystem::path BuildPath(DWORD              pid,
                                    std::wstring_view  processName) const;

    std::filesystem::path m_outputDir;
    int                   m_sequence{ 0 };
};

} // namespace HangDetection
