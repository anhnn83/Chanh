#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace Chanh {

enum class SwitchHotkey : int {
    CtrlShift = 0, // Ctrl + Shift (2-way, triggers on release)
    AltZ      = 1, // Alt + Z (triggers on key-down, repeat suppressed)
    CtrlSpace = 2, // Ctrl + Space (triggers on key-down, repeat suppressed)
    AltShift  = 3  // Alt + Shift (2-way, triggers on release)
};

constexpr int kSwitchHotkeyCount = 4;

const wchar_t* SwitchHotkeyLabel(SwitchHotkey hk);
SwitchHotkey ClampSwitchHotkey(int raw);

enum class HotkeyResult {
    None,
    TriggerToggle,      // Trigger language toggle, do NOT swallow event (modifier key-up)
    TriggerAndSwallow,  // Trigger language toggle AND swallow event (Alt+Z / Ctrl+Space down)
    SwallowOnly         // Swallow auto-repeat of held hotkey without toggling again
};

class SwitchHotkeyStateMachine {
public:
    static constexpr unsigned FLAG_SHIFT   = 1u;
    static constexpr unsigned FLAG_CONTROL = 2u;
    static constexpr unsigned FLAG_ALT     = 4u;
    static constexpr unsigned FLAG_WIN     = 8u;
    static constexpr unsigned FLAG_ALL     = FLAG_SHIFT | FLAG_CONTROL | FLAG_ALT | FLAG_WIN;

    void SetHotkey(SwitchHotkey hk);
    SwitchHotkey GetHotkey() const { return _hotkey; }

    static bool IsModifierVk(DWORD vk);
    static unsigned ModifierBitForVk(DWORD vk);
    static unsigned QueryHardwareModifierFlags();

    // Process a key event. currentModFlags reflects currently held modifiers (MOD_* bitmask).
    HotkeyResult OnKeyEvent(DWORD vk, bool isDown, unsigned currentModFlags);

    // Call on mouse click to cancel pending modifier-only hotkey (e.g. Ctrl+Shift+Click).
    void OnMouseClick();

    // Call on focus change / password field to clear pending state.
    void OnFocusChanged();

    void CancelModifierHotkey();

private:
    static bool IsModifierOnlyHotkey(SwitchHotkey hk);
    static unsigned ExpectedModifierMask(SwitchHotkey hk);
    static DWORD ExpectedKeyVk(SwitchHotkey hk);

    SwitchHotkey _hotkey = SwitchHotkey::CtrlShift;
    unsigned _flag = 0;
    unsigned _lastFlag = 0;
    bool _modifierChordUsed = false;
    DWORD _hotkeyVk = 0;
};

struct AppSettings {
    bool normalizeTone = true;
    int telexStyle = 0; // 0 = Telex (w = ư), 1 = Simple Telex 1 (w = w), 2 = Simple Telex 2
    bool autoSwitch = true;
    bool smartSwitch = true;
    bool passwordGuard = true;
    SwitchHotkey switchHotkey = SwitchHotkey::CtrlShift;
    bool rdpDefaultsSeeded = false;
    std::vector<unsigned char> smartSwitchData;

    bool ShortcutW() const { return telexStyle != 1; }
    void SetShortcutW(bool on) { telexStyle = on ? 0 : 1; }
};

std::wstring DefaultSettingsFilePath();
bool LoadSettingsFromFile(const std::wstring& path, AppSettings& outSettings);
bool SaveSettingsToFile(const std::wstring& path, const AppSettings& settings);

} // namespace Chanh
