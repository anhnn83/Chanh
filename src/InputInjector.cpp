#include "InputInjector.h"
#include "DataType.h"

// Buffer capacity for macro results up to 511 UTF-16 code units (down+up) + backspaces + dummy + trailing VK.
static constexpr int MAX_INPUTS = 1280;
static_assert(MAX_INPUTS >= 1280, "MAX_INPUTS must accommodate 511-char macro + dummy + backspaces + trailing VK");

namespace ChanhIME {

// ---------------------------------------------------------------------------
// Internal helper – fill an INPUT for a Unicode keydown/keyup pair.
// ---------------------------------------------------------------------------
static void FillUnicodeInput(INPUT* inp, wchar_t ch, DWORD flags) {
    inp->type           = INPUT_KEYBOARD;
    inp->ki.wVk         = 0;
    inp->ki.wScan       = (WORD)ch;
    inp->ki.dwFlags     = flags | KEYEVENTF_UNICODE;
    inp->ki.time        = 0;
    inp->ki.dwExtraInfo = InputInjector::MAGIC_EXTRA_INFO;
}

// ---------------------------------------------------------------------------
// Internal helper – fill an INPUT for a virtual-key keydown/keyup pair.
// Uses explicit LLKHF_EXTENDED propagation instead of guessing by VK code.
// ---------------------------------------------------------------------------
static void FillVkInput(INPUT* inp, WORD vk, DWORD flags, bool isExtended = false) {
    inp->type           = INPUT_KEYBOARD;
    inp->ki.wVk         = vk;
    inp->ki.wScan       = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    inp->ki.dwFlags     = flags | (isExtended ? KEYEVENTF_EXTENDEDKEY : 0);
    inp->ki.time        = 0;
    inp->ki.dwExtraInfo = InputInjector::MAGIC_EXTRA_INFO;
}

// ---------------------------------------------------------------------------
// BuildReplaceTextInputs – builds the atomic SendInput buffer.
// ---------------------------------------------------------------------------
int InputInjector::BuildReplaceTextInputs(int backspaceCount, const wchar_t* newText, int newTextLen,
                                          WORD trailingVk, bool trailingExtended,
                                          INPUT* outInputs, int maxInputs) {
    if (!outInputs || maxInputs <= 0) return 0;
    if (backspaceCount <= 0 && newTextLen <= 0 && trailingVk == 0) return 0;

    int idx = 0;

    // 1. U+202F dummy character to break browser/Excel autocomplete selection.
    // Guarded with backspaceCount > 0 && backspaceCount < MAX_BUFF - 1 (matching Vikey Core.cpp:421).
    bool useDummy = (backspaceCount > 0 && backspaceCount < MAX_BUFF - 1);
    if (useDummy && idx + 1 < maxInputs) {
        FillUnicodeInput(&outInputs[idx++], DUMMY_CHAR, 0);               // Dummy down
        FillUnicodeInput(&outInputs[idx++], DUMMY_CHAR, KEYEVENTF_KEYUP); // Dummy up
    }

    // 2. DELETION (Erase the dummy + the original characters)
    int totalBs = backspaceCount + (useDummy ? 1 : 0);
    for (int i = 0; i < totalBs && idx + 1 < maxInputs; i++) {
        FillVkInput(&outInputs[idx++], VK_BACK, 0, false);
        FillVkInput(&outInputs[idx++], VK_BACK, KEYEVENTF_KEYUP, false);
    }

    // 3. INSERTION (New Text)
    // Separate trailing L'\n' / L'\t' and send via VK_RETURN / VK_TAB instead of KEYEVENTF_UNICODE.
    WORD trailingSpecialVk = trailingVk;
    bool trailingSpecialExt = trailingExtended;
    int textLen = newTextLen;
    if (textLen > 0 && newText != nullptr && trailingSpecialVk == 0) {
        wchar_t lastCh = newText[textLen - 1];
        if (lastCh == L'\n') {
            trailingSpecialVk = VK_RETURN;
            trailingSpecialExt = false;
            textLen--;
        } else if (lastCh == L'\t') {
            trailingSpecialVk = VK_TAB;
            trailingSpecialExt = false;
            textLen--;
        }
    }

    for (int i = 0; i < textLen && idx + 1 < maxInputs; i++) {
        FillUnicodeInput(&outInputs[idx++], newText[i], 0);
        FillUnicodeInput(&outInputs[idx++], newText[i], KEYEVENTF_KEYUP);
    }

    if (trailingSpecialVk != 0 && idx + 1 < maxInputs) {
        FillVkInput(&outInputs[idx++], trailingSpecialVk, 0, trailingSpecialExt);
        FillVkInput(&outInputs[idx++], trailingSpecialVk, KEYEVENTF_KEYUP, trailingSpecialExt);
    }

    return idx;
}

// ---------------------------------------------------------------------------
// ReplaceText – the core batched injection.
// ---------------------------------------------------------------------------
void InputInjector::ReplaceText(int backspaceCount, const wchar_t* newText, int newTextLen,
                                WORD trailingVk, bool trailingExtended) {
    INPUT inputs[MAX_INPUTS];
    int idx = BuildReplaceTextInputs(backspaceCount, newText, newTextLen,
                                     trailingVk, trailingExtended, inputs, MAX_INPUTS);

    // 4. PURE ATOMIC INJECTION (Send everything in 1 tick)
    if (idx > 0) {
        SendInput((UINT)idx, inputs, sizeof(INPUT));
    }
}

} // namespace ChanhIME
