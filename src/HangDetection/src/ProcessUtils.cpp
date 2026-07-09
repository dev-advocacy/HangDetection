#include "pch.h"
#include "ProcessUtils.h"

namespace fs = std::filesystem;

namespace ProcessUtils {

bool EnableDebugPrivilege() noexcept
{
    HANDLE hTokenRaw = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(),
                          TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
                          &hTokenRaw))
        return false;

    wil::unique_handle hToken{ hTokenRaw };

    LUID luid{};
    if (!LookupPrivilegeValueW(nullptr, SE_DEBUG_NAME, &luid))
        return false;

    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount           = 1;
    tp.Privileges[0].Luid       = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    return AdjustTokenPrivileges(hToken.get(), FALSE, &tp, sizeof(tp),
                                  nullptr, nullptr) &&
           GetLastError() != ERROR_NOT_ALL_ASSIGNED;
}

std::optional<DWORD> FindByName(std::wstring_view exeName)
{
    // CreateToolhelp32Snapshot returns INVALID_HANDLE_VALUE on failure.
    // wil::unique_hfile treats both NULL and INVALID_HANDLE_VALUE as empty.
    wil::unique_hfile hSnap{
        CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)
    };
    if (!hSnap) return std::nullopt;

    PROCESSENTRY32W pe{ .dwSize = sizeof(PROCESSENTRY32W) };
    if (!Process32FirstW(hSnap.get(), &pe)) return std::nullopt;

    do {
        if (_wcsicmp(pe.szExeFile, exeName.data()) == 0)
            return pe.th32ProcessID;
    } while (Process32NextW(hSnap.get(), &pe));

    return std::nullopt;
}

std::wstring GetImageStem(DWORD pid)
{
    // OpenProcess returns NULL on failure → wil::unique_handle is correct here.
    wil::unique_handle hProc{
        OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)
    };
    if (!hProc) return L"unknown";

    wchar_t path[MAX_PATH]{};
    DWORD   size = MAX_PATH;
    if (QueryFullProcessImageNameW(hProc.get(), 0, path, &size))
        return fs::path(path).stem().wstring();

    return L"unknown";
}

} // namespace ProcessUtils
