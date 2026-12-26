#pragma once
#include <windows.h>

namespace ChanhIME {

class InputInjector {
public:
    // Sentinel value stamped on every synthetic event so our own hook ignores them.
    static const ULONG_PTR MAGIC_EXTRA_INFO = 0x1234;

    // Narrow No-Break Space (U+202F) used to break browser/Excel autocomplete selection.
    static constexpr wchar_t DUMMY_CHAR = 0x202F;

    // Build the SendInput sequence for ReplaceText into outInputs (returns number of INPUTs written).
    static int BuildReplaceTextInputs(int backspaceCount, const wchar_t* newText, int newTextLen,
                                      WORD trailingVk, bool trailingExtended,
                                      INPUT* outInputs, int maxInputs);

    // Replace text at the current caret position.
    // Sends: [optional U+202F dummy] + [backspaceCount x VK_BACK] + [newText characters] + [optional trailingVk]
    // all in a single SendInput call to prevent Chrome autocomplete races.
    static void ReplaceText(int backspaceCount, const wchar_t* newText, int newTextLen,
                            WORD trailingVk = 0, bool trailingExtended = false);
};

} // namespace ChanhIME
