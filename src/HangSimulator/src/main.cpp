// HangSimulator – Win32 GUI application
// Exposes six hang scenarios to validate HangDetection's detection capabilities.
#include "pch.h"
#include "HangScenarios.h"

// ─────────────────────────────────────────────────────────────────────────────
// Constants
// ─────────────────────────────────────────────────────────────────────────────

static constexpr wchar_t kClassName[] = L"HangSimulatorWnd";
static HFONT gTextFont = nullptr;
static HFONT gHeaderFont = nullptr;

// Button command IDs
enum : WORD {
    ID_BTN_SLEEP    = 101,
    ID_BTN_SPIN     = 102,
    ID_BTN_WAIT     = 103,
    ID_BTN_SENDMSG  = 104,
    ID_BTN_MUTEX    = 105,
    ID_BTN_CS       = 106,
};

// Static control IDs
enum : WORD {
    IDC_HDR_UI  = 201,  // section header "UI-thread hangs"
    IDC_HDR_BG  = 202,  // section header "Background hangs"
    IDC_STATUS  = 203,
};

// Layout geometry
static constexpr int kMargin  = 20;
static constexpr int kInfoH   = 66;
static constexpr int kBtnH    = 48;
static constexpr int kBtnGap  = 10;
static constexpr int kHdrH    = 28;
static constexpr int kStatusH = 28;
static constexpr int kWinW    = 820;

// ─────────────────────────────────────────────────────────────────────────────
// Window procedure
// ─────────────────────────────────────────────────────────────────────────────

static HFONT CreateAppFont(LONG pointSize, LONG weight)
{
    HDC hdc = GetDC(nullptr);
    const int height = -MulDiv(pointSize, GetDeviceCaps(hdc, LOGPIXELSY), 72);
    ReleaseDC(nullptr, hdc);

    return CreateFontW(height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

static void ApplyFont(HWND hwnd, HFONT font)
{
    if (hwnd && font) {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

static HWND CreateLabel(HWND parent, WORD id, int x, int y, int w, int h,
                        const wchar_t* text, bool bold = false)
{
    HWND hw = CreateWindowExW(0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);

    ApplyFont(hw, bold ? gHeaderFont : gTextFont);
    return hw;
}

static HWND CreateButton(HWND parent, WORD id, int x, int y, int w, int h, const wchar_t* text)
{
    HWND hw = CreateWindowExW(0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER | BS_VCENTER,
        x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);

    ApplyFont(hw, gTextFont);
    return hw;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {

    case WM_CREATE: {
        int y = kMargin;

        gTextFont = CreateAppFont(10, FW_NORMAL);
        gHeaderFont = CreateAppFont(10, FW_SEMIBOLD);

        // ── Info strip ─────────────────────────────────────────────────────
        CreateLabel(hwnd, 0, kMargin, y, kWinW - 2*kMargin, kInfoH,
            L"Click a button to simulate a hang condition.\r\n"
            L"UI hangs block the message loop and are detected by HangDetection.\r\n"
            L"Background scenarios create worker deadlocks, then block the UI for capture.");
        y += kInfoH + 8;

        // ── Section: UI-thread hangs ───────────────────────────────────────
        CreateLabel(hwnd, IDC_HDR_UI, kMargin, y, kWinW - 2*kMargin, kHdrH,
            L"UI-thread hang scenarios — IsHungAppWindow / SendMessageTimeout", true);
        y += kHdrH + 6;

        struct { WORD id; const wchar_t* label; } uiBtns[] = {
            { ID_BTN_SLEEP,   L"[UI HANG]  Sleep(INFINITE) in WM_COMMAND handler" },
            { ID_BTN_SPIN,    L"[UI HANG]  Infinite CPU spin loop in WM_COMMAND handler" },
            { ID_BTN_WAIT,    L"[UI HANG]  WaitForSingleObject on non-signaled event" },
            { ID_BTN_SENDMSG, L"[UI HANG]  SendMessage cross-thread deadlock  (UI + worker)" },
        };
        for (const auto& b : uiBtns) {
            CreateButton(hwnd, b.id, kMargin, y, kWinW - 2*kMargin, kBtnH, b.label);
            y += kBtnH + kBtnGap;
        }

        y += 12;

        // ── Section: Background hangs ──────────────────────────────────────
        CreateLabel(hwnd, IDC_HDR_BG, kMargin, y, kWinW - 2*kMargin, kHdrH,
            L"Background deadlock scenarios — workers + UI thread hang", true);
        y += kHdrH + 6;

        struct { WORD id; const wchar_t* label; } bgBtns[] = {
            { ID_BTN_MUTEX, L"[BG + UI HANG]  Mutex deadlock – two workers, UI waits on worker" },
            { ID_BTN_CS,    L"[BG + UI HANG]  CRITICAL_SECTION deadlock – two workers, UI waits on worker" },
        };
        for (const auto& b : bgBtns) {
            CreateButton(hwnd, b.id, kMargin, y, kWinW - 2*kMargin, kBtnH, b.label);
            y += kBtnH + kBtnGap;
        }

        y += 12;

        // ── Status bar ─────────────────────────────────────────────────────
        CreateLabel(hwnd, IDC_STATUS, kMargin, y, kWinW - 2*kMargin, kStatusH,
            L"Status: ready");

        return 0;
    }

    case WM_COMMAND: {
        // All hang functions are called directly on the UI thread.
        // The UI-hang ones will not return; the BG ones return immediately.
        switch (LOWORD(wParam)) {
        case ID_BTN_SLEEP:    HangScenarios::MessageLoopSleep(hwnd);         break;
        case ID_BTN_SPIN:     HangScenarios::MessageLoopSpinLoop(hwnd);      break;
        case ID_BTN_WAIT:     HangScenarios::WaitSingleObjectHang(hwnd);     break;
        case ID_BTN_SENDMSG:  HangScenarios::SendMessageDeadlock(hwnd);      break;
        case ID_BTN_MUTEX:    HangScenarios::MutexDeadlock(hwnd);            break;
        case ID_BTN_CS:       HangScenarios::CriticalSectionDeadlock(hwnd);  break;
        }
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        // Make section headers look slightly different (bold text on dialog bg)
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetBkMode(hdc, TRANSPARENT);
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
    }

    case WM_DESTROY:
        DeleteObject(gHeaderFont);
        DeleteObject(gTextFont);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ─────────────────────────────────────────────────────────────────────────────
// Entry point
// ─────────────────────────────────────────────────────────────────────────────

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow)
{
    // Calculate window height from content
    constexpr int kClientH =
        kMargin + kInfoH + 8 +            // info strip
        kHdrH + 6 +                       // UI section header
        4 * (kBtnH + kBtnGap) +           // 4 UI-hang buttons
        12 +
        kHdrH + 6 +                       // BG section header
        2 * (kBtnH + kBtnGap) +           // 2 BG-hang buttons
        12 +
        kStatusH +                        // status label
        kMargin;

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc);

    // Compute total window size (client area + chrome)
    RECT rc{ 0, 0, kWinW, kClientH };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    HWND hwnd = CreateWindowExW(
        0,
        kClassName,
        L"HangSimulator – Win32 Hang Scenario Tester",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInst, nullptr);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
