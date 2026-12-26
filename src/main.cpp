#include <windows.h>
#include <shellapi.h>
#include <winreg.h>
#include "AppSettings.h"
#include "ChanhEngine.h"
#include "KeyboardHookManager.h"
#include "InputInjector.h"
#include "MacroManager.h"
#include "PasswordGuard.h"
#include "SettingsUI.h"
#include "ExcludeManager.h"
#include "SmartSwitchKey.h"
#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <math.h>
#include <string>
#include <vector>

bool g_normalizeTone = true; // Mặc định bật chuẩn hóa dấu (oà, uý)
bool g_shortcutW = true;     // Mặc định bật w = ư
int  g_telexStyle = 0;       // 0 = Telex, 1 = Simple Telex 1, 2 = Simple Telex 2
bool g_autoSwitch = true;    // Mặc định bật tự chuyển Việt <-> Anh
bool g_smartSwitch = true;   // Mặc định bật nhớ ngôn ngữ theo ứng dụng
bool g_passwordGuard = true; // Mặc định bật tạm tắt gõ dấu ở ô mật khẩu
Chanh::SwitchHotkey g_switchHotkey = Chanh::SwitchHotkey::CtrlShift;
bool g_rdpDefaultsSeeded = false;

bool g_isGameFocused = false;
HWINEVENTHOOK g_winEventHook = nullptr;

#define WM_TRAYICON      (WM_USER + 1)
#define WM_SYNC_TRAY     (WM_USER + 2)
#define WM_SAVE_SETTINGS (WM_USER + 3)

#define IDT_SAVE      1

#define IDM_TOGGLE    1001
#define IDM_AUTOSTART 1002
#define IDM_ABOUT     1003
#define IDM_EXIT      1004

HWND g_hWnd = nullptr;
NOTIFYICONDATAW g_nid = { 0 };
Chanh::TelexEngine g_engine;
ChanhIME::InputHookManager* g_hookManager = nullptr;
Chanh::SwitchHotkeyStateMachine g_hotkey;

bool g_enabled = true;
bool g_savePending = false;
HICON g_iconOn = nullptr;
HICON g_iconOff = nullptr;
UINT g_msgTaskbarCreated = 0;
std::string g_frontAppKey;

static std::string WStringToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &out[0], n, nullptr, nullptr);
    return out;
}

static bool IsTaskbarWindow(HWND w) {
    if (!w) return false;
    wchar_t cls[64] = {};
    GetClassNameW(w, cls, 64);
    return wcscmp(cls, L"Shell_TrayWnd") == 0 ||
           wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
           wcscmp(cls, L"NotifyIconOverflowWindow") == 0 ||
           wcscmp(cls, L"TopLevelWindowForOverflowXamlIsland") == 0;
}

// Keep current foreground app context when clicking Taskbar/tray or Chanh's own UI.
static bool KeepsContext(HWND w) {
    if (!w) return true;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId() || IsTaskbarWindow(w);
}

static void SaveCurrentSettings() {
    g_savePending = false;
    Chanh::AppSettings s;
    s.normalizeTone = g_normalizeTone;
    s.telexStyle = g_telexStyle;
    s.autoSwitch = g_autoSwitch;
    s.smartSwitch = g_smartSwitch;
    s.passwordGuard = g_passwordGuard;
    s.switchHotkey = g_switchHotkey;
    s.rdpDefaultsSeeded = g_rdpDefaultsSeeded;

    std::vector<Byte> smartData;
    getSmartSwitchKeySaveData(smartData);
    s.smartSwitchData.assign(smartData.begin(), smartData.end());

    Chanh::SaveSettingsToFile(Chanh::DefaultSettingsFilePath(), s);
}

