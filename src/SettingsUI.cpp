#include "SettingsUI.h"
#include "AppSettings.h"
#include "ChanhEngine.h"
#include "MacroManager.h"
#include "ExcludeManager.h"
#include <windows.h>
#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")

extern bool g_normalizeTone;
extern bool g_shortcutW;
extern int  g_telexStyle;
extern bool g_autoSwitch;
extern bool g_smartSwitch;
extern bool g_passwordGuard;
extern Chanh::SwitchHotkey g_switchHotkey;
extern Chanh::TelexEngine g_engine;
extern HICON g_iconOn; // Lấy icon từ main.cpp sang
extern void ApplyAndSaveSettings();

static HFONT g_uiFont = NULL;

enum SettingsControlId {
    IDC_LIST_MACRO      = 101,
    IDC_BTN_ADD_MACRO   = 102,
    IDC_BTN_DEL_MACRO   = 103,
    IDC_LIST_EXE        = 104,
    IDC_BTN_ADD_EXE     = 105,
    IDC_BTN_DEL_EXE     = 106,
    IDC_CHK_TONE        = 107,
    IDC_CHK_SHORTCUT_W  = 108,
    IDC_CHK_AUTOSWITCH  = 109,
    IDC_CHK_SMARTSWITCH = 110,
    IDC_CHK_PASSGUARD   = 111,
    IDC_CMB_HOTKEY      = 112
};

static_assert(IDC_LIST_MACRO >= 101 && IDC_BTN_ADD_MACRO != IDCANCEL && IDC_LIST_MACRO != IDOK,
              "SettingsControlId must not collide with Win32 dialog IDs");

