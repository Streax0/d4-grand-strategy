#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <string>
#include <fstream>

static HHOOK g_keyboard_hook = nullptr;
static HWND g_window = nullptr;
static HWND g_toolbar_button = nullptr;
static HWND g_democracy_window = nullptr;

static void open_parliament_panel();

static LRESULT CALLBACK parliament_button_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_LBUTTONUP) {
        open_parliament_panel();
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static BOOL CALLBACK enum_windows_proc(HWND window, LPARAM) {
    char title[256] = {};
    GetWindowTextA(window, title, sizeof(title));
    if (strcmp(title, "Democracy 4") == 0) {
        g_democracy_window = window;
        return FALSE;
    }
    return TRUE;
}

static void position_toolbar_button() {
    if (!g_democracy_window)
        EnumWindows(enum_windows_proc, 0);
    if (!g_democracy_window)
        return;

    RECT rect = {};
    GetWindowRect(g_democracy_window, &rect);
    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;
    if (width <= 0 || height <= 0)
        return;

    int button_width = 150;
    int button_height = 46;
    int left = rect.right - button_width - 128;
    int top = rect.top + 16;
    if (g_toolbar_button)
        SetWindowPos(g_toolbar_button, HWND_TOPMOST, left, top, button_width, button_height, SWP_NOACTIVATE);
}

static void ensure_toolbar_button() {
    if (g_toolbar_button)
        return;
    HINSTANCE instance = GetModuleHandleA("d4gse_overlay.dll");
    if (!instance)
        instance = GetModuleHandleA(nullptr);

    WNDCLASSA cls = {};
    cls.lpfnWndProc = parliament_button_proc;
    cls.hInstance = instance;
    cls.lpszClassName = "D4GSEParliamentToolbarButton";
    cls.hbrBackground = CreateSolidBrush(RGB(0, 120, 215));
    RegisterClassA(&cls);

    g_toolbar_button = CreateWindowExA(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        cls.lpszClassName,
        "PARLAMENT",
        WS_POPUP | WS_VISIBLE,
        0,
        0,
        150,
        46,
        nullptr,
        nullptr,
        instance,
        nullptr
    );
}

static void open_parliament_panel() {
    char panel[MAX_PATH] = {};
    GetEnvironmentVariableA("D4GSE_PANEL", panel, MAX_PATH);
    if (panel[0]) {
        ShellExecuteA(nullptr, "open", panel, nullptr, nullptr, SW_SHOWNORMAL);
    }
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_DESTROY:
            g_window = nullptr;
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT paint = {};
            HDC dc = BeginPaint(window, &paint);
            RECT rect = {};
            GetClientRect(window, &rect);
            HBRUSH background = CreateSolidBrush(RGB(15, 23, 42));
            FillRect(dc, &rect, background);
            DeleteObject(background);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(248, 250, 252));
            const char* title = "D4GSE - PARLAMENT";
            TextOutA(dc, 24, 20, title, static_cast<int>(strlen(title)));
            const char* hint = "F9: zamknij otwarte okno";
            TextOutA(dc, 24, 48, hint, static_cast<int>(strlen(hint)));
            EndPaint(window, &paint);
            return 0;
        }
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void toggle_window() {
    if (g_window) {
        DestroyWindow(g_window);
        g_window = nullptr;
        return;
    }

    HINSTANCE instance = GetModuleHandleA("d4gse_overlay.dll");
    if (!instance)
        instance = GetModuleHandleA(nullptr);

    WNDCLASSA cls = {};
    cls.lpfnWndProc = window_proc;
    cls.hInstance = instance;
    cls.lpszClassName = "D4GSEParliamentWindow";
    cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassA(&cls);

    g_window = CreateWindowExA(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        cls.lpszClassName,
        "D4GSE - Parlament",
        WS_POPUP | WS_VISIBLE,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        820,
        620,
        nullptr,
        nullptr,
        instance,
        nullptr
    );
}

static LRESULT CALLBACK keyboard_hook(int code, WPARAM wparam, LPARAM lparam) {
    if (code >= 0 && wparam == WM_KEYDOWN) {
        KBDLLHOOKSTRUCT* data = reinterpret_cast<KBDLLHOOKSTRUCT*>(lparam);
        if (data->vkCode == VK_F9)
            open_parliament_panel();
    }
    return CallNextHookEx(g_keyboard_hook, code, wparam, lparam);
}

static DWORD WINAPI hook_thread(LPVOID) {
    g_keyboard_hook = SetWindowsHookExA(WH_KEYBOARD_LL, keyboard_hook, GetModuleHandleA("d4gse_overlay.dll"), 0);
    ensure_toolbar_button();
    MSG message = {};
    DWORD last_position = 0;
    while (GetMessageA(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
        DWORD now = GetTickCount();
        if (now - last_position > 500) {
            position_toolbar_button();
            last_position = now;
        }
    }
    if (g_keyboard_hook)
        UnhookWindowsHookEx(g_keyboard_hook);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, hook_thread, nullptr, 0, nullptr);
        if (thread)
            CloseHandle(thread);
    }
    return TRUE;
}
