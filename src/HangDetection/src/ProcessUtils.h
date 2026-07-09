#pragma once
#include <windows.h>
#include <optional>
#include <string>

namespace ProcessUtils {

// Enable SeDebugPrivilege so we can open processes owned by other users / SYSTEM.
bool EnableDebugPrivilege() noexcept;

// Find the first process whose image name (case-insensitive) matches exeName.
// exeName must include the extension, e.g. L"notepad.exe".
std::optional<DWORD> FindByName(std::wstring_view exeName);

// Return the filename stem (no path, no extension) of the process image.
std::wstring GetImageStem(DWORD pid);

} // namespace ProcessUtils
