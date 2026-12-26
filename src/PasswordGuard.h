#pragma once
#include <windows.h>

namespace Chanh {

// Lightweight off-hook STA UI Automation guard that detects focused password fields
// (UIA_IsPasswordPropertyId) via EVENT_OBJECT_FOCUS. 100% offline: zero URL polling,
// zero browser site queries, zero network usage.
class PasswordGuard {
public:
    static void Start();
    static void Stop();

    static void SetEnabled(bool enabled);
    static bool IsEnabled();

    // Non-blocking atomic query safe to call inside WH_KEYBOARD_LL.
    // Returns false immediately when disabled.
    static bool IsPasswordFocused();

    // Notifies the background STA worker that focus moved (called from EVENT_OBJECT_FOCUS).
    static void PollFocus(HWND hwnd, LONG idObject, LONG idChild);
};

} // namespace Chanh
