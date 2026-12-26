# Task Plan
Last Updated: 2026-12-26T20:56:30+07:00

# TASK_PLAN — Chanh (Win32 Offline Vietnamese IME)

## Giai đoạn 1: Thay lõi gõ tiếng Việt bằng `vikey_engine` (ĐÃ HOÀN TẤT)
- [x] Tích hợp `third_party/vikey_engine/` & `src/KeyMap.h` (100% SHA-256 giống Vikey), viết lại `ChanhEngine` dạng adapter lazy-init, nâng cấp `InputInjector`/`KeyboardHookManager`, nối `main.cpp` & `SettingsUI.cpp`, build Release x64 (`/MT`, 0 DLL mạng) và vượt qua smoke test 6 kịch bản.

---

## Giai đoạn 2: Nâng cấp lớp Hook/Injection, Bảo vệ & Tùy biến UX (ĐÃ HOÀN TẤT)

Mục tiêu: Đưa độ ổn định & độ thông minh của Chanh tiệm cận ~95%+ so với lõi desktop Vikey, giữ nguyên kiến trúc **100% offline**, Win32 siêu nhẹ (KISS), static `/MT`, không mất **App Bypass (`ExcludeManager`)** và **Gõ tắt (`MacroManager`)**.

### Nhóm P0 — Sửa lỗi cốt lõi lớp Hook & Injection

- [x] **Bước 1: Đổi ký tự dummy chống autocomplete từ `L' '` sang `U+202F` và thêm guard `MAX_BUFF - 1`**
  - File: `src/InputInjector.cpp`
  - Thay `FillUnicodeInput(&inputs[idx++], L' ', ...)` bằng `0x202F` (Narrow No-Break Space).
  - Chỉ chèn dummy khi `backspaceCount > 0 && backspaceCount < MAX_BUFF - 1` (và tránh chèn thừa theo điều kiện tương đương Vikey `Core.cpp:421`).

- [x] **Bước 2: Bỏ debounce bitmask `_keyState[4]` cho phím gõ, truyền đúng `LLKHF_EXTENDED` và sửa `ToUnicode`**
  - File: `src/KeyboardHookManager.h`, `src/KeyboardHookManager.cpp`, `src/InputInjector.h`, `src/InputInjector.cpp`, `src/ChanhEngine.cpp`
  - Bỏ `_keyState[4]` chặn lặp phím gõ để giữ phím (`←`/`→`, `Space`, `Delete`, chữ cái) luôn đồng bộ buffer `VikeyDriver` và tránh kẹt bit khi mất `key-up` (Win+L, UAC, Alt+Tab); chỉ chống lặp cho phím tắt chuyển ngôn ngữ.
  - Truyền `bool isExtended = (kb->flags & LLKHF_EXTENDED) != 0` qua `HookKeyEventArgs` xuống `InputInjector::ReplaceText` thay vì đoán bằng `IsExtendedVk()`.
  - Chỉ dịch `args.character` khi `isDown` và `MacroManager` cần, dùng `ToUnicodeEx(..., 0x4 /* không làm hỏng dead-key */, foregroundHkl)` (hoặc `keyCodeToCharacter` không trạng thái).

