#include "pch.h"
#include "HangScenarios.h"

namespace HangScenarios {

// ─────────────────────────────────────────────────────────────────────────────
// Helper
// ─────────────────────────────────────────────────────────────────────────────

static void SetStatus(HWND hwnd, const wchar_t* text)
{
    SetWindowTextW(hwnd, text);
}

// ─────────────────────────────────────────────────────────────────────────────
// UI-thread hang scenarios
// ─────────────────────────────────────────────────────────────────────────────

// ── 1. Sleep in message handler ──────────────────────────────────────────────
// The simplest hang: the main thread never returns from the WM_COMMAND handler.
// Detection: IsHungAppWindow() → TRUE after ~5 s (Windows ghost mechanism).
void MessageLoopSleep(HWND hwnd)
{
    SetStatus(hwnd, L"HangSimulator  [HUNG]  Sleep(INFINITE) in message handler");
    Sleep(INFINITE);    // message pump never resumes
}

// ── 2. Infinite CPU spin loop ─────────────────────────────────────────────────
// The main thread is alive and burning CPU but never dispatches messages.
// Detection: IsHungAppWindow() → TRUE (queue starvation, not kernel wait).
void MessageLoopSpinLoop(HWND hwnd)
{
    SetStatus(hwnd, L"HangSimulator  [HUNG]  Infinite CPU spin loop – 100% core");
    // volatile prevents the compiler from eliminating the loop.
    volatile bool spin = true;
    while (spin) { /* starve the message queue */ }
}

// ── 3. WaitForSingleObject on non-signaled event ──────────────────────────────
// Common real-world pattern: UI thread waits on a resource that is never ready.
// Detection: IsHungAppWindow() → TRUE.
// Dump shows: WaitForSingleObject → NtWaitForSingleObject (kernel wait).
void WaitSingleObjectHang(HWND hwnd)
{
    SetStatus(hwnd, L"HangSimulator  [HUNG]  WaitForSingleObject(non-signaled event)");
    // Manual-reset event, initially non-signaled – will never be set.
    HANDLE hEvent = CreateEventW(nullptr, /*manualReset=*/TRUE, /*initial=*/FALSE, nullptr);
    WaitForSingleObject(hEvent, INFINITE);  // blocks forever
    CloseHandle(hEvent);                    // unreachable
}

// ── 4. SendMessage cross-thread deadlock ─────────────────────────────────────
// Reproduction of the most common Win32 deadlock:
//   a) UI thread blocks inside WM_COMMAND waiting for a worker (WaitForSingleObject).
//   b) Worker calls SendMessage() back to the UI window.
//   c) SendMessage() is synchronous: it suspends the worker until WndProc processes
//      the message – but WndProc can't run because the UI thread is blocked in (a).
// Both threads wait forever → deadlock.
// Detection: IsHungAppWindow() → TRUE.
// Dump: UI thread in NtWaitForSingleObject; worker thread in NtUserMessageCall.
void SendMessageDeadlock(HWND hwnd)
{
    // Heap-allocated context (intentionally not freed – this is a permanent hang).
    struct Ctx { HWND hwnd; HANDLE hWorkerDone; };
    auto* ctx = new Ctx{ hwnd, CreateEventW(nullptr, FALSE, FALSE, nullptr) };

    HANDLE hThread = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);

        // Give the UI thread a moment to reach WaitForSingleObject.
        Sleep(300);

        // This SendMessage will block indefinitely:
        // the UI thread is stuck in WaitForSingleObject and cannot dispatch messages.
        SendMessageW(c->hwnd, WM_NULL, 0, 0);

        SetEvent(c->hWorkerDone);   // never reached
        return 0;
    }, ctx, 0, nullptr);
    CloseHandle(hThread);

    SetStatus(hwnd, L"HangSimulator  [HUNG]  SendMessage cross-thread deadlock");
    // UI thread waits for the worker; worker is stuck in SendMessage → deadlock.
    WaitForSingleObject(ctx->hWorkerDone, INFINITE);
}

// ─────────────────────────────────────────────────────────────────────────────
// Background-thread hang scenarios
// ─────────────────────────────────────────────────────────────────────────────