LRESULT CALLBACK SettingsWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static HWND hListMac, hTrig, hRes, hAddMac, hDelMac;
    static HWND hListExe, hExeInput, hAddExe, hDelExe;
    static HWND hChkTone, hChkW, hChkAutoSwitch, hChkSmartSwitch, hChkPassGuard, hCmbHotkey;

    switch(msg) {
        case WM_CREATE: {
            INITCOMMONCONTROLSEX icex; icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
            icex.dwICC = ICC_LISTVIEW_CLASSES; InitCommonControlsEx(&icex);

            // ============ CỘT TRÁI: GÕ TẮT ============
            CreateWindowExW(0, L"BUTTON", L"G\u00f5 t\u1eaft (Macro)", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 15, 10, 380, 260, hWnd, NULL, NULL, NULL);
            hListMac = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | WS_BORDER, 30, 35, 350, 150, hWnd, (HMENU)IDC_LIST_MACRO, NULL, NULL);
            ListView_SetExtendedListViewStyle(hListMac, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
            LVCOLUMNW lvc = {0}; lvc.mask = LVCF_TEXT | LVCF_WIDTH;
            lvc.cx = 100; lvc.pszText = (LPWSTR)L"Ph\u00edm g\u00e1n"; ListView_InsertColumn(hListMac, 0, &lvc);
            lvc.cx = 245; lvc.pszText = (LPWSTR)L"K\u1ebft qu\u1ea3"; ListView_InsertColumn(hListMac, 1, &lvc);
            
            CreateWindowExW(0, L"STATIC", L"Ph\u00edm g\u00e1n:", WS_CHILD | WS_VISIBLE, 30, 200, 80, 20, hWnd, NULL, NULL, NULL);
            hTrig = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 30, 225, 80, 25, hWnd, NULL, NULL, NULL);
            CreateWindowExW(0, L"STATIC", L"K\u1ebft qu\u1ea3:", WS_CHILD | WS_VISIBLE, 125, 200, 80, 20, hWnd, NULL, NULL, NULL);
            hRes = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 125, 225, 160, 25, hWnd, NULL, NULL, NULL);
            
            hAddMac = CreateWindowExW(0, L"BUTTON", L"Th\u00eam", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 300, 195, 80, 25, hWnd, (HMENU)IDC_BTN_ADD_MACRO, NULL, NULL);
            hDelMac = CreateWindowExW(0, L"BUTTON", L"X\u00f3a", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 300, 225, 80, 25, hWnd, (HMENU)IDC_BTN_DEL_MACRO, NULL, NULL);

            // ============ CỘT PHẢI: NGỦ ĐÔNG ============
            CreateWindowExW(0, L"BUTTON", L"Danh s\u00e1ch ng\u1ee7 \u0111\u00f4ng (App Bypass)", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 410, 10, 380, 260, hWnd, NULL, NULL, NULL);
            hListExe = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | WS_BORDER, 425, 35, 350, 150, hWnd, (HMENU)IDC_LIST_EXE, NULL, NULL);
            ListView_SetExtendedListViewStyle(hListExe, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
            LVCOLUMNW lvcEx = {0}; lvcEx.mask = LVCF_TEXT | LVCF_WIDTH;
            lvcEx.cx = 325; lvcEx.pszText = (LPWSTR)L"T\u00ean ti\u1ebfn tr\u00ecnh (.exe)"; ListView_InsertColumn(hListExe, 0, &lvcEx);
            
            CreateWindowExW(0, L"STATIC", L"T\u00ean file Game/App (VD: csgo.exe):", WS_CHILD | WS_VISIBLE, 425, 200, 250, 20, hWnd, NULL, NULL, NULL);
            hExeInput = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 425, 225, 260, 25, hWnd, NULL, NULL, NULL);
            
            hAddExe = CreateWindowExW(0, L"BUTTON", L"Th\u00eam", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 695, 195, 80, 25, hWnd, (HMENU)IDC_BTN_ADD_EXE, NULL, NULL);
            hDelExe = CreateWindowExW(0, L"BUTTON", L"X\u00f3a", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 695, 225, 80, 25, hWnd, (HMENU)IDC_BTN_DEL_EXE, NULL, NULL);

            // ============ ĐƯỜNG PHÂN CÁCH (SEPARATOR) ============
            CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ, 15, 285, 775, 2, hWnd, NULL, NULL, NULL);

            // ============ PHẦN DƯỚI CÙNG (FOOTER — CỘT TRÁI) ============
            hChkTone = CreateWindowExW(0, L"BUTTON", L"Chu\u1ea9n h\u00f3a d\u1ea5u (\u00f2a -> o\u00e0)", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 30, 295, 350, 20, hWnd, (HMENU)IDC_CHK_TONE, NULL, NULL);
            SendMessage(hChkTone, BM_SETCHECK, g_normalizeTone ? BST_CHECKED : BST_UNCHECKED, 0);

            hChkW = CreateWindowExW(0, L"BUTTON", L"G\u00f5 w \u0111\u1ec3 \u0111\u01b0\u1ee3c \u01b0 (w = \u01b0)", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 30, 320, 350, 20, hWnd, (HMENU)IDC_CHK_SHORTCUT_W, NULL, NULL);
            SendMessage(hChkW, BM_SETCHECK, g_shortcutW ? BST_CHECKED : BST_UNCHECKED, 0);

            hChkAutoSwitch = CreateWindowExW(0, L"BUTTON", L"T\u1ef1 chuy\u1ec3n Vi\u1ec7t \u2194 Anh (Auto-switch)", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 30, 345, 350, 20, hWnd, (HMENU)IDC_CHK_AUTOSWITCH, NULL, NULL);
            SendMessage(hChkAutoSwitch, BM_SETCHECK, g_autoSwitch ? BST_CHECKED : BST_UNCHECKED, 0);

            hChkSmartSwitch = CreateWindowExW(0, L"BUTTON", L"Nh\u1edb ng\u00f4n ng\u1eef theo \u1ee9ng d\u1ee5ng (Smart Switch)", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 30, 370, 350, 20, hWnd, (HMENU)IDC_CHK_SMARTSWITCH, NULL, NULL);
            SendMessage(hChkSmartSwitch, BM_SETCHECK, g_smartSwitch ? BST_CHECKED : BST_UNCHECKED, 0);

            hChkPassGuard = CreateWindowExW(0, L"BUTTON", L"T\u1ea1m t\u1eaft g\u00f5 d\u1ea5u \u1edf \u00f4 m\u1eadt kh\u1ea9u", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 30, 395, 350, 20, hWnd, (HMENU)IDC_CHK_PASSGUARD, NULL, NULL);
            SendMessage(hChkPassGuard, BM_SETCHECK, g_passwordGuard ? BST_CHECKED : BST_UNCHECKED, 0);

            // ============ PHẦN DƯỚI CÙNG (FOOTER — CỘT PHẢI: PHÍM TẮT & THÔNG TIN) ============
            CreateWindowExW(0, L"STATIC", L"Ph\u00edm t\u1eaft chuy\u1ec3n b\u1ed9 g\u00f5:", WS_CHILD | WS_VISIBLE, 425, 298, 165, 22, hWnd, NULL, NULL, NULL);
            hCmbHotkey = CreateWindowExW(0, L"COMBOBOX", L"",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                                         595, 295, 180, 140, hWnd, (HMENU)IDC_CMB_HOTKEY, NULL, NULL);
            for (int k = 0; k < Chanh::kSwitchHotkeyCount; ++k) {
                SendMessageW(hCmbHotkey, CB_ADDSTRING, 0,
                             reinterpret_cast<LPARAM>(Chanh::SwitchHotkeyLabel(static_cast<Chanh::SwitchHotkey>(k))));
            }
            SendMessageW(hCmbHotkey, CB_SETCURSEL, static_cast<WPARAM>(g_switchHotkey), 0);

            // Label thông tin tác giả (Góc phải dưới, căn lề phải)
            CreateWindowExW(0, L"STATIC", L"Chanh v1.2 : B\u1ed9 g\u00f5 Telex Unicode (Offline)\nby anhnn@dgd.vn", 
                            WS_CHILD | WS_VISIBLE | SS_RIGHT, 425, 370, 350, 42, hWnd, NULL, NULL, NULL);

            // Áp dụng Font Segoe UI cho toàn bộ các control con
            EnumChildWindows(hWnd, [](HWND hwnd, LPARAM lParam) -> BOOL {
                SendMessage(hwnd, WM_SETFONT, (WPARAM)lParam, TRUE);
                return TRUE;
            }, (LPARAM)g_uiFont);

            // Load dữ liệu
            auto& macros = MacroManager::GetInstance().GetMacros();
            int i = 0;
            for (auto& pair : macros) {
                LVITEMW lvi = {0}; lvi.mask = LVIF_TEXT; lvi.iItem = i++; lvi.pszText = (LPWSTR)pair.first.c_str();
                ListView_InsertItem(hListMac, &lvi); ListView_SetItemText(hListMac, i-1, 1, (LPWSTR)pair.second.c_str());
            }
            
            auto& exes = ExcludeManager::GetInstance().GetList();
            int j = 0;
            for (auto& app : exes) {
                LVITEMW lvi = {0}; lvi.mask = LVIF_TEXT; lvi.iItem = j++; lvi.pszText = (LPWSTR)app.c_str();
                ListView_InsertItem(hListExe, &lvi);
            }
            break;
        }
        case WM_COMMAND: {
            const WORD ctrlId = LOWORD(wParam);
            const WORD notify = HIWORD(wParam);

            if (ctrlId == IDCANCEL) {
                DestroyWindow(hWnd);
                return 0;
            } else if (ctrlId == IDC_BTN_ADD_MACRO) { // Thêm / cập nhật Macro
                wchar_t trig[64] = {}, res[512] = {};
                GetWindowTextW(hTrig, trig, 64);
                GetWindowTextW(hRes, res, 512);
                if (lstrlenW(trig) > 0 && lstrlenW(res) > 0) {
                    MacroManager::GetInstance().GetMacros()[trig] = res;
                    MacroManager::GetInstance().SaveToFile();

                    int count = ListView_GetItemCount(hListMac);
                    int existingIdx = -1;
                    wchar_t existing[64] = {};
                    for (int idx = 0; idx < count; ++idx) {
                        ListView_GetItemText(hListMac, idx, 0, existing, 64);
                        if (wcscmp(existing, trig) == 0) {
                            existingIdx = idx;
                            break;
                        }
                    }

                    if (existingIdx != -1) {
                        ListView_SetItemText(hListMac, existingIdx, 1, res);
                    } else {
                        LVITEMW lvi = {0}; lvi.mask = LVIF_TEXT; lvi.iItem = count; lvi.pszText = trig;
                        ListView_InsertItem(hListMac, &lvi);
                        ListView_SetItemText(hListMac, count, 1, res);
                    }
                    SetWindowTextW(hTrig, L"");
                    SetWindowTextW(hRes, L"");
                }
            } else if (ctrlId == IDC_BTN_DEL_MACRO) { // Xóa Macro
                int sel = ListView_GetNextItem(hListMac, -1, LVNI_SELECTED);
                if (sel != -1) {
                    wchar_t trig[64] = {};
                    ListView_GetItemText(hListMac, sel, 0, trig, 64);
                    MacroManager::GetInstance().GetMacros().erase(trig);
                    MacroManager::GetInstance().SaveToFile();
                    ListView_DeleteItem(hListMac, sel);
                }
            } else if (ctrlId == IDC_BTN_ADD_EXE) { // Thêm Exclude
                wchar_t exe[MAX_PATH] = {};
                GetWindowTextW(hExeInput, exe, MAX_PATH);
                std::wstring normExe = ExcludeManager::NormalizeExeName(exe);
                if (!normExe.empty()) {
                    ExcludeManager::GetInstance().Add(normExe);

                    int count = ListView_GetItemCount(hListExe);
                    bool alreadyInList = false;
                    wchar_t existing[MAX_PATH] = {};
                    for (int idx = 0; idx < count; ++idx) {
                        ListView_GetItemText(hListExe, idx, 0, existing, MAX_PATH);
                        if (normExe == existing) {
                            alreadyInList = true;
                            break;
                        }
                    }
                    if (!alreadyInList) {
                        LVITEMW lvi = {0}; lvi.mask = LVIF_TEXT; lvi.iItem = count;
                        lvi.pszText = (LPWSTR)normExe.c_str();
                        ListView_InsertItem(hListExe, &lvi);
                    }
                    SetWindowTextW(hExeInput, L"");
                }
            } else if (ctrlId == IDC_BTN_DEL_EXE) { // Xóa Exclude
                int sel = ListView_GetNextItem(hListExe, -1, LVNI_SELECTED);
                if (sel != -1) {
                    wchar_t exe[MAX_PATH] = {};
                    ListView_GetItemText(hListExe, sel, 0, exe, MAX_PATH);
                    ExcludeManager::GetInstance().Remove(exe);
                    ListView_DeleteItem(hListExe, sel);
                }
            } else if (ctrlId == IDC_CHK_TONE) {
                g_normalizeTone = (SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED);
                ApplyAndSaveSettings();
            } else if (ctrlId == IDC_CHK_SHORTCUT_W) {
                g_shortcutW = (SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED);
                g_telexStyle = g_shortcutW ? 0 : 1;
                ApplyAndSaveSettings();
            } else if (ctrlId == IDC_CHK_AUTOSWITCH) {
                g_autoSwitch = (SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED);
                ApplyAndSaveSettings();
            } else if (ctrlId == IDC_CHK_SMARTSWITCH) {
                g_smartSwitch = (SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED);
                ApplyAndSaveSettings();
            } else if (ctrlId == IDC_CHK_PASSGUARD) {
                g_passwordGuard = (SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED);
                ApplyAndSaveSettings();
            } else if (ctrlId == IDC_CMB_HOTKEY && notify == CBN_SELCHANGE) {
                LRESULT sel = SendMessageW((HWND)lParam, CB_GETCURSEL, 0, 0);
                if (sel != CB_ERR) {
                    g_switchHotkey = Chanh::ClampSwitchHotkey(static_cast<int>(sel));
                    ApplyAndSaveSettings();
                }
            }
            break;
        }
        case WM_DESTROY:
            break;
        case WM_CLOSE: DestroyWindow(hWnd); break;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void ShowSettingsUI() {
    if (HWND existing = FindWindowW(L"ChanhSettingsUI", nullptr)) {
        ShowWindow(existing, SW_RESTORE);
        SetForegroundWindow(existing);
        return;
    }

    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {sizeof(WNDCLASSEXW), 0, SettingsWndProc, 0, 0, GetModuleHandle(NULL), NULL, LoadCursor(NULL, IDC_ARROW), (HBRUSH)(COLOR_WINDOW), NULL, L"ChanhSettingsUI", NULL};
        wc.hIcon = g_iconOn;   
        wc.hIconSm = g_iconOn; 
        RegisterClassExW(&wc);
        g_uiFont = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        registered = true;
    }
    
    // Khóa luôn chức năng kéo giãn/thu nhỏ cửa sổ để bảo vệ Grid layout
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE;
    CreateWindowExW(0, L"ChanhSettingsUI", L"Chanh - Thi\u1ebft l\u1eadp b\u1ed9 g\u00f5", style, 200, 200, 820, 470, NULL, NULL, GetModuleHandle(NULL), NULL);
}