HICON CreateTrayIcon(COLORREF themeColor) {
    int width = GetSystemMetrics(SM_CXSMICON);  // Chiều rộng tối đa
    int height = GetSystemMetrics(SM_CYSMICON); // Chiều cao tối đa
    
    HDC hdc = GetDC(nullptr);
    HDC hMemDC = CreateCompatibleDC(hdc);
    HDC hMaskDC = CreateCompatibleDC(hdc);
    
    HBITMAP hBitmap = CreateCompatibleBitmap(hdc, width, height);
    HBITMAP hMask = CreateBitmap(width, height, 1, 1, nullptr);
    
    HBITMAP hOldBitmap = (HBITMAP)SelectObject(hMemDC, hBitmap);
    HBITMAP hOldMask = (HBITMAP)SelectObject(hMaskDC, hMask);
    
    RECT rect = { 0, 0, width, height };
    
    // 1. Nền Mask trắng (xuyên thấu), nền Color đen (Bắt buộc để trong suốt XOR hoạt động đúng)
    FillRect(hMaskDC, &rect, (HBRUSH)GetStockObject(WHITE_BRUSH));
    FillRect(hMemDC, &rect, (HBRUSH)GetStockObject(BLACK_BRUSH));
    
    int cx = width / 2;
    int cy = height / 2;
    
    // --- KHẮC PHỤC LỖI VIỀN ĐEN ---
    // Tuyệt đối không dùng PEN (viền) để đảm bảo hình Mask và Color khớp nhau 100% đến từng pixel
    HGDIOBJ hOldMaskPen = SelectObject(hMaskDC, GetStockObject(NULL_PEN));
    HGDIOBJ hOldMemPen = SelectObject(hMemDC, GetStockObject(NULL_PEN));
    
    // 2. Vẽ hình tròn lên Mask (Bằng kích thước tối đa 0 -> width)
    HGDIOBJ hOldMaskBrush = SelectObject(hMaskDC, GetStockObject(BLACK_BRUSH));
    Ellipse(hMaskDC, 0, 0, width, height); 
    
    // 3. Chuẩn bị cọ màu
    HBRUSH hThemeBrush = CreateSolidBrush(themeColor);
    HBRUSH hWhiteBrush = CreateSolidBrush(RGB(255, 255, 255));
    HPEN hWhitePen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
    
    // 3.1. Vỏ ngoài (Xanh) - Phóng to kịch trần (padding = 0)
    HGDIOBJ hOldBrush = SelectObject(hMemDC, hThemeBrush);
    Ellipse(hMemDC, 0, 0, width, height);
    
    // 3.2. Màng trắng (Trắng)
    SelectObject(hMemDC, hWhiteBrush);
    Ellipse(hMemDC, 1, 1, width - 1, height - 1);
    
    // 3.3. Ruột chanh (Xanh)
    SelectObject(hMemDC, hThemeBrush);
    Ellipse(hMemDC, 2, 2, width - 2, height - 2);
    
    // 3.4. Kẻ vạch chia múi (Trắng)
    SelectObject(hMemDC, hWhitePen);
    int inner = 2;
    int outer = width - 2;
    
    // Cắt dấu Cộng (+)
    MoveToEx(hMemDC, cx, inner, nullptr);
    LineTo(hMemDC, cx, outer);
    MoveToEx(hMemDC, inner, cy, nullptr);
    LineTo(hMemDC, outer, cy);
    
    // Cắt dấu Chéo (X)
    MoveToEx(hMemDC, inner + 1, inner + 1, nullptr);
    LineTo(hMemDC, outer - 1, outer - 1);
    MoveToEx(hMemDC, inner + 1, outer - 2, nullptr);
    LineTo(hMemDC, outer - 1, inner);
    
    // Lõi trắng ở tâm
    SelectObject(hMemDC, hWhiteBrush);
    SelectObject(hMemDC, GetStockObject(NULL_PEN));
    Ellipse(hMemDC, cx - 1, cy - 1, cx + 2, cy + 2);

    // Dọn dẹp (khôi phục toàn bộ GDI object cũ trước khi DeleteObject)
    SelectObject(hMemDC, hOldBrush);
    SelectObject(hMemDC, hOldMemPen);
    SelectObject(hMaskDC, hOldMaskBrush);
    SelectObject(hMaskDC, hOldMaskPen);
    SelectObject(hMemDC, hOldBitmap);
    SelectObject(hMaskDC, hOldMask);
    DeleteObject(hThemeBrush); DeleteObject(hWhiteBrush); DeleteObject(hWhitePen);
    DeleteDC(hMemDC); DeleteDC(hMaskDC); ReleaseDC(nullptr, hdc);
    
    // Đóng gói
    ICONINFO ii = { 0 };
    ii.fIcon = TRUE;
    ii.hbmMask = hMask;
    ii.hbmColor = hBitmap;
    HICON hIcon = CreateIconIndirect(&ii);
    
    DeleteObject(hMask); DeleteObject(hBitmap);
    return hIcon;
}

bool IsAutoStart() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD type;
        if (RegQueryValueExW(hKey, L"Chanh", nullptr, &type, nullptr, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(hKey);
            return true;
        }
        RegCloseKey(hKey);
    }
    return false;
}

