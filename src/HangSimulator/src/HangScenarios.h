#pragma once
#include <windows.h>

// ─── HangScenarios ────────────────────────────────────────────────────────────
// Each function triggers a specific hang condition when called from the UI thread.
//
// ── UI-thread hangs (IsHungAppWindow → TRUE after ~5 s) ─────────────────────
//   The WM_COMMAND handler never returns → message loop is starved.
//   HangDetector (both Builtin and Probe modes) will detect these.
//
// ── Background-thread hangs ──────────────────────────────────────────────────
//   Worker threads deadlock; the UI message loop remains responsive.
//   HangDetector WON'T fire, but the deadlock is visible in the minidump
//   thread stacks (WinDbg: !analyze -v -deadlock, !locks, !threads).
// ─────────────────────────────────────────────────────────────────────────────

namespace HangScenarios {

// ── UI-thread hang scenarios ──────────────────────────────────────────────────

// Calls Sleep(INFINITE) inside the WM_COMMAND handler.
// Message queue is blocked. CPU usage: 0 %.
void MessageLoopSleep(HWND hwnd);

// Enters a volatile spin-loop inside the WM_COMMAND handler.
// Message queue is starved. CPU usage: 100 % (one core).
void MessageLoopSpinLoop(HWND hwnd);

// Calls WaitForSingleObject(INFINITE) on a manually created, non-signaled event.
// Message queue is blocked. Visible in dump as kernel wait on event object.
void WaitSingleObjectHang(HWND hwnd);

// Classic cross-thread SendMessage deadlock:
//   UI thread waits for a worker thread to finish (WaitForSingleObject).
//   Worker thread calls SendMessage back to the UI window.
//   SendMessage blocks until the WndProc processes it – but it can't
//   because the UI thread is stuck in WaitForSingleObject.
void SendMessageDeadlock(HWND hwnd);

// ── Background-thread hang scenarios ─────────────────────────────────────────

// Spawns two threads that deadlock via mutex order inversion:
//   Thread A  – acquires mutex1, waits for mutex2
//   Thread B  – acquires mutex2, waits for mutex1
// UI message loop stays alive. Visible in dump: WaitForSingleObject on mutex.
void MutexDeadlock(HWND hwnd);

// Same deadlock pattern using CRITICAL_SECTION instead of a kernel mutex.
// UI stays alive. Visible in dump: RtlpWaitForCriticalSection.
void CriticalSectionDeadlock(HWND hwnd);

} // namespace HangScenarios
