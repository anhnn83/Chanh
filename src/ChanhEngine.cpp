#include "ChanhEngine.h"
#include "Driver.h"
#include "KeyMap.h"
#include <string>

// ---------------------------------------------------------------------------
// Global engine variables required by vikey_engine (Engine.h).
// 100% offline configuration: no telemetry, no Registry I/O.
// ---------------------------------------------------------------------------
int vLanguage = 1;
int vSwitchKeyStatus = 0;
int vCheckSpelling = 1;
int vUseModernOrthography = 1;
int vRestoreIfWrongSpelling = 1;
int vFixRecommendBrowser = 1;
int vUseSmartSwitchKey = 1;
int vOtherLanguage = 1;
int vAutoSwitchByTyping = 1;

// Chanh settings defined in main.cpp
extern bool g_normalizeTone;
extern bool g_shortcutW;
extern int  g_telexStyle;
extern bool g_autoSwitch;
extern bool g_smartSwitch;

namespace Chanh {

static bool IsLetterVk(DWORD vk) {
    return vk >= 'A' && vk <= 'Z';
}

static char16_t RawTypedChar(Uint16 key, bool shift) {
    if (key == KEY_RETURN || key == KEY_ENTER) return u'\n';
    return static_cast<char16_t>(keyCodeToCharacter(key | (shift ? CAPS_MASK : 0)));
}

bool TelexEngine::IsOtherInputLanguage(HKL hkl) {
    if (!hkl) return false;
    LANGID lang = LOWORD(reinterpret_cast<DWORD_PTR>(hkl));
    WORD primary = PRIMARYLANGID(lang);
    return !(primary == LANG_ENGLISH || primary == LANG_VIETNAMESE || primary == LANG_NEUTRAL);
}

bool TelexEngine::IsOtherInputLanguage() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD tid = GetWindowThreadProcessId(fg, nullptr);
    return IsOtherInputLanguage(GetKeyboardLayout(tid));
}

TelexEngine::TelexEngine() = default;

TelexEngine::~TelexEngine() = default;

VikeyDriver& TelexEngine::Driver() {
    if (!_driver) {
        _driver = std::make_unique<VikeyDriver>();
        _driver->pauseAfterManual = 5.0;
        ApplySettingsToDriver();
    }
    return *_driver;
}

void TelexEngine::ApplySettingsToDriver() {
    vUseModernOrthography = g_normalizeTone ? 1 : 0;
    if (g_telexStyle >= 0 && g_telexStyle <= 2) {
        vTelexStyle = g_telexStyle;
    } else {
        vTelexStyle = g_shortcutW ? 0 : 1;
    }
    vCheckSpelling = 1;
    vSetCheckSpelling();
    vRestoreIfWrongSpelling = 1;
    vTeencode = 1;
    vFixRecommendBrowser = 1;
    vUseSmartSwitchKey = g_smartSwitch ? 1 : 0;
    vOtherLanguage = 1;

    if (_driver) {
        _driver->autoSwitch = g_autoSwitch;
    }
    vAutoSwitchByTyping = g_autoSwitch ? 1 : 0;
}

void TelexEngine::ResetEnTracking() {
    _enNavOffset = 0;
    _enLetterCount = 0;
    _enHasPrev = false;
    _enAfterShortcut = false;
}

void TelexEngine::SyncSettings() {
    (void)Driver();
    ApplySettingsToDriver();
}

void TelexEngine::SetLanguageCallback(LanguageCallback cb) {
    _onLanguageChanged = std::move(cb);
}

bool TelexEngine::IsVietnamese() const {
    return _driver ? (_driver->language() == 1) : (vLanguage == 1);
}

void TelexEngine::ResetFull() {
    ResetEnTracking();
    if (_driver) {
        _driver->resetContext();
    }
}

void TelexEngine::ResetAfterShortcut(bool isCtrlOrWin) {
    ResetFull();
    _enAfterShortcut = isCtrlOrWin;
}

void TelexEngine::ManualSwitch(double nowSeconds) {
    ResetEnTracking();
    Driver().manualSwitch(nowSeconds);
}

void TelexEngine::SetLanguage(int language) {
    ResetEnTracking();
    Driver().setLanguage(language ? 1 : 0);
}