void ToggleAutoStart() {
    bool on = !IsAutoStart();
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &hKey) == ERROR_SUCCESS) {
        if (on) {
            wchar_t exePath[MAX_PATH];
            GetModuleFileNameW(nullptr, exePath, MAX_PATH);
            
            // --- BẢN VÁ: Bọc ngoặc kép để chống lỗi thư mục có khoảng trắng ---
            wchar_t quotedPath[MAX_PATH + 2];
            wsprintfW(quotedPath, L"\"%s\"", exePath);
            
            RegSetValueExW(hKey, L"Chanh", 0, REG_SZ, (const BYTE*)quotedPath, (DWORD)(lstrlenW(quotedPath) + 1) * sizeof(wchar_t));
        } else {
            RegDeleteValueW(hKey, L"Chanh");
        }
        RegCloseKey(hKey);
    }
}

void UpdateTrayIcon(bool isAdd = false) {
    g_nid.hIcon = g_enabled ? g_iconOn : g_iconOff;
    const wchar_t* hkLabel = Chanh::SwitchHotkeyLabel(g_switchHotkey);
    wsprintfW(
        g_nid.szTip,
        g_enabled ? L"Chanh - B\u1eadt (%s \u0111\u1ec3 t\u1eaft)" : L"Chanh - T\u1eaft (%s \u0111\u1ec3 b\u1eadt)",
        hkLabel
    );
    Shell_NotifyIconW(isAdd ? NIM_ADD : NIM_MODIFY, &g_nid);
}

void ApplyAndSaveSettings() {
    g_engine.SyncSettings();
    g_hotkey.SetHotkey(g_switchHotkey);
    Chanh::PasswordGuard::SetEnabled(g_passwordGuard);
    UpdateTrayIcon(false);
    SaveCurrentSettings();
}

void Toggle() {
    double now = static_cast<double>(GetTickCount64()) / 1000.0;
    g_engine.ManualSwitch(now);
    g_enabled = g_engine.IsVietnamese();
    if (g_smartSwitch && !g_isGameFocused && !g_frontAppKey.empty()) {
        setAppInputMethodStatus(g_frontAppKey, g_enabled ? 1 : 0);
        if (g_hWnd) PostMessageW(g_hWnd, WM_SAVE_SETTINGS, 0, 0);
    }
    UpdateTrayIcon();
    MacroManager::GetInstance().ResetBuffer();
    MessageBeep(MB_OK);
}

void ShowContextMenu(POINT pt) {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING | (IsAutoStart() ? MF_CHECKED : MF_UNCHECKED), IDM_AUTOSTART, L"T\x1EF1 kh\x1EDFi \x0111\x1ED9ng");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_ABOUT, L"Thi\u1ebft l\u1eadp");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT, L"Tho\x00E1t");

    SetForegroundWindow(g_hWnd);
    TrackPopupMenu(hMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, g_hWnd, nullptr);
    PostMessageW(g_hWnd, WM_NULL, 0, 0);
    DestroyMenu(hMenu);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (g_msgTaskbarCreated != 0 && message == g_msgTaskbarCreated) {
        UpdateTrayIcon(true);
        return 0;
    }

    switch (message) {
    case WM_TRAYICON:
        if (LOWORD(lParam) == WM_LBUTTONUP) {
            Toggle();
        } else if (LOWORD(lParam) == WM_RBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            ShowContextMenu(pt);
        }
        break;
    case WM_SYNC_TRAY:
        UpdateTrayIcon();
        break;
    case WM_SAVE_SETTINGS:
        g_savePending = true;
        SetTimer(hWnd, IDT_SAVE, 1500, nullptr);
        break;
    case WM_TIMER:
        if (wParam == IDT_SAVE) {
            KillTimer(hWnd, IDT_SAVE);
            if (g_savePending) {
                SaveCurrentSettings();
            }
        }
        break;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_TOGGLE: Toggle(); break;
        case IDM_AUTOSTART: ToggleAutoStart(); break;
        case IDM_ABOUT:
            ShowSettingsUI();
            break;
        case IDM_EXIT:
            PostQuitMessage(0);
            break;
        }
        break;
    case WM_DESTROY:
        KillTimer(hWnd, IDT_SAVE);
        if (g_savePending) {
            SaveCurrentSettings();
        }
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProcW(hWnd, message, wParam, lParam);
    }
    return 0;
}