- [x] **Bước 3: Sửa state machine phím tắt chuyển bộ gõ + thêm tùy chọn phím tắt trong Dashboard**
  - File: `src/main.cpp`, `src/SettingsUI.cpp` (và `chanh_settings.ini`)
  - Viết lại state machine theo kiểu Vikey (`_lastFlag` + `_modifierChordUsed` + hủy pending khi `OnMouseClickHook` hoặc nhấn phím khác) để hỗ trợ `Ctrl+Shift` 2 chiều (`Ctrl→Shift` & `Shift→Ctrl`), triệt để lỗi kích hoạt nhầm `Ctrl+Shift+Click`.
  - Không gọi `g_engine.ResetFull()` khi mới nhấn modifier trần (`Ctrl`/`Alt`/`Win`) để bảo vệ `AltGr` và tránh mất trạng thái từ đang gõ; chỉ reset khi có tổ hợp phím thực sự (`Ctrl/Alt/Win + phím khác`).
  - Bổ sung tùy chọn **Phím tắt chuyển bộ gõ** trên Dashboard (`SettingsUI.cpp`, dạng ComboBox/dropdown): mặc định **`Ctrl + Shift`**, hỗ trợ thêm các tổ hợp phổ biến như **`Alt + Z`**, **`Ctrl + Space`**, **`Alt + Shift`** (lưu/đọc từ `chanh_settings.ini`, áp dụng ngay không cần khởi động lại).

- [x] **Bước 4: Thêm kiểm tra bộ gõ hệ thống không phải Latin (`HKL` / `vOtherLanguage`)**
  - File: `src/ChanhEngine.cpp`, `src/main.cpp`
  - Thêm hàm `IsOtherInputLanguage()` dùng `GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr))`: nếu `PRIMARYLANGID` khác `LANG_ENGLISH` / `LANG_VIETNAMESE` / `LANG_NEUTRAL` thì bỏ qua xử lý Telex/Auto-switch (tránh xung đột khi đổi sang IME Nhật/Trung/Hàn bằng `Win+Space`).

### Nhóm P1 — Lưu cấu hình, Smart Switch, Bảo vệ ô mật khẩu & Parity chế độ EN

- [x] **Bước 5: Lưu cấu hình bền vững (`chanh_settings.ini`) & bật tùy chọn Smart Switch theo ứng dụng**
  - File: `src/main.cpp`, `src/SettingsUI.cpp`, `src/ChanhEngine.cpp`
  - Tạo cơ chế đọc/ghi file portable `chanh_settings.ini` (cùng thư mục với `chanh_macros.txt` & `chanh_exclude.txt`, không đụng Registry) lưu: `normalizeTone`, `telexStyle` (hỗ trợ Telex / Simple Telex 1 / Simple Telex 2 hoặc giữ tương thích `shortcutW`), `autoSwitch`, `smartSwitch`, `passwordGuard`, `switchHotkey`.
  - Nối `SmartSwitchKey.cpp` (đã link sẵn trong `vikey_engine`) theo tên `.exe` trong `WinEventProc` kèm hàm `keepsContext()` (bỏ qua Taskbar và chính cửa sổ Chanh) để tự nhớ ngôn ngữ Anh/Việt theo từng ứng dụng (có checkbox bật/tắt trên Dashboard).

- [x] **Bước 6: Bảo vệ ô mật khẩu (Password-field guard — tùy chọn bật/tắt trong Dashboard)**
  - File: `src/PasswordGuard.h`, `src/PasswordGuard.cpp` (mới), `src/main.cpp`, `src/SettingsUI.cpp`, `CMakeLists.txt`
  - Cài đặt luồng STA nền gọn nhẹ (~80 dòng, tham khảo phần password của `D:\Project\Vikey\Windows\App\Site.cpp`) lắng nghe `EVENT_OBJECT_FOCUS` và kiểm tra `UIA_IsPasswordPropertyId` (không polling URL trình duyệt, không kết nối mạng).
  - Thêm checkbox **Tạm tắt gõ dấu ở ô mật khẩu** trên Dashboard (`SettingsUI.cpp`), lưu vào `chanh_settings.ini` (người dùng có thể tắt nếu muốn đặt mật khẩu tiếng Việt). Khi bật và con trỏ ở ô mật khẩu → pass-through phím thô.