KeyAction TelexEngine::ProcessKey(DWORD vk, bool shiftDown, bool capsOn, bool isExtended, double nowSeconds) {
    KeyAction action;
    VikeyDriver& drv = Driver();
    action.isVietnamese = (drv.language() == 1);

    // Keys not modeled by vikey_engine that still terminate a word (e.g. numpad operators).
    if (vikey::unmodeledKeyEndsWord(vk)) {
        ResetFull();
        return action;
    }

    const Uint16 key = vikey::engineKey(vk);
    if (key == KEY_EMPTY) {
        return action;
    }

    const bool shift = shiftDown ^ (IsLetterVk(vk) && capsOn);

    // EN-mode parity: D51 ←/→ round-trip & _enAfterShortcut (matching Vikey Core.cpp:475-498).
    if (drv.language() == 0) {
        if ((key == KEY_LEFT || key == KEY_RIGHT) && !shiftDown) {
            if (key == KEY_LEFT && _enNavOffset == 0 && (_enLetterCount > 0 || _enHasPrev)) {
                _enNavOffset = -1;
                _enAfterShortcut = false;
                return action; // Pass-through; keep VikeyDriver's EN word intact for round-trip.
            }
            if (_enNavOffset < 0) {
                if (key == KEY_LEFT) {
                    _enNavOffset--;
                } else {
                    ++_enNavOffset; // Back at 0 restores active word (already preserved in drv).
                }
                return action;
            }
        }

        if (_enNavOffset < 0) {
            // Non-round-trip key while inside the word: invalidate EN word just like Core.cpp.
            _enNavOffset = 0;
            _enLetterCount = 0;
            _enHasPrev = false;
            _enAfterShortcut = false;
            (void)drv.press(KEY_LEFT, false, nowSeconds);
        }

        // Backspace at start of word right after Ctrl/Win shortcut (e.g. Ctrl+A -> Backspace):
        // keep enValid = true so the next typed word can still auto-switch.
        if (key == KEY_DELETE && _enLetterCount == 0 && _enAfterShortcut) {
            drv.resetContext();
            _enHasPrev = false;
            return action; // Pass-through Backspace; preserve _enAfterShortcut for repeated Backspace.
        }
    } else {
        _enNavOffset = 0;
        _enAfterShortcut = false;
    }

    const bool wasEnglish = (drv.language() == 0);
    VKEdit edit = drv.press(key, shift, nowSeconds);
    action.languageChanged = edit.languageChanged;
    action.isVietnamese = (drv.language() == 1);

    // Update EN-mode tracking to mirror VikeyDriver's internal buffer.
    if (drv.language() == 0) {
        if (!wasEnglish) {
            // Auto-switched VI -> EN
            _enNavOffset = 0;
            _enLetterCount = 0;
            _enAfterShortcut = false;
            _enHasPrev = (key == KEY_SPACE && vAutoSwitchRestoredCount > 0);
        } else if (IsLetterVk(vk)) {
            _enAfterShortcut = false;
            if (_enLetterCount < MAX_BUFF - 2) _enLetterCount++;
        } else if (key == KEY_DELETE) {
            if (!edit.text.empty()) {
                // Auto-fix Backspace undo restored the English keys
                _enLetterCount = static_cast<int>(edit.text.size());
                _enHasPrev = false;
                _enAfterShortcut = false;
            } else if (_enLetterCount > 0) {
                _enLetterCount--;
            } else {
                _enHasPrev = false;
            }
        } else {
            _enAfterShortcut = false;
            bool hadWord = (_enLetterCount > 0);
            _enLetterCount = 0;
            _enHasPrev = (key == KEY_SPACE && hadWord);
        }
    } else {
        ResetEnTracking();
    }

    // Optimize pass-through: if the edit only represents the original raw keystroke
    // (no deletion/rewrite/tone/auto-switch/undo), let Windows handle it naturally.
    bool isPassThrough = false;
    const char16_t rawCh = RawTypedChar(key, shift);
    if (key == KEY_DELETE) {
        isPassThrough = (edit.deleteCount <= 1 && edit.text.empty());
    } else if (edit.deleteCount == 0) {
        if (rawCh == 0) {
            isPassThrough = edit.text.empty();
        } else {
            isPassThrough = (edit.text.size() == 1 && edit.text[0] == rawCh);
        }
    }

    if (!isPassThrough) {
        action.handled = true;
        action.backspaceCount = edit.deleteCount;
        action.text.reserve(edit.text.size() + 1);
        for (char16_t ch : edit.text) {
            action.text.push_back(static_cast<wchar_t>(ch));
        }

        if (rawCh == 0 && key != KEY_DELETE) {
            if (vk == VK_TAB) {
                action.text.push_back(L'\t');
            } else {
                action.trailingVk = static_cast<WORD>(vk);
                action.trailingExtended = isExtended;
            }
        }
    }

    return action;
}

void TelexEngine::OnKeyDown(ChanhIME::InputHookManager* /*sender*/, ChanhIME::HookKeyEventArgs& e) {
    // Bypass Telex and Auto-switch when foreground window uses a non-Latin IME (CJK, etc.).
    if (vOtherLanguage && IsOtherInputLanguage()) {
        return;
    }

    const bool shiftDown = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    const bool capsOn = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
    const double nowSeconds = static_cast<double>(GetTickCount64()) / 1000.0;

    KeyAction action = ProcessKey(e.keyCode, shiftDown, capsOn, e.isExtended, nowSeconds);
    if (action.handled) {
        e.handled = true;
        ChanhIME::InputInjector::ReplaceText(
            action.backspaceCount,
            action.text.c_str(),
            static_cast<int>(action.text.size()),
            action.trailingVk,
            action.trailingExtended
        );
    }

    if (action.languageChanged && _onLanguageChanged) {
        _onLanguageChanged(action.isVietnamese);
    }
}

void TelexEngine::OnKeyUp(ChanhIME::InputHookManager* /*sender*/, ChanhIME::HookKeyEventArgs& /*e*/) {
    // VikeyDriver processes everything on key-down.
}

} // namespace Chanh
