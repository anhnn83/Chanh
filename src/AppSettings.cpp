#include "AppSettings.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace Chanh {

// ---------------------------------------------------------------------------
// SwitchHotkey helpers
// ---------------------------------------------------------------------------
const wchar_t* SwitchHotkeyLabel(SwitchHotkey hk) {
    switch (hk) {
        case SwitchHotkey::CtrlShift: return L"Ctrl + Shift";
        case SwitchHotkey::AltZ:      return L"Alt + Z";
        case SwitchHotkey::CtrlSpace: return L"Ctrl + Space";
        case SwitchHotkey::AltShift:  return L"Alt + Shift";
        default:                      return L"Ctrl + Shift";
    }
}

SwitchHotkey ClampSwitchHotkey(int raw) {
    if (raw < 0 || raw >= kSwitchHotkeyCount) return SwitchHotkey::CtrlShift;
    return static_cast<SwitchHotkey>(raw);
}

// ---------------------------------------------------------------------------
// SwitchHotkeyStateMachine
// ---------------------------------------------------------------------------
void SwitchHotkeyStateMachine::SetHotkey(SwitchHotkey hk) {
    _hotkey = hk;
    OnFocusChanged();
}

bool SwitchHotkeyStateMachine::IsModifierVk(DWORD vk) {
    switch (vk) {
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
        case VK_MENU: case VK_LMENU: case VK_RMENU:
        case VK_LWIN: case VK_RWIN:
            return true;
        default:
            return false;
    }
}

unsigned SwitchHotkeyStateMachine::ModifierBitForVk(DWORD vk) {
    switch (vk) {
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:       return FLAG_SHIFT;
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return FLAG_CONTROL;
        case VK_MENU: case VK_LMENU: case VK_RMENU:          return FLAG_ALT;
        case VK_LWIN: case VK_RWIN:                          return FLAG_WIN;
        default:                                             return 0;
    }
}

unsigned SwitchHotkeyStateMachine::QueryHardwareModifierFlags() {
    unsigned f = 0;
    if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0)   f |= FLAG_SHIFT;
    if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0) f |= FLAG_CONTROL;
    if ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0)    f |= FLAG_ALT;
    if ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 ||
        (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0)    f |= FLAG_WIN;
    return f;
}

bool SwitchHotkeyStateMachine::IsModifierOnlyHotkey(SwitchHotkey hk) {
    return hk == SwitchHotkey::CtrlShift || hk == SwitchHotkey::AltShift;
}

unsigned SwitchHotkeyStateMachine::ExpectedModifierMask(SwitchHotkey hk) {
    switch (hk) {
        case SwitchHotkey::CtrlShift: return FLAG_CONTROL | FLAG_SHIFT;
        case SwitchHotkey::AltZ:      return FLAG_ALT;
        case SwitchHotkey::CtrlSpace: return FLAG_CONTROL;
        case SwitchHotkey::AltShift:  return FLAG_ALT | FLAG_SHIFT;
        default:                      return FLAG_CONTROL | FLAG_SHIFT;
    }
}

DWORD SwitchHotkeyStateMachine::ExpectedKeyVk(SwitchHotkey hk) {
    switch (hk) {
        case SwitchHotkey::AltZ:      return 'Z';
        case SwitchHotkey::CtrlSpace: return VK_SPACE;
        default:                      return 0;
    }
}

void SwitchHotkeyStateMachine::CancelModifierHotkey() {
    _lastFlag = 0;
    if (_flag & FLAG_ALL) {
        _modifierChordUsed = true;
    }
}

void SwitchHotkeyStateMachine::OnMouseClick() {
    CancelModifierHotkey();
    _hotkeyVk = 0;
}

void SwitchHotkeyStateMachine::OnFocusChanged() {
    _lastFlag = 0;
    _modifierChordUsed = false;
    _hotkeyVk = 0;
}

HotkeyResult SwitchHotkeyStateMachine::OnKeyEvent(DWORD vk, bool isDown, unsigned currentModFlags) {
    unsigned flag = currentModFlags & FLAG_ALL;

    if (IsModifierVk(vk)) {
        unsigned bit = ModifierBitForVk(vk);
        if (isDown) flag |= bit;
        else        flag &= ~bit;
        _flag = flag;

        if ((_flag & ~ExpectedModifierMask(_hotkey)) != 0) {
            _modifierChordUsed = true;
            _lastFlag = 0;
            return HotkeyResult::None;
        }

        if (_modifierChordUsed) {
            _lastFlag = 0;
            if (_flag == 0) _modifierChordUsed = false;
            return HotkeyResult::None;
        }
        if (_lastFlag == 0 || _lastFlag < _flag) {
            _lastFlag = _flag;
            return HotkeyResult::None;
        }
        if (_lastFlag > _flag) {
            bool hit = IsModifierOnlyHotkey(_hotkey) &&
                       (_lastFlag == ExpectedModifierMask(_hotkey));
            _lastFlag = 0;
            if (hit) return HotkeyResult::TriggerToggle;
        }
        return HotkeyResult::None;
    }

    _flag = flag;

    if (!isDown) {
        if (vk == _hotkeyVk) _hotkeyVk = 0;
        return HotkeyResult::None;
    }

    if (!IsModifierOnlyHotkey(_hotkey)) {
        DWORD expectedVk = ExpectedKeyVk(_hotkey);
        if (vk != expectedVk) {
            CancelModifierHotkey();
            _hotkeyVk = 0;
            return HotkeyResult::None;
        }

        bool repeat = (vk == _hotkeyVk);
        _hotkeyVk = vk;
        if (_flag == ExpectedModifierMask(_hotkey)) {
            if (repeat) return HotkeyResult::SwallowOnly;
            _lastFlag = 0;
            if (_flag != 0) _modifierChordUsed = true;
            return HotkeyResult::TriggerAndSwallow;
        }
        CancelModifierHotkey();
        return HotkeyResult::None;
    }

    // Modifier-only hotkey: any non-modifier key pressed while modifiers are held cancels it.
    CancelModifierHotkey();
    _hotkeyVk = 0;
    return HotkeyResult::None;
}