// ── 5. Mutex deadlock (two threads) ──────────────────────────────────────────
// Classic lock-order inversion:
//   Thread A – acquires mutex1, signals "A ready", waits for "B ready", tries mutex2.
//   Thread B – acquires mutex2, signals "B ready", waits for "A ready", tries mutex1.
// Both hold one mutex and wait for the other → deadlock.
// The UI thread is then blocked waiting for one of the deadlocked workers so
// HangDetection can detect the scenario through the unresponsive window.
// Dump shows: UI thread waiting on a worker; both workers waiting on opposing mutexes.
void MutexDeadlock(HWND hwnd)
{
    struct Ctx {
        HANDLE mutex1, mutex2;
        HANDLE readyA, readyB;  // auto-reset events: synchronize lock acquisition
    };
    auto* ctx = new Ctx{
        CreateMutexW(nullptr, FALSE, nullptr),
        CreateMutexW(nullptr, FALSE, nullptr),
        CreateEventW(nullptr, /*manualReset=*/FALSE, FALSE, nullptr),
        CreateEventW(nullptr, /*manualReset=*/FALSE, FALSE, nullptr),
    };

    // Thread A: lock mutex1 → signal A → wait for B → try mutex2 → DEADLOCK
    HANDLE hA = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        WaitForSingleObject(c->mutex1, INFINITE);
        SetEvent(c->readyA);                        // tell B that A has mutex1
        WaitForSingleObject(c->readyB, INFINITE);   // wait until B has mutex2
        WaitForSingleObject(c->mutex2, INFINITE);   // DEADLOCK – B holds mutex2
        return 0;
    }, ctx, 0, nullptr);

    // Thread B: lock mutex2 → signal B → wait for A → try mutex1 → DEADLOCK
    HANDLE hB = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        WaitForSingleObject(c->mutex2, INFINITE);
        SetEvent(c->readyB);                        // tell A that B has mutex2
        WaitForSingleObject(c->readyA, INFINITE);   // wait until A has mutex1
        WaitForSingleObject(c->mutex1, INFINITE);   // DEADLOCK – A holds mutex1
        return 0;
    }, ctx, 0, nullptr);
    CloseHandle(hB);

    SetStatus(hwnd, L"HangSimulator  [HUNG]  Mutex deadlock active – UI waiting on worker");
    WaitForSingleObject(hA, INFINITE);  // UI thread blocks too, making the window hang
    CloseHandle(hA);                    // unreachable
}

// ── 6. CRITICAL_SECTION deadlock (two threads) ───────────────────────────────
// Same lock-order inversion pattern as MutexDeadlock but using CRITICAL_SECTION.
// CRITICAL_SECTION is a lighter-weight, user-mode primitive (no kernel object
// unless contended). Under contention it falls back to a kernel event.
// The UI thread is then blocked waiting for one of the deadlocked workers so
// HangDetection can detect the scenario through the unresponsive window.
// Dump shows: UI thread waiting on a worker; both workers waiting on critical sections.
void CriticalSectionDeadlock(HWND hwnd)
{
    struct Ctx {
        CRITICAL_SECTION cs1, cs2;
        HANDLE readyA, readyB;
    };
    auto* ctx = new Ctx{};
    InitializeCriticalSection(&ctx->cs1);
    InitializeCriticalSection(&ctx->cs2);
    ctx->readyA = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    ctx->readyB = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    // Thread A: enter cs1 → signal A → wait for B → try cs2 → DEADLOCK
    HANDLE hA = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        EnterCriticalSection(&c->cs1);
        SetEvent(c->readyA);
        WaitForSingleObject(c->readyB, INFINITE);
        EnterCriticalSection(&c->cs2);  // DEADLOCK – B holds cs2
        return 0;
    }, ctx, 0, nullptr);

    // Thread B: enter cs2 → signal B → wait for A → try cs1 → DEADLOCK
    HANDLE hB = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        auto* c = static_cast<Ctx*>(p);
        EnterCriticalSection(&c->cs2);
        SetEvent(c->readyB);
        WaitForSingleObject(c->readyA, INFINITE);
        EnterCriticalSection(&c->cs1);  // DEADLOCK – A holds cs1
        return 0;
    }, ctx, 0, nullptr);
    CloseHandle(hB);

    SetStatus(hwnd, L"HangSimulator  [HUNG]  CRITICAL_SECTION deadlock – UI waiting on worker");
    WaitForSingleObject(hA, INFINITE);  // UI thread blocks too, making the window hang
    CloseHandle(hA);                    // unreachable
}

} // namespace HangScenarios
