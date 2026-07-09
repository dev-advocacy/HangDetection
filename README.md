# HangDetection

`HangDetection` is a small C++20 Win32 sample that detects unresponsive GUI applications and writes a dump for hang/deadlock analysis.

The repository contains two projects:

- `HangDetection`: command-line monitor that detects a hung Win32 window and writes a dump.
- `HangSimulator`: Win32 GUI test application that exposes several reproducible hang scenarios.

## Requirements

- Windows
- Visual Studio 2022 Professional
- MSVC toolset installed with C++ desktop workload
- C++20
- vcpkg integration from Visual Studio

The project uses vcpkg manifest mode and depends on:

- `wil` — Windows Implementation Library

The vcpkg configuration is pinned by `vcpkg.json` and configured through `Directory.Build.props`.

## Build

From a Visual Studio Developer PowerShell or Developer Command Prompt:

```powershell
msbuild HangDetection.sln /p:Configuration=Debug /p:Platform=x64
```

Or build the solution directly from Visual Studio.

Output binaries are generated under:

```text
x64\Debug\
```

## Running the simulator

Start the simulator:

```powershell
.\x64\Debug\HangSimulator.exe
```

The simulator displays buttons for multiple hang scenarios.

## Running HangDetection

Basic syntax:

```powershell
.\x64\Debug\HangDetection.exe <pid | process-name.exe> [options]
```

Example using a PID:

```powershell
.\x64\Debug\HangDetection.exe 39196 -n 10 -o C:\temp
```

Example using a process name:

```powershell
.\x64\Debug\HangDetection.exe HangSimulator.exe -n 3 -o C:\temp
```

### Options

| Option | Description | Default |
| --- | --- | --- |
| `-n <n>` | Number of consecutive hang readings required before writing a dump | `3` |
| `-p <ms>` | Poll interval in milliseconds | `1000` |
| `-o <dir>` | Output directory for dumps | Current directory |
| `-d <n>` | Maximum number of dumps to write | `1` |
| `-m` | Use `SendMessageTimeout(WM_NULL)` probing instead of `IsHungAppWindow` | Disabled |
| `-t <ms>` | Probe timeout used with `-m` | `5000` |

Important: options must be passed after the target process and must be separated from their values.

Valid:

```powershell
.\HangDetection.exe 39196 -n 10 -o C:\temp
```

## Hang detection behavior

`HangDetection` monitors visible top-level windows belonging to the target process.

It supports two detection methods:

1. `IsHungAppWindow`
   - Default method.
   - Uses the Windows built-in hung-window heuristic.

2. `SendMessageTimeout(WM_NULL)`
   - Enabled with `-m`.
   - Sends a harmless message to the target window and treats timeout/failure as a hang.

Only Win32 GUI applications with visible top-level windows are supported.

## Simulator scenarios

### UI-thread hang scenarios

These scenarios directly block the UI thread/message loop:

- `Sleep(INFINITE)` inside the `WM_COMMAND` handler
- Infinite CPU spin loop inside the `WM_COMMAND` handler
- `WaitForSingleObject` on a non-signaled event
- Cross-thread `SendMessage` deadlock between UI and worker thread

Expected result:

- The simulator window becomes unresponsive.
- `HangDetection` detects the hang.
- A dump is written after the configured number of consecutive readings.

### Background deadlock scenarios

These scenarios create worker-thread deadlocks and then block the UI thread waiting on one deadlocked worker so they are detectable by `HangDetection`:

- Mutex lock-order inversion between two worker threads
- `CRITICAL_SECTION` lock-order inversion between two worker threads

Expected dump shape:

```text
UI thread
  waits on deadlocked worker

Worker A
  owns resource 1
  waits on resource 2

Worker B
  owns resource 2
  waits on resource 1
```

## Dump type

`HangDetection` writes a full user-mode dump suitable for hang and deadlock analysis.

The dump includes:

- Full committed memory
- Handle data
- Thread information
- Process/thread data
- Full memory region information
- Unloaded module information

This is intentionally larger than a small minidump, but it is more useful for debugging deadlocks and synchronization issues.

## Analyzing dumps with WinDbg

Open the generated `.dmp` file in WinDbg and run:

```text
!analyze -v -hang
```

Then inspect all thread stacks:

```text
~* k
```

For mutex deadlocks, look for worker threads blocked in APIs such as:

```text
WaitForSingleObject
NtWaitForSingleObject
```

For `CRITICAL_SECTION` deadlocks, look for stacks involving:

```text
EnterCriticalSection
RtlEnterCriticalSection
RtlpWaitForCriticalSection
ZwWaitForKeyedEvent
```

For UI hangs, look for the main/UI thread blocked in the selected scenario function from `HangScenarios`.

## Troubleshooting

### `wil/resource.h` cannot be found

Ensure vcpkg manifest restore is enabled and the solution is built with the configured Visual Studio/vcpkg setup.

The project uses `Directory.Build.props` to enable vcpkg manifest mode and point vcpkg to the Visual Studio 2022 Professional installation.

### vcpkg cannot find Visual Studio

Verify that this path exists:

```text
C:\Program Files\Microsoft Visual Studio\2022\Professional
```

Also verify that the C++ toolset is installed under:

```text
C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Tools\MSVC
```

### `LNK1168` when building `HangSimulator.exe`

The simulator is probably still running. Close it or kill it:

```powershell
Get-Process HangSimulator -ErrorAction SilentlyContinue | Stop-Process -Force
```

Then rebuild.

## Project layout

```text
HangDetection.sln
Directory.Build.props
vcpkg.json
triplets\x64-windows.cmake
src\HangDetection\
  HangDetection.vcxproj
  src\
    main.cpp
    HangMonitor.cpp
    HangChecker.cpp
    DumpWriter.cpp
src\HangSimulator\
  HangSimulator.vcxproj
  src\
    main.cpp
    HangScenarios.cpp
```

## Notes

This sample is intended for educational and diagnostic purposes. It demonstrates how GUI hangs can be detected externally and how dumps can be captured for post-mortem analysis.