void OnKeyDownHook(ChanhIME::InputHookManager* sender, ChanhIME::HookKeyEventArgs& e) {
    if (e.extraInfo == ChanhIME::InputInjector::MAGIC_EXTRA_INFO) return;

    // 1. App Bypass (games / Remote Desktop): pass through completely without swallowing hotkeys or beeping.
    if (g_isGameFocused) {
        g_hotkey.OnFocusChanged();
        return;
    }

    // 2. Switch hotkey state machine (evaluated before PasswordGuard so user can toggle even in password fields).
    const unsigned modFlags = Chanh::SwitchHotkeyStateMachine::QueryHardwareModifierFlags();
    const Chanh::HotkeyResult hkRes = g_hotkey.OnKeyEvent(e.keyCode, true, modFlags);
    if (hkRes == Chanh::HotkeyResult::TriggerAndSwallow) {
        e.handled = true;
        Toggle();
        return;
    }
    if (hkRes == Chanh::HotkeyResult::SwallowOnly) {
        e.handled = true;
        return;
    }

    // 3. Password field guard: pass through raw keystrokes without Telex/Macro interference.
    if (Chanh::PasswordGuard::IsPasswordFocused()) {
        g_engine.ResetFull();
        MacroManager::GetInstance().ResetBuffer();
        return;
    }

    // 4. Bare modifier key-down: do NOT reset engine state (preserves AltGr & mid-word typing).
    if (Chanh::SwitchHotkeyStateMachine::IsModifierVk(e.keyCode)) {
        return;
    }

    // 5. Actual chord shortcut (Ctrl / Alt / Win + non-modifier key): reset typing state & pass through.
    const bool isCtrl = (modFlags & Chanh::SwitchHotkeyStateMachine::FLAG_CONTROL) != 0;
    const bool isAlt  = (modFlags & Chanh::SwitchHotkeyStateMachine::FLAG_ALT) != 0;
    const bool isWin  = (modFlags & Chanh::SwitchHotkeyStateMachine::FLAG_WIN) != 0;
    if (isCtrl || isAlt || isWin) {
        g_engine.ResetAfterShortcut(isCtrl || isWin);
        MacroManager::GetInstance().ResetBuffer();
        return;
    }

    // 6. Non-Latin input language guard (CJK, etc.): bypass Macro, Telex, and Auto-switch.
    if (Chanh::TelexEngine::IsOtherInputLanguage()) {
        return;
    }

    // 7. MacroManager (only when Vietnamese is enabled; translate char lazily via ToUnicodeEx(..., 0x4)).
    bool macroBufferedChar = false;
    if (g_enabled) {
        if (e.keyCode == VK_SPACE || e.keyCode == VK_RETURN || e.keyCode == VK_BACK ||
            e.keyCode == VK_TAB || e.keyCode == VK_ESCAPE ||
            e.keyCode == VK_DELETE || e.keyCode == VK_INSERT ||
            (e.keyCode >= VK_PRIOR && e.keyCode <= VK_DOWN)) {
            MacroManager::GetInstance().ResetBuffer();
        } else if (!MacroManager::GetInstance().GetMacros().empty()) {
            wchar_t ch = e.character ? e.character
                                     : ChanhIME::InputHookManager::TranslateKeyChar(e.keyCode, e.scanCode);
            if (ch != 0) {
                if (MacroManager::GetInstance().ProcessChar(ch)) {
                    e.handled = true;
                    g_engine.ResetFull();
                    return;
                }
                macroBufferedChar = true;
            }
        }
    } else {
        MacroManager::GetInstance().ResetBuffer();
    }

    // 8. Forward to VikeyDriver adapter (runs in both VI and EN modes for Auto-switch).
    const bool shiftDown = (modFlags & Chanh::SwitchHotkeyStateMachine::FLAG_SHIFT) != 0;
    const bool capsOn = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
    const double nowSeconds = static_cast<double>(GetTickCount64()) / 1000.0;

    Chanh::KeyAction action = g_engine.ProcessKey(e.keyCode, shiftDown, capsOn, e.isExtended, nowSeconds);
    if (action.handled) {
        e.handled = true;
        ChanhIME::InputInjector::ReplaceText(
            action.backspaceCount,
            action.text.c_str(),
            static_cast<int>(action.text.size()),
            action.trailingVk,
            action.trailingExtended
        );
        if (macroBufferedChar) {
            const int screenDelta = static_cast<int>(action.text.size())
                                  + (action.trailingVk ? 1 : 0)
                                  - action.backspaceCount;
            MacroManager::GetInstance().SetLastCharScreenDelta(screenDelta);
        }
    }

    if (action.languageChanged) {
        g_enabled = action.isVietnamese;
        MacroManager::GetInstance().ResetBuffer();
        if (g_hWnd) PostMessageW(g_hWnd, WM_SYNC_TRAY, 0, 0);
    }
}

