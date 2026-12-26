#include "KeyboardHookManager.h"

namespace ChanhIME {

// Static singleton pointer.
InputHookManager* InputHookManager::s_instance = nullptr;

// ---------------------------------------------------------------------------
// Construction / Destruction
// ---------------------------------------------------------------------------
InputHookManager::InputHookManager() {
    s_instance = this;

    _kbHook    = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc,    nullptr, 0);
    _mouseHook = SetWindowsHookExW(WH_MOUSE_LL,    MouseProc, nullptr, 0);
}

InputHookManager::~InputHookManager() {
    if (_kbHook)    { UnhookWindowsHookEx(_kbHook);    _kbHook    = nullptr; }
    if (_mouseHook) { UnhookWindowsHookEx(_mouseHook); _mouseHook = nullptr; }
    if (s_instance == this) s_instance = nullptr;
}

// ---------------------------------------------------------------------------
// Stateless Unicode translation via ToUnicodeEx(..., 0x4, foregroundHkl)
// Flag 0x4 (Windows 10 1607+) prevents mutating dead-key state.
// ---------------------------------------------------------------------------
wchar_t InputHookManager::TranslateKeyChar(DWORD vk, UINT scanCode) {
    BYTE keyState[256] = {};
    if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0)   keyState[VK_SHIFT]   = 0x80;
    if ((GetKeyState(VK_CAPITAL)    & 0x0001) != 0)   keyState[VK_CAPITAL] = 0x01;

    HWND fg = GetForegroundWindow();
    DWORD tid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    HKL hkl = GetKeyboardLayout(tid);

    UINT sc = scanCode ? scanCode : MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC, hkl);
    wchar_t buffer[4] = {};
    // Bit 2 (0x4): do not change keyboard state (preserves dead keys).
    int n = ToUnicodeEx(vk, sc, keyState, buffer, 4, 0x4, hkl);
    return (n > 0) ? buffer[0] : 0;
}

// ---------------------------------------------------------------------------
// Low-level keyboard hook procedure
// ---------------------------------------------------------------------------
LRESULT CALLBACK InputHookManager::KbProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode < 0 || !s_instance) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    KBDLLHOOKSTRUCT* kb = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
    if (kb->dwExtraInfo == InputInjector::MAGIC_EXTRA_INFO) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    bool isDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
    bool isUp   = (wParam == WM_KEYUP   || wParam == WM_SYSKEYUP);

    HookKeyEventArgs args;
    args.keyCode    = kb->vkCode;
    args.scanCode   = kb->scanCode;
    args.character  = 0;
    args.extraInfo  = kb->dwExtraInfo;
    args.isExtended = (kb->flags & LLKHF_EXTENDED) != 0;
    args.handled    = false;

    if (isDown) {
        if (s_instance->KeyDown) {
            s_instance->KeyDown(s_instance, args);
        }
    } else if (isUp) {
        if (s_instance->KeyUp) {
            s_instance->KeyUp(s_instance, args);
        }
    }

    if (args.handled) return 1; // suppress the keystroke
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Low-level mouse hook procedure
// ---------------------------------------------------------------------------
LRESULT CALLBACK InputHookManager::MouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0 && s_instance) {
        // Any mouse button press resets the engine and cancels pending modifier hotkeys.
        if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN ||
            wParam == WM_MBUTTONDOWN || wParam == WM_XBUTTONDOWN) {
            if (s_instance->MouseClick) {
                s_instance->MouseClick(s_instance);
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

} // namespace ChanhIME
