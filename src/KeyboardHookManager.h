#pragma once
#include <windows.h>
#include "InputInjector.h"

namespace ChanhIME {

// ---------------------------------------------------------------------------
// HookKeyEventArgs – passed to key-event callbacks.
// ---------------------------------------------------------------------------
struct HookKeyEventArgs {
    DWORD      keyCode;     // Virtual-key code (e.g. 'A', VK_BACK …)
    UINT       scanCode;    // Hardware scan code from KBDLLHOOKSTRUCT
    wchar_t    character;   // Optional pre-translated Unicode character (0 by default)
    ULONG_PTR  extraInfo;   // dwExtraInfo from the low-level hook
    bool       isExtended;  // True when LLKHF_EXTENDED is set on the hook event
    bool       handled;     // Set true by handler to suppress the keystroke
};

// ---------------------------------------------------------------------------
// InputHookManager
//
// Installs WH_KEYBOARD_LL and WH_MOUSE_LL hooks.
// Callbacks are raw function pointers – no std::function, no heap allocation.
// Typing keys are NOT debounced so held keys stay in sync with VikeyDriver.
// ---------------------------------------------------------------------------
class InputHookManager {
public:
    // Callback signatures.
    using KeyCallback   = void (*)(InputHookManager* sender, HookKeyEventArgs& e);
    using MouseCallback = void (*)(InputHookManager* sender);

    KeyCallback   KeyDown    = nullptr;
    KeyCallback   KeyUp      = nullptr;
    MouseCallback MouseClick = nullptr;

    InputHookManager();
    ~InputHookManager();

    // Stateless key-to-character translation using ToUnicodeEx(..., 0x4, foregroundHkl)
    // so dead-key state on international layouts is never corrupted.
    // Call only on key-down when character translation is actually needed (e.g. MacroManager).
    static wchar_t TranslateKeyChar(DWORD vk, UINT scanCode = 0);

private:
    HHOOK _kbHook;
    HHOOK _mouseHook;

    static LRESULT CALLBACK KbProc   (int nCode, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK MouseProc(int nCode, WPARAM wParam, LPARAM lParam);

    // Singleton pointer so static callbacks can reach the instance.
    static InputHookManager* s_instance;
};

} // namespace ChanhIME