// ---------------------------------------------------------------------------
// Portable chanh_settings.ini persistence
// ---------------------------------------------------------------------------
static std::string Trim(std::string s) {
    auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

static std::string HexEncode(const std::vector<unsigned char>& data) {
    static const char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(data.size() * 2);
    for (unsigned char b : data) {
        out.push_back(kHex[(b >> 4) & 0xF]);
        out.push_back(kHex[b & 0xF]);
    }
    return out;
}

static int HexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static std::vector<unsigned char> HexDecode(const std::string& hex) {
    std::vector<unsigned char> out;
    if (hex.size() % 2 != 0) return out;
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = HexVal(hex[i]);
        int lo = HexVal(hex[i + 1]);
        if (hi < 0 || lo < 0) { out.clear(); return out; }
        out.push_back(static_cast<unsigned char>((hi << 4) | lo));
    }
    return out;
}

static int ParseIntSafe(const std::string& val, int fallback) {
    try {
        size_t pos = 0;
        int n = std::stoi(val, &pos);
        return (pos > 0) ? n : fallback;
    } catch (...) {
        return fallback;
    }
}

std::wstring DefaultSettingsFilePath() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring exePath(path);
    size_t pos = exePath.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return L"chanh_settings.ini";
    return exePath.substr(0, pos) + L"\\chanh_settings.ini";
}

bool LoadSettingsFromFile(const std::wstring& path, AppSettings& outSettings) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return false;

    bool sawTelexStyle = false;
    bool legacyShortcutW = outSettings.ShortcutW();
    bool sawLegacyShortcutW = false;

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));

        if (key == "normalizeTone") {
            outSettings.normalizeTone = (ParseIntSafe(val, 1) != 0);
        } else if (key == "telexStyle") {
            int st = ParseIntSafe(val, 0);
            outSettings.telexStyle = (st >= 0 && st <= 2) ? st : 0;
            sawTelexStyle = true;
        } else if (key == "shortcutW") {
            legacyShortcutW = (ParseIntSafe(val, 1) != 0);
            sawLegacyShortcutW = true;
        } else if (key == "autoSwitch") {
            outSettings.autoSwitch = (ParseIntSafe(val, 1) != 0);
        } else if (key == "smartSwitch") {
            outSettings.smartSwitch = (ParseIntSafe(val, 1) != 0);
        } else if (key == "passwordGuard") {
            outSettings.passwordGuard = (ParseIntSafe(val, 1) != 0);
        } else if (key == "switchHotkey") {
            outSettings.switchHotkey = ClampSwitchHotkey(ParseIntSafe(val, 0));
        } else if (key == "rdpDefaultsSeeded") {
            outSettings.rdpDefaultsSeeded = (ParseIntSafe(val, 0) != 0);
        } else if (key == "smartSwitchData") {
            outSettings.smartSwitchData = HexDecode(val);
        }
    }

    if (!sawTelexStyle && sawLegacyShortcutW) {
        outSettings.SetShortcutW(legacyShortcutW);
    }
    return true;
}

bool SaveSettingsToFile(const std::wstring& path, const AppSettings& settings) {
    std::ostringstream oss;
    oss << "[Settings]\r\n"
        << "normalizeTone=" << (settings.normalizeTone ? 1 : 0) << "\r\n"
        << "telexStyle=" << settings.telexStyle << "\r\n"
        << "shortcutW=" << (settings.ShortcutW() ? 1 : 0) << "\r\n"
        << "autoSwitch=" << (settings.autoSwitch ? 1 : 0) << "\r\n"
        << "smartSwitch=" << (settings.smartSwitch ? 1 : 0) << "\r\n"
        << "passwordGuard=" << (settings.passwordGuard ? 1 : 0) << "\r\n"
        << "switchHotkey=" << static_cast<int>(settings.switchHotkey) << "\r\n"
        << "rdpDefaultsSeeded=" << (settings.rdpDefaultsSeeded ? 1 : 0) << "\r\n";
    if (!settings.smartSwitchData.empty()) {
        oss << "smartSwitchData=" << HexEncode(settings.smartSwitchData) << "\r\n";
    }

    const std::string content = oss.str();
    const std::wstring tmpPath = path + L".tmp";
    {
        std::ofstream file(tmpPath, std::ios::out | std::ios::trunc | std::ios::binary);
        if (!file.is_open()) return false;
        if (!content.empty()) {
            file.write(content.data(), static_cast<std::streamsize>(content.size()));
        }
        file.flush();
        if (!file.good()) {
            file.close();
            DeleteFileW(tmpPath.c_str());
            return false;
        }
    }
    if (!MoveFileExW(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    return true;
}

} // namespace Chanh