- [x] **Bước 7: Đóng khoảng cách EN-mode trong `ChanhEngine` (D51 mũi tên `←`/`→` & `_enAfterShortcut`) + Polish P2 & Dọn repo**
  - File: `src/ChanhEngine.cpp`, `src/main.cpp`, `src/ExcludeManager.cpp`, xóa `src/ChanhData.h` & `src/ChanhData.cpp`
  - **EN-mode parity:** Giữ buffer từ tiếng Anh khi di chuyển `←`/`→` quay lại cuối từ (D51, tương tự `Vikey Core.cpp:477-490`) và theo dõi `_enAfterShortcut` sau phím tắt (`Ctrl+V`/`Ctrl+A` + `Backspace`).
  - **Tray resilience (P2):** Chuyển cửa sổ ẩn từ `HWND_MESSAGE` sang hidden `WS_EX_TOOLWINDOW` và xử lý `RegisterWindowMessageW(L"TaskbarCreated")` để tự khôi phục icon khay hệ thống khi `explorer.exe` khởi động lại.
  - **Exclude defaults & Hygiene (P2):** Bổ sung danh sách gợi ý mặc định các ứng dụng Remote Desktop (`mstsc.exe`, `msrdc.exe`, `anydesk.exe`, `teamviewer.exe`, `parsecd.exe`) vào `ExcludeManager` (nếu chưa có trong file exclude) và xóa 2 file thừa `src/ChanhData.h`, `src/ChanhData.cpp`.

### Bước 8: Build, Kiểm chứng & Cập nhật tiến độ

- [x] **Bước 8: Build Release x64 (`/MT`), kiểm tra 0 DLL mạng và chạy smoke test**
  - Build sạch Release x64 (`/MT`) bằng CMake + MSVC (0 lỗi, 0 cảnh báo ở code Chanh).
  - Kiểm tra `dumpbin /dependents D:\Project\Chanh\build\Release\chanh.exe`: xác nhận **0 thư viện mạng** và **0 CRT động** (nếu link `ole32.dll`/`oleaut32.dll` cho UIA PasswordGuard vẫn hoàn toàn offline — ghi rõ danh sách DLL).
  - Chạy kiểm thử tự động các ca mới: dummy `0x202F`, phím giữ đè, `Ctrl+Shift` 2 chiều + hủy khi click chuột + đổi tổ hợp phím tắt (`Alt+Z`, `Ctrl+Space`), `HKL` guard, lưu/đọc `chanh_settings.ini`, toggle PasswordGuard, EN-mode D51 `←`/`→`, và toàn bộ 6 kịch bản Giai đoạn 1.
  - Đánh dấu `[x]` các bước hoàn thành trong `TASK_PLAN.md` và báo cáo kết quả.

---

## Giai đoạn 3: Vá toàn bộ lỗi kiểm toán `agy-carbon` (P0 → P1 → P2) (ĐÃ HOÀN TẤT)

Mục tiêu: Khắc phục triệt để các phát hiện từ báo cáo kiểm toán `agy-carbon` (job `53a08ee8-e4ff-4808-94c3-196dffc960a0`, điểm 7.8/10 → `QUALITY_VERDICT: PASS`), giữ nguyên kiến trúc **100% offline**, Win32 siêu nhẹ (KISS), static `/MT`, không mất **App Bypass (`ExcludeManager`)** và **Gõ tắt (`MacroManager`)**.

### Nhóm P0 — Lỗi nghiêm trọng (Hook freeze & Single-Instance)

- [x] **Bước 1 (P0-1): Bỏ `Sleep()` trên luồng hook & debounce ghi cấu hình không chặn**
  - File: `src/AppSettings.cpp`, `src/ExcludeManager.cpp`, `src/MacroManager.cpp`, `src/main.cpp`
  - Loại bỏ hoàn toàn vòng lặp retry có `Sleep()` trên luồng chính sở hữu `WH_KEYBOARD_LL`/`WH_MOUSE_LL`.
  - Debounce `WM_SAVE_SETTINGS` bằng timer (`SetTimer(hWnd, IDT_SAVE, 1500, nullptr)`) và ghi file an toàn qua tệp tạm không chặn message pump (hoặc đẩy xuống worker thread).

