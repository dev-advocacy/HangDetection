#pragma once

// ── Win32 ─────────────────────────────────────────────────────────────────────
#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>
#include <psapi.h>

// ── WIL – Windows Implementation Library ─────────────────────────────────────
#include <wil/resource.h>       // wil::unique_handle, wil::unique_hfile
#include <wil/win32_helpers.h>

// ── STL ───────────────────────────────────────────────────────────────────────
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <thread>
#include <vector>

// ── Linker ────────────────────────────────────────────────────────────────────
#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "psapi.lib")