void OnKeyUpHook(ChanhIME::InputHookManager* sender, ChanhIME::HookKeyEventArgs& e) {
    if (e.extraInfo == ChanhIME::InputInjector::MAGIC_EXTRA_INFO) return;

    if (g_isGameFocused) {
        g_hotkey.OnFocusChanged();
        return;
    }

    const unsigned modFlags = Chanh::SwitchHotkeyStateMachine::QueryHardwareModifierFlags();
    const Chanh::HotkeyResult hkRes = g_hotkey.OnKeyEvent(e.keyCode, false, modFlags);
    if (hkRes == Chanh::HotkeyResult::TriggerToggle) {
        Toggle();
        return;
    }

    if (Chanh::PasswordGuard::IsPasswordFocused()) {
        return;
    }

    g_engine.OnKeyUp(nullptr, e);
}

void OnMouseClickHook(ChanhIME::InputHookManager* sender) {
    g_hotkey.OnMouseClick();
    g_engine.ResetFull();
    MacroManager::GetInstance().ResetBuffer();
}

// Tự động chạy khi người dùng chuyển sang cửa sổ mới (Alt+Tab, Click chuột...)
void CALLBACK WinEventProc(HWINEVENTHOOK hWinEventHook, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime) {
    if (event != EVENT_SYSTEM_FOREGROUND) return;

    // Bỏ qua Taskbar và chính cửa sổ Chanh để giữ nguyên ngữ cảnh ứng dụng đang gõ
    if (KeepsContext(hwnd)) return;

    g_hotkey.OnFocusChanged();
    g_engine.ResetFull();
    MacroManager::GetInstance().ResetBuffer();

    DWORD pid = 0;
    if (hwnd) {
        GetWindowThreadProcessId(hwnd, &pid);
    }
    HANDLE hProc = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
    g_isGameFocused = false;
    std::wstring lowerExe;

    if (hProc) {
        wchar_t path[MAX_PATH];
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(hProc, 0, path, &size)) {
            std::wstring wpath(path);
            size_t pos = wpath.find_last_of(L"\\/");
            std::wstring exeName = (pos == std::wstring::npos) ? wpath : wpath.substr(pos + 1);
            lowerExe = exeName;
            for (auto& c : lowerExe) c = static_cast<wchar_t>(towlower(c));

            if (ExcludeManager::GetInstance().IsExcluded(lowerExe)) {
                g_isGameFocused = true;
            }
        }
        CloseHandle(hProc);
    }

    g_frontAppKey = WStringToUtf8(lowerExe);

    // Smart Switch: khôi phục ngôn ngữ Anh/Việt theo từng ứng dụng (trừ app ngủ đông)
    if (g_smartSwitch && !g_isGameFocused && !g_frontAppKey.empty()) {
        int savedLang = getAppInputMethodStatus(g_frontAppKey, g_enabled ? 1 : 0);
        if (savedLang != -1 && (savedLang & 1) != (g_enabled ? 1 : 0)) {
            g_engine.SetLanguage(savedLang & 1);
            g_enabled = g_engine.IsVietnamese();
            UpdateTrayIcon(false);
        } else if (savedLang == -1 && g_hWnd) {
            PostMessageW(g_hWnd, WM_SAVE_SETTINGS, 0, 0);
        }
    }
}

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow) {
    // Single instance check
    wchar_t mutexName[256] = {};
    wchar_t userName[256] = {};
    DWORD userNameLen = 256;
    if (!GetUserNameW(userName, &userNameLen)) {
        userName[0] = L'\0';
    }
    swprintf_s(mutexName, L"Global\\ChanhVN_%.200s", userName);
    
    SECURITY_DESCRIPTOR sd;
    InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION);
    SetSecurityDescriptorDacl(&sd, TRUE, NULL, FALSE); // Cấp quyền đọc công khai
    SECURITY_ATTRIBUTES sa = { sizeof(sa), &sd, FALSE };
    HANDLE hMutex = CreateMutexW(&sa, TRUE, mutexName);
    const DWORD mutexErr = GetLastError();
    
    if (mutexErr == ERROR_ALREADY_EXISTS || (!hMutex && mutexErr == ERROR_ACCESS_DENIED)) {
        MessageBoxW(nullptr, L"Chanh \u0111ang ch\u1ea1y!", L"Th\u00f4ng b\x00e1o", MB_OK | MB_ICONINFORMATION);
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    // Elevate priority
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

    // Load portable chanh_settings.ini
    Chanh::AppSettings loaded;
    const std::wstring settingsPath = Chanh::DefaultSettingsFilePath();
    bool hasSettingsFile = Chanh::LoadSettingsFromFile(settingsPath, loaded);
    g_normalizeTone = loaded.normalizeTone;
    g_telexStyle = loaded.telexStyle;
    g_shortcutW = loaded.ShortcutW();
    g_autoSwitch = loaded.autoSwitch;
    g_smartSwitch = loaded.smartSwitch;
    g_passwordGuard = loaded.passwordGuard;
    g_switchHotkey = loaded.switchHotkey;
    g_rdpDefaultsSeeded = loaded.rdpDefaultsSeeded;
    g_hotkey.SetHotkey(g_switchHotkey);

    if (!loaded.smartSwitchData.empty()) {
        initSmartSwitchKey(loaded.smartSwitchData.data(), static_cast<int>(loaded.smartSwitchData.size()));
    }

    // Seed Remote Desktop defaults once into ExcludeManager if not yet seeded
    if (!g_rdpDefaultsSeeded) {
        ExcludeManager::GetInstance().EnsureRemoteDesktopDefaults();
        g_rdpDefaultsSeeded = true;
        SaveCurrentSettings();
    } else if (!hasSettingsFile) {
        SaveCurrentSettings();
    }

    // Chanh BẬT: Chỉ một màu Xanh chanh (Lime) kết hợp với đường nét Trắng
    g_iconOn = CreateTrayIcon(RGB(50, 205, 50)); 
    // Chanh TẮT: Màu Xám trung tính
    g_iconOff = CreateTrayIcon(RGB(128, 128, 128));

    // Register TaskbarCreated message for explorer.exe restart resilience
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    // Hidden top-level WS_EX_TOOLWINDOW (NOT HWND_MESSAGE) so we receive TaskbarCreated broadcasts
    WNDCLASSEXW wcex = { 0 };
    wcex.cbSize = sizeof(WNDCLASSEXW);
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.lpszClassName = L"ChanhMessageWindowClass";
    RegisterClassExW(&wcex);

    g_hWnd = CreateWindowExW(WS_EX_TOOLWINDOW, L"ChanhMessageWindowClass", L"ChanhMessageWindow",
                             0, 0, 0, 0, 0, nullptr, nullptr, hInstance, nullptr);

    // Setup Tray
    g_nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd = g_hWnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    UpdateTrayIcon(true);

    // Initialize engine and wire auto-switch language callback (temporary only; does not overwrite Smart Switch)
    g_engine.SyncSettings();
    g_engine.SetLanguageCallback([](bool vietnamese) {
        g_enabled = vietnamese;
        MacroManager::GetInstance().ResetBuffer();
        if (g_hWnd) PostMessageW(g_hWnd, WM_SYNC_TRAY, 0, 0);
    });

    // Start off-hook STA PasswordGuard
    Chanh::PasswordGuard::SetEnabled(g_passwordGuard);
    Chanh::PasswordGuard::Start();

    // Start Hooks
    g_hookManager = new ChanhIME::InputHookManager();
    g_hookManager->KeyDown = OnKeyDownHook;
    g_hookManager->KeyUp = OnKeyUpHook;
    g_hookManager->MouseClick = OnMouseClickHook;
    g_winEventHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    WinEventProc(nullptr, EVENT_SYSTEM_FOREGROUND, GetForegroundWindow(), 0, 0, 0, 0);

    // Message Loop
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        HWND hSettings = FindWindowW(L"ChanhSettingsUI", nullptr);
        if (hSettings && IsDialogMessageW(hSettings, &msg)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // Cleanup
    if (g_winEventHook) UnhookWinEvent(g_winEventHook);
    delete g_hookManager;
    Chanh::PasswordGuard::Stop();
    if (g_hWnd) KillTimer(g_hWnd, IDT_SAVE);
    SaveCurrentSettings();
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    DestroyWindow(g_hWnd);
    DestroyIcon(g_iconOn);
    DestroyIcon(g_iconOff);
    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }

    return (int)msg.wParam;
}