- [x] **Bước 2 (P0-2): Sửa an toàn bộ đệm & kiểm tra `ERROR_ACCESS_DENIED` ở Single-Instance Mutex**
  - File: `src/main.cpp`
  - Khởi tạo `wchar_t userName[256] = {};`, dùng `swprintf_s(mutexName, L"Global\\ChanhVN_%.200s", userName);`.
  - Chặn cả `err == ERROR_ALREADY_EXISTS || (!hMutex && err == ERROR_ACCESS_DENIED)` để tránh cài 2 hook song song.
  - Sửa lỗi chính tả thông báo `L"Chanh đang chạy!"`.

### Nhóm P1 — Lỗi chức năng & xung đột trạng thái

- [x] **Bước 3 (P1-1): Đưa kiểm tra `g_isGameFocused` (App Bypass) lên trước `g_hotkey.OnKeyEvent`**
  - File: `src/main.cpp`
  - Trong cả `OnKeyDownHook` và `OnKeyUpHook`, kiểm tra `if (g_isGameFocused) { g_hotkey.OnFocusChanged(); return; }` **trước** `g_hotkey.OnKeyEvent(...)` để không nuốt phím (`Ctrl+Space`, `Alt+Z`) hay phát `MessageBeep` trong game/Remote Desktop.

- [x] **Bước 4 (P1-2): Sửa race condition hai chiều & thứ tự phím tắt của `PasswordGuard`**
  - File: `src/PasswordGuard.cpp`, `src/main.cpp`
  - Chuyển `g_hotkey.OnKeyEvent(...)` lên **trước** `if (Chanh::PasswordGuard::IsPasswordFocused())` ở cả `OnKeyDownHook` và `OnKeyUpHook`.
  - Bỏ cờ `WINEVENT_SKIPOWNPROCESS` ở `g_focusHook` (trong `PollFocus`, nếu cửa sổ thuộc tiến trình Chanh thì ghi ngay `FOCUS_PLAIN` không gọi UIA).
  - Trong `IsPasswordFocused()`, chỉ trả về `true` khi `state == FOCUS_PASSWORD` (fail-open cho `FOCUS_UNKNOWN` để không cắt chữ khi gõ nhanh).

- [x] **Bước 5 (P1-3): Vá chuỗi lỗi trong `MacroManager`**
  - File: `src/MacroManager.cpp`, `src/SettingsUI.cpp`, `src/main.cpp`
  - Bỏ seed mặc định `11 -> 2` (để danh sách rỗng mặc định, không tự sinh lại khi người dùng xóa hết).
  - Đổi định dạng lưu phân tách sang tab (`\t`) (hoặc tương thích đọc ngược `=` nhưng không cắt hỏng `=))` / `!=`).
  - Nâng giới hạn `m_recentChars` theo `maxTriggerLen` thực tế của `m_macros` thay vì cắt cứng 3 ký tự.
  - Reset `m_recentChars` khi gặp `VK_DELETE`/`VK_INSERT`.
  - Cải thiện `bsCount` khi tiền tố có ký tự Telex đã gộp dấu (không xóa lố ký tự đứng trước).

- [x] **Bước 6 (P1-4): Tách Auto-Switch tạm thời khỏi Smart Switch lưu bền vững**
  - File: `src/main.cpp`
  - Chỉ gọi `setAppInputMethodStatus(...)` và lưu `chanh_settings.ini` khi người dùng **chủ động chuyển bộ gõ** trong `Toggle()`.
  - Trong callback `_onLanguageChanged` của Auto-Switch, chỉ cập nhật `g_enabled` và đồng bộ icon khay (`WM_SYNC_TRAY`), không ghi đè ngôn ngữ mặc định của app.

### Nhóm P2 — Lỗi nhỏ, UI & GDI

