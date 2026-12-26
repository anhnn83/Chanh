#pragma once
#include <windows.h>
#include <functional>
#include <memory>
#include <string>
#include "InputInjector.h"
#include "KeyboardHookManager.h"

class VikeyDriver;

namespace Chanh {

struct KeyAction {
    bool handled = false;
    int backspaceCount = 0;
    std::wstring text;
    WORD trailingVk = 0;
    bool trailingExtended = false;
    bool languageChanged = false;
    bool isVietnamese = true;
};

class TelexEngine {
public:
    using LanguageCallback = std::function<void(bool vietnamese)>;

    TelexEngine();
    ~TelexEngine();

    // Pure engine step (does not call SendInput or GetAsyncKeyState).
    KeyAction ProcessKey(DWORD vk, bool shiftDown, bool capsOn, bool isExtended, double nowSeconds);

    void OnKeyDown(ChanhIME::InputHookManager* sender, ChanhIME::HookKeyEventArgs& e);
    void OnKeyUp(ChanhIME::InputHookManager* sender, ChanhIME::HookKeyEventArgs& e);
    void ResetFull();
    void ResetAfterShortcut(bool isCtrlOrWin);
    void ManualSwitch(double nowSeconds);
    void SetLanguage(int language);
    void SyncSettings();
    void SetLanguageCallback(LanguageCallback cb);
    bool IsVietnamese() const;

    // Non-Latin input language guard (CJK, etc.): bypasses Telex & auto-switch when active.
    static bool IsOtherInputLanguage(HKL hkl);
    static bool IsOtherInputLanguage();

private:
    VikeyDriver& Driver();
    void ApplySettingsToDriver();
    void ResetEnTracking();

    std::unique_ptr<VikeyDriver> _driver;
    LanguageCallback _onLanguageChanged;

    // EN-mode parity tracking (D51 ←/→ round-trip and _enAfterShortcut).
    int  _enNavOffset = 0;
    int  _enLetterCount = 0;
    bool _enHasPrev = false;
    bool _enAfterShortcut = false;
};

} // namespace Chanh