- [x] **Bước 7 (P2-1, P2-2, P2-3): Hoàn thiện `SettingsUI`, `ExcludeManager`, `SwitchHotkeyStateMachine` & dọn leak GDI**
  - `src/SettingsUI.cpp`, `src/ExcludeManager.cpp`: chặn chèn trùng dòng ListView; trim và lấy basename trong `ExcludeManager::Add`; nâng buffer kết quả macro `res` lên `512`.
  - `src/AppSettings.h`: sửa `ShortcutW()` thành `telexStyle != 1` (hỗ trợ đúng `Simple Telex 2`).
  - `src/main.cpp`: thêm `IsDialogMessageW` cho cửa sổ `ChanhSettingsUI` để phím `Tab` hoạt động; lưu và khôi phục `hOldBrush` trước khi `DeleteObject` trong `CreateTrayIcon` (tránh leak 2 `HBRUSH`).
  - `src/AppSettings.cpp`: trong `SwitchHotkeyStateMachine`, đặt `_modifierChordUsed = true` khi có modifier thừa ngoài tổ hợp mong đợi (`(_flag & ~ExpectedModifierMask(_hotkey)) != 0`).

### Bước 8: Build, Kiểm chứng & Cập nhật tiến độ

- [x] **Bước 8: Build Release x64 (`/MT`), xác nhận 0 DLL mạng và đánh dấu `[x]`**
  - Build sạch Release x64 (`/MT`) bằng CMake + MSVC (0 lỗi, 0 cảnh báo ở code Chanh).
  - Kiểm tra PE imports (`dumpbin /dependents`) cho `build/Release/chanh.exe`: xác nhận **0 DLL mạng** và **0 CRT động**.
  - Kiểm tra lại các ca hồi quy chính (App Bypass hotkey pass-through, PasswordGuard fail-open + hotkey ordering, MacroManager `=))` / trigger >= 4 ký tự / không seed `11=2`, Auto-Switch không ghi đè Smart Switch, Single-Instance mutex, GDI brush cleanup).
  - Đánh dấu `[x]` các bước hoàn thành trong `TASK_PLAN.md` và báo cáo ngắn gọn.

### Hậu kiểm toán `agy-carbon` (Job `e6f85883-5aeb-4f8b-884b-b5860ad01025`) — ĐÃ HOÀN TẤT

- [x] **Vá 1 (`src/SettingsUI.cpp`): Offset `SettingsControlId` từ `101` & xử lý `IDCANCEL`**
  - Dịch `enum SettingsControlId` sang `101..112` (kèm `static_assert` tránh trùng `IDOK=1`, `IDCANCEL=2`, ... của Win32 dialog).
  - Xử lý `ctrlId == IDCANCEL` trong `WM_COMMAND` bằng `DestroyWindow(hWnd); return 0;` để nhấn `Esc` đóng cửa sổ Thiết lập thay vì kích hoạt nút Thêm Macro.

- [x] **Vá 2 (`src/InputInjector.cpp`): Nâng `MAX_INPUTS` từ `512` lên `1280`**
  - Nâng `MAX_INPUTS` từ `512` lên `1280` (kèm `static_assert(MAX_INPUTS >= 1280, ...)`) để kết quả macro tối đa 511 mã UTF-16 (`down+up` = 1022) + ký tự dummy `U+202F` + backspaces + phím kết thúc không bị cắt cụt âm thầm.
  - Kiểm chứng hồi quy thực thi (RED → GREEN: 13/13 pass — control ID >= 101 trên cả enum và HWND con, `IsDialogMessageW(VK_ESCAPE)` đóng cửa sổ & không thêm macro, macro 511 ký tự + 30/63 BS + `VK_SPACE` tạo đủ 1088/1150 `INPUT`), build Release x64 (`/MT`, 0 lỗi, 0 cảnh báo) và `dumpbin /dependents` xác nhận 0 DLL mạng, 0 CRT động.
